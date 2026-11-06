#include "stdafx.h"
#include "Renderer.h"
#include "RenderProfiler.h"
#include "RuntimePaths.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>

Renderer::Renderer(int width, int height) : m_Width(width), m_Height(height)
{
    m_Program = m_Shaders.GetProgram("SolidRect.vs", "SolidRect.fs");
    if (!m_Program || !m_MeshCache.Initialize())
    {
        return;
    }
    m_LinearOutput = glGetUniformLocation(m_Program, "u_LinearOutput");
    m_ViewportSize = glGetUniformLocation(m_Program, "u_ViewportSize");
    m_MeshVertices = glGetUniformLocation(m_Program, "u_MeshVertices");
    m_TopDownUniform = glGetUniformLocation(m_Program, "u_TopDown");
    if (m_MeshVertices < 0 || m_TopDownUniform < 0)
    {
        std::cerr
            << "SolidRect.vs is outdated: copy the current Shaders folder beside the executable.\n";
        return;
    }
    glGenVertexArrays(1, &m_VAO);
    glGenBuffers(1, &m_InstanceVBO);
    if (!IsInitialized())
    {
        return;
    }

    glBindVertexArray(m_VAO);
    for (GLuint attribute = 1; attribute <= 10; ++attribute)
    {
        glEnableVertexAttribArray(attribute);
        glVertexAttribDivisor(attribute, 1);
    }
    BindInstances(0);
    glBindVertexArray(0);
    m_Instances.reserve(16384);
    const GLuint filter = m_Shaders.GetProgram("Fullscreen.vs", "PostFilter.fs");
    const GLuint composite = m_Shaders.GetProgram("Fullscreen.vs", "PostComposite.fs");
    m_Post.Initialize(filter, composite);
    Resize(width, height);
}

Renderer::~Renderer()
{
    m_ArtLibrary.reset();
    m_ArcadionModel.reset();
    if (m_ModelDepth)
    {
        glDeleteRenderbuffers(1, &m_ModelDepth);
    }
    for (const auto& entry : m_Glyphs)
    {
        if (entry.second.list)
        {
            glDeleteLists(entry.second.list, 1);
        }
    }
    if (m_InstanceVBO)
    {
        glDeleteBuffers(1, &m_InstanceVBO);
    }
    if (m_VAO)
    {
        glDeleteVertexArrays(1, &m_VAO);
    }
}

void Renderer::Resize(int width, int height)
{
    m_Width = width > 0 ? width : 1;
    m_Height = height > 0 ? height : 1;
    m_Post.Resize(m_Width, m_Height);
    glViewport(0, 0, m_Width, m_Height);
}

void Renderer::Begin(Color background)
{
    if (m_ArtLibrary)
    {
        m_ArtLibrary->BeginFrame();
    }
    RenderProfiler::SetPass(RenderProfiler::Pass::World);
    RenderProfiler::SetBatching(m_Batching);
    const auto& effects = m_Post.Options();
    const unsigned mask = (effects.enabled ? 1U : 0U) | (effects.bloom ? 2U : 0U) |
                          (effects.vignette ? 4U : 0U) | (effects.edgeBlur ? 8U : 0U) |
                          (effects.toneMapping ? 16U : 0U) | (m_Post.Available() ? 32U : 0U);
    RenderProfiler::RecordContext(m_Width, m_Height, mask, effects.exposure);
    m_InstanceBase = 0;
    m_Instances.clear();
    if (m_Post.BeginScene())
    {
        auto linear = [](float c)
        {
            return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
        };
        background.r = linear(background.r);
        background.g = linear(background.g);
        background.b = linear(background.b);
    }
    glClearColor(background.r, background.g, background.b, background.a);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void Renderer::BindInstances(size_t firstInstance)
{
    static_assert(sizeof(Point) == sizeof(float) * 3, "Projected vertex layout must match shader");
    const size_t base = firstInstance * sizeof(Instance);
    glBindBuffer(GL_ARRAY_BUFFER, m_InstanceVBO);
    auto attribute = [&](GLuint index, GLint components, size_t offset)
    {
        glVertexAttribPointer(index,
                              components,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Instance),
                              reinterpret_cast<const void*>(base + offset));
    };
    attribute(1, 3, offsetof(Instance, corners));
    attribute(2, 3, offsetof(Instance, corners) + sizeof(Point));
    attribute(9, 3, offsetof(Instance, corners) + sizeof(Point) * 2);
    attribute(10, 3, offsetof(Instance, corners) + sizeof(Point) * 3);
    attribute(3, 4, offsetof(Instance, colors));
    attribute(4, 1, offsetof(Instance, colors) + offsetof(Color, emission));
    attribute(5, 4, offsetof(Instance, colors) + sizeof(Color));
    attribute(6, 4, offsetof(Instance, colors) + sizeof(Color) * 2);
    attribute(7, 4, offsetof(Instance, colors) + sizeof(Color) * 3);
    glVertexAttribIPointer(8,
                           1,
                           GL_INT,
                           sizeof(Instance),
                           reinterpret_cast<const void*>(base + offsetof(Instance, mesh)));
}

Point Renderer::TransformPoint(const Instance& instance, Point local)
{
    const auto& corners = instance.corners;
    const Point top = {corners[0].x + (corners[1].x - corners[0].x) * local.x,
                       corners[0].y + (corners[1].y - corners[0].y) * local.x};
    const Point bottom = {corners[3].x + (corners[2].x - corners[3].x) * local.x,
                          corners[3].y + (corners[2].y - corners[3].y) * local.x};
    return {top.x + (bottom.x - top.x) * local.y, top.y + (bottom.y - top.y) * local.y};
}

void Renderer::Triangle(Point a, Point b, Point c, Color color)
{
    QueueInstance({{a, b, c, a}, {color, color, color, color}, MeshKind::Triangle});
}

void Renderer::QueueInstance(Instance instance)
{
    for (Point& corner : instance.corners)
    {
        if (!std::isfinite(corner.height))
        {
            corner.height = m_PrimitiveHeight;
        }
    }
    m_Instances.push_back(instance);
}

void Renderer::SetTopDownView(bool enabled)
{
    Flush();
    m_TopDownView = enabled;
    m_PrimitiveHeight = 0;
}

void Renderer::Polygon(std::initializer_list<Point> points, Color color)
{
    if (points.size() < 3)
    {
        return;
    }
    const Point* p = points.begin();
    if (points.size() == 4)
    {
        GradientQuad({p[0], p[1], p[2], p[3]}, {color, color, color, color});
        return;
    }
    for (size_t i = 1; i + 1 < points.size(); ++i)
    {
        Triangle(p[0], p[i], p[i + 1], color);
    }
}

void Renderer::GradientQuad(const std::array<Point, 4>& corners, const std::array<Color, 4>& colors)
{
    QueueInstance({corners, colors, MeshKind::Quad});
}

void Renderer::Rect(float x, float y, float width, float height, Color color)
{
    Polygon({{x, y}, {x + width, y}, {x + width, y + height}, {x, y + height}}, color);
}

void Renderer::Ellipse(Point center, float rx, float ry, Color color)
{
    QueueInstance({{Point{center.x - rx, center.y - ry, center.height},
                    Point{center.x + rx, center.y - ry, center.height},
                    Point{center.x + rx, center.y + ry, center.height},
                    Point{center.x - rx, center.y + ry, center.height}},
                   {color, color, color, color},
                   MeshKind::Ellipse});
}

void Renderer::Line(Point a, Point b, float width, Color color)
{
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length < 0.001f)
    {
        return;
    }
    const float x = -dy * width * 0.5f / length;
    const float y = dx * width * 0.5f / length;
    Polygon({{a.x + x, a.y + y, a.height},
             {b.x + x, b.y + y, b.height},
             {b.x - x, b.y - y, b.height},
             {a.x - x, a.y - y, a.height}},
            color);
}

void Renderer::Flush()
{
    RenderProfiler::RecordFlush(m_Instances.empty());
    if (m_Instances.empty() || !IsInitialized())
    {
        return;
    }
    glUseProgram(m_Program);
    glUniform1i(m_LinearOutput, m_Post.Capturing() ? 1 : 0);
    glUniform2f(m_ViewportSize, static_cast<float>(m_Width), static_cast<float>(m_Height));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_BUFFER, m_MeshCache.VertexTexture());
    glUniform1i(m_MeshVertices, 0);
    glUniform1i(m_TopDownUniform, m_TopDownView);
    glBindVertexArray(m_VAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_InstanceVBO);
    const bool reallocated = m_Instances.size() > m_InstanceCapacity;
    if (reallocated)
    {
        m_InstanceCapacity =
            (std::max)(m_Instances.size(), (std::max)(size_t{1024}, m_InstanceCapacity * 2));
        glBufferData(GL_ARRAY_BUFFER,
                     static_cast<GLsizeiptr>(m_InstanceCapacity * sizeof(Instance)),
                     nullptr,
                     GL_STREAM_DRAW);
    }
    // Mesh vertices stay resident. Only per-draw placement and appearance are updated.
    glBufferSubData(GL_ARRAY_BUFFER,
                    0,
                    static_cast<GLsizeiptr>(m_Instances.size() * sizeof(Instance)),
                    m_Instances.data());

    size_t runs = 0;
    size_t usefulVertices = 0;
    std::array<size_t, 3> kinds = {};
    for (size_t i = 0; i < m_Instances.size(); ++i)
    {
        const auto kind = m_Instances[i].mesh;
        ++kinds[static_cast<size_t>(kind)];
        usefulVertices += m_MeshCache.Get(kind).count;
        if (i == 0 || kind != m_Instances[i - 1].mesh)
        {
            ++runs;
        }
    }
    RenderProfiler::RecordBatch(m_Instances.size(),
                                runs,
                                m_Instances.size() * sizeof(Instance),
                                reallocated,
                                kinds,
                                usefulVertices,
                                m_Batching ? m_Instances.size() * MeshCache::SlotVertices
                                           : usefulVertices);

    if (m_Batching)
    {
        // Keep painter order intact. The shader fetches each instance's cached mesh slot.
        // Bound draw size and attribute offsets even for exceptionally large queues.
        constexpr size_t MaxBatchInstances = 16384;
        for (size_t first = 0; first < m_Instances.size(); first += MaxBatchInstances)
        {
            const size_t count = (std::min)(MaxBatchInstances, m_Instances.size() - first);
            BindInstances(first);
            RenderProfiler::DrawArraysInstanced(
                GL_TRIANGLES, 0, MeshCache::SlotVertices, static_cast<GLsizei>(count));
        }
    }
    else
    {
        size_t first = 0;
        while (first < m_Instances.size())
        {
            const MeshKind kind = m_Instances[first].mesh;
            size_t end = first + 1;
            while (end < m_Instances.size() && m_Instances[end].mesh == kind)
            {
                ++end;
            }
            // Batch adjacent equal meshes only: sorting by mesh would break painter order and alpha.
            const MeshCache::Mesh& mesh = m_MeshCache.Get(kind);
            BindInstances(first);
            RenderProfiler::DrawArraysInstanced(
                GL_TRIANGLES, 0, mesh.count, static_cast<GLsizei>(end - first));
            first = end;
        }
    }
    glBindTexture(GL_TEXTURE_BUFFER, 0);
    glBindVertexArray(0);
    m_InstanceBase += m_Instances.size();
    m_Instances.clear();
}

void Renderer::FinishWorld()
{
    Flush();
    RenderProfiler::SetPass(RenderProfiler::Pass::Post);
    m_Post.Composite();
    RenderProfiler::SetPass(RenderProfiler::Pass::UI);
}

void Renderer::ToggleBatching()
{
    Flush();
    m_Batching = !m_Batching;
    RenderProfiler::Event(m_Batching ? "batch_mode=unified" : "batch_mode=adjacent_reference");
}

void Renderer::FadeOccluder(size_t firstInstance, Point topLeft, Point bottomRight, float opacity)
{
    firstInstance = firstInstance > m_InstanceBase ? firstInstance - m_InstanceBase : 0;
    // Transform cached triangles only for this query; never modify shared mesh vertices.
    const Point center = {(topLeft.x + bottomRight.x) * 0.5f, (topLeft.y + bottomRight.y) * 0.5f};
    const Point half = {(bottomRight.x - topLeft.x) * 0.5f, (bottomRight.y - topLeft.y) * 0.5f};
    bool overlaps = false;
    for (size_t i = firstInstance; i < m_Instances.size() && !overlaps; ++i)
    {
        const Instance& instance = m_Instances[i];
        // Shadows, smoke and glow alone must not make a structure transparent.
        if (instance.colors[0].a < 0.95f)
        {
            continue;
        }

        Point low = instance.corners[0];
        Point high = low;
        for (const Point corner : instance.corners)
        {
            low.x = (std::min)(low.x, corner.x);
            low.y = (std::min)(low.y, corner.y);
            high.x = (std::max)(high.x, corner.x);
            high.y = (std::max)(high.y, corner.y);
        }
        if (high.x < topLeft.x || low.x > bottomRight.x || high.y < topLeft.y ||
            low.y > bottomRight.y)
        {
            continue;
        }

        const MeshCache::Mesh& mesh = m_MeshCache.Get(instance.mesh);
        for (size_t vertex = 0; vertex + 2 < mesh.vertices.size(); vertex += 3)
        {
            const Point triangle[] = {TransformPoint(instance, mesh.vertices[vertex]),
                                      TransformPoint(instance, mesh.vertices[vertex + 1]),
                                      TransformPoint(instance, mesh.vertices[vertex + 2])};
            auto separated = [&](float axisX, float axisY)
            {
                float minimum = triangle[0].x * axisX + triangle[0].y * axisY;
                float maximum = minimum;
                for (int j = 1; j < 3; ++j)
                {
                    const float projection = triangle[j].x * axisX + triangle[j].y * axisY;
                    minimum = (std::min)(minimum, projection);
                    maximum = (std::max)(maximum, projection);
                }
                const float middle = center.x * axisX + center.y * axisY;
                const float radius = half.x * std::abs(axisX) + half.y * std::abs(axisY);
                return maximum < middle - radius || minimum > middle + radius;
            };
            // Rectangle axes plus each triangle edge normal.
            if (separated(1, 0) || separated(0, 1))
            {
                continue;
            }
            bool outside = false;
            for (int edge = 0; edge < 3; ++edge)
            {
                const Point& a = triangle[edge];
                const Point& b = triangle[(edge + 1) % 3];
                if (separated(-(b.y - a.y), b.x - a.x))
                {
                    outside = true;
                    break;
                }
            }
            if (!outside)
            {
                overlaps = true;
                break;
            }
        }
    }
    if (!overlaps)
    {
        return;
    }
    opacity = opacity < 0 ? 0 : (opacity > 1 ? 1 : opacity);
    // Affect this object only, including its decorative details. Existing alpha
    // is preserved proportionally, and the next object starts at normal opacity.
    for (size_t i = firstInstance; i < m_Instances.size(); ++i)
    {
        for (Color& color : m_Instances[i].colors)
        {
            color.a *= opacity;
        }
    }
}

void Renderer::Text(float x, float y, const std::string& text, Color color, bool large)
{
    if (m_TopDownView)
    {
        return;
    }
    RenderProfiler::RecordTextBoundary();
    Flush();
    // ASCII shares the cached GDI/GL display-list mechanism used for Korean text.
    glUseProgram(0);
    glColor4f(color.r, color.g, color.b, color.a);
    glWindowPos2f(x, m_Height - y);
    for (unsigned char c : text)
    {
        const Glyph& glyph = GetGlyph(static_cast<wchar_t>(c), large, true);
        if (glyph.list)
        {
            glCallList(glyph.list);
        }
        else
        {
            glBitmap(0, 0, 0, 0, glyph.advance, 0, nullptr);
        }
    }
}

const Renderer::Glyph& Renderer::GetGlyph(wchar_t character, bool large, bool ascii)
{
    const auto key = std::make_tuple(character, large, ascii);
    const auto found = m_Glyphs.find(key);
    if (found != m_Glyphs.end())
    {
        return found->second;
    }
    RenderProfiler::RecordGlyphMiss();

    Glyph glyph;
    glyph.advance = large ? 20.0f : 16.0f;
    const HDC dc = wglGetCurrentDC();
    // Use the Windows font, without downloading or bundling font files.
    const HFONT font = CreateFontW(ascii ? (large ? -18 : -12) : (large ? -20 : -16),
                                   0,
                                   0,
                                   0,
                                   large && !ascii ? FW_BOLD : FW_NORMAL,
                                   FALSE,
                                   FALSE,
                                   FALSE,
                                   DEFAULT_CHARSET,
                                   OUT_DEFAULT_PRECIS,
                                   CLIP_DEFAULT_PRECIS,
                                   ANTIALIASED_QUALITY,
                                   DEFAULT_PITCH | FF_DONTCARE,
                                   ascii ? L"Arial" : L"Malgun Gothic");
    if (dc && font)
    {
        const HGDIOBJ previous = SelectObject(dc, font);
        if (previous && previous != HGDI_ERROR)
        {
            SIZE size = {};
            if (GetTextExtentPoint32W(dc, &character, 1, &size))
            {
                glyph.advance = static_cast<float>(size.cx);
            }
            glyph.list = glGenLists(1);
            if (glyph.list && !wglUseFontBitmapsW(dc, static_cast<DWORD>(character), 1, glyph.list))
            {
                glDeleteLists(glyph.list, 1);
                glyph.list = 0;
            }
            SelectObject(dc, previous);
        }
    }
    if (font)
    {
        DeleteObject(font);
    }
    if (!glyph.list)
    {
        std::cerr << "Cannot create Unicode font glyph: " << static_cast<unsigned int>(character)
                  << '\n';
    }
    return m_Glyphs.emplace(key, glyph).first->second;
}

std::vector<std::wstring> Renderer::WrapText(const std::wstring& text, float maxWidth, bool large)
{
    std::vector<std::wstring> lines(1);
    float width = 0;
    for (wchar_t character : text)
    {
        if (character == L'\r')
        {
            continue;
        }
        if (character == L'\n')
        {
            lines.emplace_back();
            width = 0;
            continue;
        }
        const float advance = GetGlyph(character, large).advance;
        if (maxWidth > 0 && width + advance > maxWidth && !lines.back().empty())
        {
            lines.emplace_back();
            width = 0;
            if (character == L' ')
            {
                continue;
            }
        }
        lines.back().push_back(character);
        width += advance;
    }
    return lines;
}

int Renderer::TextLines(const std::wstring& text, float maxWidth, bool large)
{
    return static_cast<int>(WrapText(text, maxWidth, large).size());
}

void Renderer::Text(
    float x, float y, const std::wstring& text, Color color, bool large, float maxWidth)
{
    if (m_TopDownView)
    {
        return;
    }
    RenderProfiler::RecordTextBoundary();
    Flush();
    glUseProgram(0);
    glColor4f(color.r, color.g, color.b, color.a);
    const auto lines = WrapText(text, maxWidth, large);
    for (size_t row = 0; row < lines.size(); ++row)
    {
        glWindowPos2f(x, m_Height - y - static_cast<float>(row) * (large ? 28.0f : 24.0f));
        for (wchar_t character : lines[row])
        {
            const Glyph& glyph = GetGlyph(character, large);
            if (glyph.list)
            {
                glCallList(glyph.list);
            }
            else
            {
                glBitmap(0, 0, 0, 0, glyph.advance, 0, nullptr);
            }
        }
    }
}

bool Renderer::DrawObjModel(Point origin,
                            float zoom,
                            float time,
                            int quest,
                            bool weakSpot,
                            Point playerFeet,
                            bool fadePlayer)
{
    Flush();
    if (!m_ObjAttempted)
    {
        m_ObjAttempted = true;
        m_ObjProgram = m_Shaders.GetProgram("ObjModel.vs", "ObjModel.fs");
        auto model = std::make_unique<ObjModel>();
        const std::filesystem::path paths[] = {RuntimeDirectory() / L"Models/Arcadion/Arcadion.obj",
                                               L"Models/Arcadion/Arcadion.obj",
                                               L"SimpleGame/Models/Arcadion/Arcadion.obj"};
        if (m_ObjProgram)
        {
            for (const auto& path : paths)
            {
                if (std::filesystem::exists(path))
                {
                    if (model->Load(path))
                    {
                        m_ArcadionModel = std::move(model);
                    }
                    break;
                }
            }
        }
        if (!m_ArcadionModel)
        {
            std::cerr << "[Model] Arcadion OBJ/MTL or shaders unavailable. Copy Models and Shaders "
                         "beside executable.\n";
            RenderProfiler::Event("obj model=Arcadion unavailable=1 procedural_fallback=disabled");
        }
    }
    if (!m_ArcadionModel)
    {
        return false;
    }
    if (!EnsureModelDepth())
    {
        return false;
    }
    const GLboolean depthEnabled = glIsEnabled(GL_DEPTH_TEST);
    GLboolean oldDepthMask = GL_TRUE;
    GLint oldDepthFunc = GL_LESS;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &oldDepthMask);
    glGetIntegerv(GL_DEPTH_FUNC, &oldDepthFunc);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(m_TopDownView ? GL_LEQUAL : GL_LESS);
    if (!m_TopDownView)
    {
        glClearDepth(1.0);
        glClear(GL_DEPTH_BUFFER_BIT);
    }
    m_ArcadionModel->Draw(m_ObjProgram,
                          origin,
                          zoom,
                          time,
                          quest,
                          weakSpot,
                          m_Width,
                          m_Height,
                          m_Post.Capturing(),
                          playerFeet,
                          fadePlayer && !m_TopDownView,
                          m_TopDownView);
    glDepthMask(oldDepthMask);
    glDepthFunc(oldDepthFunc);
    if (!depthEnabled)
    {
        glDisable(GL_DEPTH_TEST);
    }
    glUseProgram(0);
    return true;
}

bool Renderer::EnsureModelDepth()
{
    GLint framebuffer = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &framebuffer);
    if (framebuffer != 0)
    {
        if (!m_ModelDepth)
        {
            glGenRenderbuffers(1, &m_ModelDepth);
        }
        if (!m_ModelDepth)
        {
            return false;
        }
        GLint previous = 0;
        glGetIntegerv(GL_RENDERBUFFER_BINDING, &previous);
        glBindRenderbuffer(GL_RENDERBUFFER, m_ModelDepth);
        if (m_ModelDepthWidth != m_Width || m_ModelDepthHeight != m_Height)
        {
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, m_Width, m_Height);
            m_ModelDepthWidth = m_Width;
            m_ModelDepthHeight = m_Height;
        }
        glFramebufferRenderbuffer(
            GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_ModelDepth);
        glBindRenderbuffer(GL_RENDERBUFFER, previous);
        if (glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            return false;
        }
    }
    return true;
}

bool Renderer::DrawArtAsset(const ArtDrawRequest& request)
{
    Flush();
    if (!m_ArtLibrary)
    {
        m_ArtLibrary = std::make_unique<ArtLibrary>(m_Shaders);
    }
    if (!EnsureModelDepth())
    {
        return false;
    }
    const GLboolean depthEnabled = glIsEnabled(GL_DEPTH_TEST);
    GLboolean oldMask = GL_TRUE;
    GLint oldFunction = GL_LESS;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &oldMask);
    glGetIntegerv(GL_DEPTH_FUNC, &oldFunction);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(m_TopDownView ? GL_LEQUAL : GL_LESS);
    if (!m_TopDownView)
    {
        glClearDepth(1);
        glClear(GL_DEPTH_BUFFER_BIT);
    }
    ArtDrawRequest model = request;
    model.fadeOccluder = request.fadeOccluder && m_ArtOcclusion && !m_TopDownView;
    model.fadeTopLeft = m_ArtFadeTopLeft;
    model.fadeBottomRight = m_ArtFadeBottomRight;
    const bool drawn =
        m_ArtLibrary->Draw(model, m_Width, m_Height, m_TopDownView, m_Post.Capturing());
    glBindVertexArray(0);
    glUseProgram(0);
    glDepthMask(oldMask);
    glDepthFunc(oldFunction);
    if (!depthEnabled)
    {
        glDisable(GL_DEPTH_TEST);
    }
    return drawn;
}

void Renderer::ReloadArtAssets()
{
    Flush();
    if (m_ArtLibrary)
    {
        m_ArtLibrary->Reload();
    }
}
