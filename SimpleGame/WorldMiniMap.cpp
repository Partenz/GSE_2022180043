#include "stdafx.h"
#include "World.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <cmath>
#include <functional>

float World::MiniMapSize() const
{
    if (m_Width < 800 || m_Height < 550)
    {
        return 0;
    }
    // Keep space for the quest tracker and the bottom controls in short windows.
    return m_Story.quest < 39 ? std::clamp(m_Height - 470.0f, 160.0f, 240.0f) : 240.0f;
}

void World::DrawMiniMap(Renderer& r, float size)
{
    const auto started = std::chrono::steady_clock::now();
    const float unit = size / (2 * MiniMapHalfExtent);
    const float left = m_Width - size - 28;
    const float top = MiniMapTop;
    r.Rect(left - 8,
           top - 24,
           size + 16,
           size + 24 + MiniMapBottomPadding,
           {0.07f, 0.10f, 0.12f, 0.96f});
    r.Flush();

    const double cameraX = m_CameraX;
    const double cameraY = m_CameraY;
    const float zoom = m_Zoom;
    const bool oldView = m_TopDownPass;
    const Point oldCenter = m_TopDownCenter;
    const GLboolean scissored = glIsEnabled(GL_SCISSOR_TEST);
    const GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST);
    GLboolean depthMask = GL_TRUE;
    GLint depthFunc = GL_LESS;
    GLint scissor[4]{};
    GLdouble clearDepth = 1;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);
    glGetIntegerv(GL_DEPTH_FUNC, &depthFunc);
    glGetIntegerv(GL_SCISSOR_BOX, scissor);
    glGetDoublev(GL_DEPTH_CLEAR_VALUE, &clearDepth);
    {
        struct RestoreView
        {
            std::function<void()> restore;

            ~RestoreView()
            {
                restore();
            }
        } scope{[&]
                {
                    r.SetTopDownView(false);
                    m_CameraX = cameraX;
                    m_CameraY = cameraY;
                    m_Zoom = zoom;
                    m_TopDownPass = oldView;
                    m_TopDownCenter = oldCenter;
                    glDepthMask(depthMask);
                    glDepthFunc(depthFunc);
                    glClearDepth(clearDepth);
                    if (!depthTest)
                    {
                        glDisable(GL_DEPTH_TEST);
                    }
                    glScissor(scissor[0], scissor[1], scissor[2], scissor[3]);
                    if (!scissored)
                    {
                        glDisable(GL_SCISSOR_TEST);
                    }
                }};

        m_CameraX = m_Player->X();
        m_CameraY = m_Player->Y();
        m_Zoom = unit / 32;
        m_TopDownPass = true;
        m_TopDownCenter = {left + size / 2, top + size / 2};
        r.SetTopDownView(true);
        glEnable(GL_SCISSOR_TEST);
        glScissor(static_cast<GLint>(left),
                  static_cast<GLint>(m_Height - top - size),
                  static_cast<GLsizei>(size),
                  static_cast<GLsizei>(size));
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LEQUAL);
        glClearDepth(1);
        glClear(GL_DEPTH_BUFFER_BIT);
        r.Rect(left, top, size, size, {0.14f, 0.20f, 0.14f});
        m_Scene.Draw(r, RenderLayer::Terrain, [&](const Actor& actor)
        {
            return std::abs(actor.X() - m_CameraX) <= MiniMapHalfExtent + TerrainChunkSize &&
                   std::abs(actor.Y() - m_CameraY) <= MiniMapHalfExtent + TerrainChunkSize;
        });
        r.SetPrimitiveHeight(32);
        for (const auto* actor : m_Scene.FindAll<Actor>())
        {
            if (!actor->drawable || actor->layer != RenderLayer::World || !actor->IsVisible())
            {
                continue;
            }
            const auto position = actor->WorldPosition();
            const auto half = actor->drawHalfSize;
            if (std::abs(position.x - m_CameraX) > MiniMapHalfExtent + half.x ||
                std::abs(position.y - m_CameraY) > MiniMapHalfExtent + half.y)
            {
                continue;
            }
            const Point p = Project(position.x, position.y);
            if (const auto* house = dynamic_cast<const HouseActor*>(actor))
            {
                r.Rect(p.x - half.x * unit, p.y - half.y * unit,
                       2 * half.x * unit, 2 * half.y * unit, house->roof);
            }
            else if (half.x > 0 && half.y > 0)
            {
                r.Rect(p.x - half.x * unit, p.y - half.y * unit,
                       2 * half.x * unit, 2 * half.y * unit, {0.54f, 0.49f, 0.39f});
            }
            else if (dynamic_cast<const NPCActor*>(actor))
            {
                r.Ellipse(p, 2, 2, {0.85f, 0.74f, 0.51f});
            }
            else if (const auto* story = dynamic_cast<const StoryActor*>(actor))
            {
                const Color marker = story->marker >= StoryActor::FirstExpeditionMember
                                         ? Color{0.78f, 0.81f, 0.87f}
                                         : Color{0.89f, 0.40f, 0.25f};
                r.Ellipse(p, 3, 3, marker);
            }
            else if (dynamic_cast<const Enemy*>(actor))
            {
                r.Ellipse(p, 3, 3, {0.89f, 0.40f, 0.25f});
            }
        }
        if (m_Player->IsVisible())
        {
            r.Ellipse(m_TopDownCenter, 4, 4, {0.54f, 0.86f, 0.98f});
        }
        r.Flush();
    }
    r.Text(left, top - 7, L"미니맵", {0.90f, 0.85f, 0.69f});
    r.Text(left + size - 14, top - 7, "N", {0.76f, 0.87f, 0.87f});
    static auto nextLog = std::chrono::steady_clock::time_point{};
    if (started >= nextLog)
    {
        nextLog = started + std::chrono::seconds(10);
        RenderProfiler::Event("minimap mode=terrain_and_markers extent=30 cpu_ms=" +
                              std::to_string(std::chrono::duration<double, std::milli>(
                                                 std::chrono::steady_clock::now() - started)
                                                 .count()));
    }
}
