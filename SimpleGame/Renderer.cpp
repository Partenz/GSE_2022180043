#include "stdafx.h"
#include "Renderer.h"
#include "Dependencies/freeglut.h"
#include <Windows.h>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <iterator>

namespace
{
    std::string ShaderSource(const char* filename)
    {
        wchar_t executable[32768] = {};
        const DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
        std::wstring base;
        if (length > 0 && length < 32768)
        {
            base.assign(executable, length);
            base = base.substr(0, base.find_last_of(L"\\/") + 1);
        }
        const std::wstring name(filename, filename + std::char_traits<char>::length(filename));
        const std::wstring paths[] = { base + L"Shaders/" + name,
            L"Shaders/" + name, L"SimpleGame/Shaders/" + name };
        for (const auto& path : paths)
        {
            std::ifstream file(path.c_str(), std::ios::binary);
            if (file)
            {
                std::string source(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>{});
                // Accept UTF-8 with or without a BOM; GLSL expects #version first.
                if (source.size() >= 3 && static_cast<unsigned char>(source[0]) == 0xEF &&
                    static_cast<unsigned char>(source[1]) == 0xBB &&
                    static_cast<unsigned char>(source[2]) == 0xBF) source.erase(0,3);
                return source;
            }
        }
        std::cerr << "Cannot load shader: " << filename << '\n';
        return {};
    }
}

GLuint Renderer::CompileShader(const char* filename, GLenum type)
{
    const std::string source = ShaderSource(filename);
    if (source.empty()) return 0;
    const GLuint shader = glCreateShader(type);
    if (!shader) return 0;
    const char* text = source.c_str();
    glShaderSource(shader, 1, &text, nullptr);
    glCompileShader(shader);
    GLint success = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (success != GL_TRUE)
    {
        char log[4096] = {};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << filename << ": " << log << '\n';
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

GLuint Renderer::CreateProgram(const char* vertexFile, const char* fragmentFile)
{
    const GLuint vs = CompileShader(vertexFile, GL_VERTEX_SHADER);
    const GLuint fs = CompileShader(fragmentFile, GL_FRAGMENT_SHADER);
    if (!vs || !fs)
    {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return 0;
    }
    const GLuint program = glCreateProgram();
    if (program)
    {
        glAttachShader(program, vs);
        glAttachShader(program, fs);
        glLinkProgram(program);
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    if (!program) return 0;
    GLint success = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (success != GL_TRUE)
    {
        char log[4096] = {};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        std::cerr << fragmentFile << " link failed: " << log << '\n';
        glDeleteProgram(program);
        return 0;
    }
    return program;
}

Renderer::Renderer(int width, int height) : m_Width(width), m_Height(height)
{
    m_Program = CreateProgram("SolidRect.vs","SolidRect.fs");
    if (!m_Program) return;
    m_LinearOutput = glGetUniformLocation(m_Program,"u_LinearOutput");
    glGenVertexArrays(1, &m_VAO);
    glGenBuffers(1, &m_VBO);
    glBindVertexArray(m_VAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex),
        reinterpret_cast<void*>(offsetof(Vertex, r)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2,1,GL_FLOAT,GL_FALSE,sizeof(Vertex),
        reinterpret_cast<void*>(offsetof(Vertex,emission)));
    glBindVertexArray(0);
    m_Vertices.reserve(150000);
    const GLuint filter = CreateProgram("Fullscreen.vs","PostFilter.fs");
    const GLuint composite = CreateProgram("Fullscreen.vs","PostComposite.fs");
    m_Post.Initialize(filter,composite);
    Resize(width, height);
}

Renderer::~Renderer()
{
    for (const auto& entry : m_Glyphs)
        if (entry.second.list) glDeleteLists(entry.second.list,1);
    if (m_VBO) glDeleteBuffers(1, &m_VBO);
    if (m_VAO) glDeleteVertexArrays(1, &m_VAO);
    if (m_Program) glDeleteProgram(m_Program);
}

void Renderer::Resize(int width, int height)
{
    m_Width = width > 0 ? width : 1;
    m_Height = height > 0 ? height : 1;
    m_Post.Resize(m_Width,m_Height);
    glViewport(0, 0, m_Width, m_Height);
}

void Renderer::Begin(Color background)
{
    m_Vertices.clear();
    if (m_Post.BeginScene())
    {
        auto linear = [](float c) { return c <= 0.04045f ? c/12.92f : std::pow((c+0.055f)/1.055f,2.4f); };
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

void Renderer::Triangle(Point a, Point b, Point c, Color color)
{
    for (Point p : { a, b, c })
        m_Vertices.push_back({ p.x * 2.0f / m_Width - 1.0f,
            1.0f - p.y * 2.0f / m_Height, color.r, color.g, color.b, color.a, color.emission });
}

void Renderer::Polygon(std::initializer_list<Point> points, Color color)
{
    if (points.size() < 3) return;
    const Point* p = points.begin();
    for (size_t i = 1; i + 1 < points.size(); ++i) Triangle(p[0], p[i], p[i + 1], color);
}

void Renderer::Rect(float x, float y, float width, float height, Color color)
{
    Polygon({ {x,y}, {x + width,y}, {x + width,y + height}, {x,y + height} }, color);
}

void Renderer::Ellipse(Point center, float rx, float ry, Color color)
{
    for (int i = 0; i < 20; ++i)
    {
        const float a = i * 6.2831853f / 20, b = (i + 1) * 6.2831853f / 20;
        Triangle(center, { center.x + std::cos(a) * rx, center.y + std::sin(a) * ry },
            { center.x + std::cos(b) * rx, center.y + std::sin(b) * ry }, color);
    }
}

void Renderer::Line(Point a, Point b, float width, Color color)
{
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length < 0.001f) return;
    const float x = -dy * width * 0.5f / length, y = dx * width * 0.5f / length;
    Polygon({ {a.x+x,a.y+y}, {b.x+x,b.y+y}, {b.x-x,b.y-y}, {a.x-x,a.y-y} }, color);
}

void Renderer::Flush()
{
    if (m_Vertices.empty() || !IsInitialized()) return;
    glUseProgram(m_Program);
    glUniform1i(m_LinearOutput,m_Post.Capturing() ? 1 : 0);
    glBindVertexArray(m_VAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
    glBufferData(GL_ARRAY_BUFFER, m_Vertices.size() * sizeof(Vertex), m_Vertices.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_Vertices.size()));
    glBindVertexArray(0);
    m_Vertices.clear();
}

void Renderer::FinishWorld()
{
    Flush();
    m_Post.Composite();
}

void Renderer::FadeOccluder(size_t firstVertex, Point topLeft, Point bottomRight, float opacity)
{
    // Compare the actual submitted triangles with the player's screen-space body.
    // This follows the roof/tree shape and automatically respects camera and zoom.
    const float left = topLeft.x * 2.0f / m_Width - 1.0f;
    const float right = bottomRight.x * 2.0f / m_Width - 1.0f;
    const float bottom = 1.0f - bottomRight.y * 2.0f / m_Height;
    const float top = 1.0f - topLeft.y * 2.0f / m_Height;
    const Point center = {(left+right)*0.5f,(bottom+top)*0.5f};
    const Point half = {(right-left)*0.5f,(top-bottom)*0.5f};
    bool overlaps = false;
    for (size_t i = firstVertex; i + 2 < m_Vertices.size(); i += 3)
    {
        const Vertex* triangle = &m_Vertices[i];
        // Shadows, smoke and glow alone must not make a structure transparent.
        if (triangle[0].a < 0.95f) continue;
        auto separated = [&](float axisX, float axisY)
        {
            float low = triangle[0].x*axisX + triangle[0].y*axisY;
            float high = low;
            for (int j = 1; j < 3; ++j)
            {
                const float projection = triangle[j].x*axisX + triangle[j].y*axisY;
                if (projection < low) low = projection;
                if (projection > high) high = projection;
            }
            const float middle = center.x*axisX + center.y*axisY;
            const float radius = half.x*std::abs(axisX) + half.y*std::abs(axisY);
            return high < middle-radius || low > middle+radius;
        };
        // Separating-axis test: rectangle axes plus each triangle edge normal.
        if (separated(1,0) || separated(0,1)) continue;
        bool outside = false;
        for (int edge = 0; edge < 3; ++edge)
        {
            const Vertex& a = triangle[edge];
            const Vertex& b = triangle[(edge+1)%3];
            if (separated(-(b.y-a.y),b.x-a.x)) { outside = true; break; }
        }
        if (!outside) { overlaps = true; break; }
    }
    if (!overlaps) return;
    opacity = opacity < 0 ? 0 : (opacity > 1 ? 1 : opacity);
    // Affect this object only, including its decorative details. Existing alpha
    // is preserved proportionally, and the next object starts at normal opacity.
    for (size_t i = firstVertex; i < m_Vertices.size(); ++i) m_Vertices[i].a *= opacity;
}

void Renderer::Text(float x, float y, const std::string& text, Color color, bool large)
{
    Flush();
    // The bundled bitmap font requires a compatibility context.
    glUseProgram(0);
    glColor4f(color.r, color.g, color.b, color.a);
    glWindowPos2f(x, m_Height - y);
    for (unsigned char c : text)
        glutBitmapCharacter(large ? GLUT_BITMAP_HELVETICA_18 : GLUT_BITMAP_HELVETICA_12, c);
}

const Renderer::Glyph& Renderer::GetGlyph(wchar_t character, bool large)
{
    const auto key = std::make_pair(character,large);
    const auto found = m_Glyphs.find(key);
    if (found != m_Glyphs.end()) return found->second;

    Glyph glyph;
    glyph.advance = large ? 20.0f : 16.0f;
    const HDC dc = wglGetCurrentDC();
    // Use the Windows font, without downloading or bundling font files.
    const HFONT font = CreateFontW(large ? -20 : -16,0,0,0,large ? FW_BOLD : FW_NORMAL,
        FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY,DEFAULT_PITCH | FF_DONTCARE,L"Malgun Gothic");
    if (dc && font)
    {
        const HGDIOBJ previous = SelectObject(dc,font);
        if (previous && previous != HGDI_ERROR)
        {
            SIZE size = {};
            if (GetTextExtentPoint32W(dc,&character,1,&size)) glyph.advance = static_cast<float>(size.cx);
            glyph.list = glGenLists(1);
            if (glyph.list && !wglUseFontBitmapsW(dc,static_cast<DWORD>(character),1,glyph.list))
            {
                glDeleteLists(glyph.list,1);
                glyph.list = 0;
            }
            SelectObject(dc,previous);
        }
    }
    if (font) DeleteObject(font);
    if (!glyph.list) std::cerr << "Cannot create Unicode font glyph: " << static_cast<unsigned int>(character) << '\n';
    return m_Glyphs.emplace(key,glyph).first->second;
}

std::vector<std::wstring> Renderer::WrapText(const std::wstring& text, float maxWidth, bool large)
{
    std::vector<std::wstring> lines(1);
    float width = 0;
    for (wchar_t character : text)
    {
        if (character == L'\r') continue;
        if (character == L'\n') { lines.emplace_back(); width = 0; continue; }
        const float advance = GetGlyph(character,large).advance;
        if (maxWidth > 0 && width + advance > maxWidth && !lines.back().empty())
        {
            lines.emplace_back();
            width = 0;
            if (character == L' ') continue;
        }
        lines.back().push_back(character);
        width += advance;
    }
    return lines;
}

int Renderer::TextLines(const std::wstring& text, float maxWidth, bool large)
{
    return static_cast<int>(WrapText(text,maxWidth,large).size());
}

void Renderer::Text(float x, float y, const std::wstring& text, Color color, bool large, float maxWidth)
{
    Flush();
    glUseProgram(0);
    glColor4f(color.r,color.g,color.b,color.a);
    const auto lines = WrapText(text,maxWidth,large);
    for (size_t row = 0; row < lines.size(); ++row)
    {
        glWindowPos2f(x,m_Height-y-static_cast<float>(row)*(large ? 28.0f : 24.0f));
        for (wchar_t character : lines[row])
        {
            const Glyph& glyph = GetGlyph(character,large);
            if (glyph.list) glCallList(glyph.list);
            else glBitmap(0,0,0,0,glyph.advance,0,nullptr);
        }
    }
}
