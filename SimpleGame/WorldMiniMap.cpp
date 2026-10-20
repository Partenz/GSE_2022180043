#include "stdafx.h"
#include "World.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <cmath>

void World::DrawMiniMap(Renderer& r)
{
    const auto drawStart = std::chrono::steady_clock::now();
    constexpr float size = 240;
    constexpr float unit = 8;
    const float left = m_Width - size - 28;
    const float top = 38;
    const double playerX = m_Player->X();
    const double playerY = m_Player->Y();
    const Coord px = static_cast<Coord>(std::floor(playerX + 0.5));
    const Coord py = static_cast<Coord>(std::floor(playerY + 0.5));
    if (!m_MiniMapReady || px != m_MiniMapX || py != m_MiniMapY || m_MiniMapSeed != m_Session.seed)
    {
        for (int y = -15; y <= 15; ++y)
        {
            for (int x = -15; x <= 15; ++x)
            {
                // Same generator as the world; no distant collision chunks are loaded.
                m_MiniMapTiles[(y + 15) * 31 + x + 15] = Generate(px + x, py + y);
            }
        }
        m_MiniMapX = px;
        m_MiniMapY = py;
        m_MiniMapSeed = m_Session.seed;
        m_MiniMapReady = true;
    }
    auto point = [&](double x, double y)
    {
        return Point{left + size / 2 + static_cast<float>(x - playerX) * unit,
                     top + size / 2 + static_cast<float>(y - playerY) * unit};
    };
    auto rect = [&](double x, double y, double width, double depth, Color color)
    {
        const Point p = point(x, y);
        r.Rect(p.x, p.y, static_cast<float>(width) * unit, static_cast<float>(depth) * unit, color);
    };
    auto near = [&](const Actor& actor)
    {
        return actor.IsVisible() && std::abs(actor.X() - playerX) < 18 &&
               std::abs(actor.Y() - playerY) < 18;
    };
    const Color border{0.07f, 0.10f, 0.12f, 0.96f};
    r.Rect(left - 8, top - 24, size + 16, size + 56, border);
    r.Flush();
    const GLboolean wasScissored = glIsEnabled(GL_SCISSOR_TEST);
    GLint oldScissor[4]{};
    glGetIntegerv(GL_SCISSOR_BOX, oldScissor);
    glEnable(GL_SCISSOR_TEST);
    glScissor(static_cast<GLint>(left),
              static_cast<GLint>(m_Height - top - size),
              static_cast<GLsizei>(size),
              static_cast<GLsizei>(size));
    for (int y = -15; y <= 15; ++y)
    {
        for (int x = -15; x <= 15; ++x)
        {
            const Tile& tile = m_MiniMapTiles[(y + 15) * 31 + x + 15];
            rect(px + x - 0.5, py + y - 0.5, 1, 1, GroundColor(tile));
        }
    }
    // Top-down silhouettes, not one color dot per cell/object.
    for (int y = -15; y <= 15; ++y)
    {
        for (int x = -15; x <= 15; ++x)
        {
            const Tile& tile = m_MiniMapTiles[(y + 15) * 31 + x + 15];
            const Point p = point(px + x, py + y);
            if (tile.prop == Prop::Tree)
            {
                r.Ellipse({p.x + 2, p.y + 2}, 5, 4, {0.04f, 0.10f, 0.06f, 0.35f});
                r.Ellipse(p, 5, 5, {0.14f, 0.29f, 0.18f});
                r.Ellipse({p.x - 1, p.y - 1}, 3.3f, 3.3f, {0.25f, 0.41f, 0.23f});
            }
            else if (tile.prop == Prop::Rock || tile.prop == Prop::Pillar)
            {
                r.Polygon({{p.x - 3, p.y - 2},
                           {p.x + 2, p.y - 3},
                           {p.x + 4, p.y + 2},
                           {p.x - 2, p.y + 3}},
                          {0.49f, 0.50f, 0.44f});
            }
            else if (IsInteractable(tile.prop))
            {
                r.Rect(p.x - 2.5f,
                       p.y - 2,
                       5,
                       4,
                       ObjectUsed(px + x, py + y) ? Color{0.36f, 0.39f, 0.31f}
                                                  : Color{0.88f, 0.70f, 0.35f});
            }
        }
    }
    for (const auto* facility : m_Scene.FindAll<VillageFacilityActor>())
    {
        if (!near(*facility))
        {
            continue;
        }
        const double x = facility->X();
        const double y = facility->Y();
        const auto kind = facility->m_Kind;
        if (kind == VillageFacilityKind::MarketSquare || kind == VillageFacilityKind::TowerSquare)
        {
            const double width = kind == VillageFacilityKind::MarketSquare ? 7 : 3.4;
            const double depth = kind == VillageFacilityKind::MarketSquare ? 6.5 : 3.4;
            rect(x - width / 2, y - depth / 2, width, depth, {0.54f, 0.52f, 0.45f});
        }
        else if (kind == VillageFacilityKind::Garden)
        {
            rect(x - 2.4, y - 2.5, 4.8, 5, {0.41f, 0.31f, 0.20f});
            for (int row = 0; row < 5; ++row)
            {
                for (int side = 0; side < 2; ++side)
                {
                    rect(x + (side == 0 ? -2.1 : 0.35),
                         y - 2.2 + row * 0.9,
                         1.75,
                         0.65,
                         {0.26f, 0.48f, 0.20f});
                }
            }
            rect(x - 0.17, y - 2.4, 0.34, 4.8, {0.22f, 0.46f, 0.49f});
        }
    }
    auto structureVisible = [&](const CityStructureActor& structure)
    {
        return structure.IsVisible() &&
               std::abs(structure.X() - playerX) < size / (2 * unit) + structure.m_Width / 2 + 1 &&
               std::abs(structure.Y() - playerY) < size / (2 * unit) + structure.m_Depth / 2 + 1;
    };
    for (const auto* structure : m_Scene.FindAll<CityStructureActor>())
    {
        if (structureVisible(*structure) && structure->m_Kind == CityStructureKind::Square)
        {
            rect(structure->X() - structure->m_Width / 2,
                 structure->Y() - structure->m_Depth / 2,
                 structure->m_Width,
                 structure->m_Depth,
                 {0.54f, 0.55f, 0.51f});
        }
    }
    for (const auto* house : m_Scene.FindAll<HouseActor>())
    {
        if (!near(*house))
        {
            continue;
        }
        rect(house->X() - 1.5, house->Y() - 1.3, 3, 2.6, {0.13f, 0.16f, 0.13f});
        const Color roof = house->roof;
        rect(house->X() - 1.4, house->Y() - 1.2, 1.4, 2.4, roof);
        rect(house->X(), house->Y() - 1.2, 1.4, 2.4, {roof.r * 0.7f, roof.g * 0.7f, roof.b * 0.7f});
        r.Line(point(house->X(), house->Y() - 1.2),
               point(house->X(), house->Y() + 1.2),
               1.2f,
               {0.72f, 0.57f, 0.38f});
    }
    for (const auto* facility : m_Scene.FindAll<VillageFacilityActor>())
    {
        if (!near(*facility))
        {
            continue;
        }
        const double x = facility->X();
        const double y = facility->Y();
        if (facility->m_Kind == VillageFacilityKind::MarketStall)
        {
            for (int stripe = 0; stripe < 6; ++stripe)
            {
                rect(x - 1.35 + stripe * 0.45,
                     y - 0.85,
                     0.45,
                     1.8,
                     stripe % 2 ? Color{0.85f, 0.77f, 0.58f} : Color{0.58f, 0.29f, 0.22f});
            }
        }
        else if (facility->m_Kind == VillageFacilityKind::BellTower)
        {
            rect(x - 1.45, y - 1.45, 2.9, 2.9, {0.65f, 0.63f, 0.53f});
            rect(x - 1.1,
                 y - 1.1,
                 2.2,
                 2.2,
                 m_Story.quest >= 3 ? Color{0.32f, 0.33f, 0.28f} : Color{0.48f, 0.26f, 0.19f});
            r.Line(point(x - 1, y - 1), point(x + 1, y + 1), 1.5f, {0.76f, 0.69f, 0.50f});
        }
    }
    for (const auto* hearth : m_Scene.FindAll<HearthActor>())
    {
        if (near(*hearth))
        {
            r.Ellipse(point(hearth->X(), hearth->Y()), 4, 4, {0.93f, 0.49f, 0.17f});
        }
    }
    for (const auto* structure : m_Scene.FindAll<CityStructureActor>())
    {
        if (!structureVisible(*structure) || structure->m_Kind == CityStructureKind::Square ||
            structure->m_Kind == CityStructureKind::Sign)
        {
            continue;
        }
        const bool roof = structure->m_Kind == CityStructureKind::Keep ||
                          structure->m_Kind == CityStructureKind::Tower;
        rect(structure->X() - structure->m_Width / 2,
             structure->Y() - structure->m_Depth / 2,
             structure->m_Width,
             structure->m_Depth,
             roof ? Color{0.26f, 0.32f, 0.44f} : Color{0.62f, 0.64f, 0.58f});
        if (roof)
        {
            r.Line(point(structure->X(), structure->Y() - structure->m_Depth / 2),
                   point(structure->X(), structure->Y() + structure->m_Depth / 2),
                   1.3f,
                   {0.66f, 0.70f, 0.74f});
        }
    }
    for (const auto* actor : m_Scene.FindAll<StoryActor>())
    {
        if (actor->marker != 7 || !near(*actor))
        {
            continue;
        }
        const Point p = point(actor->X(), actor->Y());
        const bool flying = m_Story.quest < 4 || m_Story.quest == 30;
        const float span = flying ? 49.0f : 23.0f;
        const Color hide =
            m_Story.quest >= 38 ? Color{0.79f, 0.76f, 0.65f} : Color{0.38f, 0.11f, 0.08f};
        for (float side : {-1.0f, 1.0f})
        {
            r.Polygon({{p.x + 5, p.y + side * 5},
                       {p.x + 14, p.y + side * span},
                       {p.x - 20, p.y + side * span * 0.65f},
                       {p.x - 11, p.y + side * 5}},
                      hide);
        }
        r.Line({p.x - 13, p.y}, {p.x - 32, p.y + 5}, 3, hide);
        r.Ellipse(p, 14, 6, hide);
        r.Ellipse({p.x + 19, p.y}, 7, 4, hide);
    }
    for (const auto* npc : m_Scene.FindAll<NPCActor>())
    {
        if (!near(*npc))
        {
            continue;
        }
        const Point p = point(npc->X(), npc->Y());
        r.Ellipse(p, 2.8f, 2, npc->coat);
        r.Ellipse({p.x, p.y - 1}, 1.4f, 1.4f, {0.83f, 0.68f, 0.47f});
    }
    for (const auto* enemy : m_Scene.FindAll<Enemy>())
    {
        if (!near(*enemy) || enemy->health <= 0)
        {
            continue;
        }
        const Point p = point(enemy->X(), enemy->Y());
        r.Ellipse(p, enemy->boss ? 5 : 3.5f, enemy->boss ? 4 : 2.2f, {0.77f, 0.26f, 0.21f});
        r.Ellipse({p.x + 2, p.y}, 2, 1.7f, {0.43f, 0.20f, 0.15f});
    }
    Position2D target;
    std::wstring label;
    if (QuestNavigationTarget(target, label))
    {
        const Point p = point(target.x, target.y);
        r.Polygon({{p.x, p.y - 5}, {p.x + 5, p.y}, {p.x, p.y + 5}, {p.x - 5, p.y}},
                  {1, 0.82f, 0.30f});
    }
    const Point player = point(playerX, playerY);
    r.Ellipse(player, 4.5f, 4.5f, {0.08f, 0.12f, 0.12f});
    r.Rect(player.x - 3, player.y - 1, 6, 5, {0.95f, 0.88f, 0.60f});
    r.Ellipse({player.x, player.y - 2}, 2, 2, {0.87f, 0.72f, 0.51f});
    r.Flush();
    glScissor(oldScissor[0], oldScissor[1], oldScissor[2], oldScissor[3]);
    if (!wasScissored)
    {
        glDisable(GL_SCISSOR_TEST);
    }
    r.Text(left, top - 7, L"주변 지도 · 탑뷰", {0.90f, 0.85f, 0.69f});
    r.Text(left + size - 14, top - 7, "N", {0.76f, 0.87f, 0.87f});
    r.Text(left, top + size + 19, L"금빛: 목표  ·  빨강: 적", {0.89f, 0.77f, 0.51f});
    static auto nextLog = std::chrono::steady_clock::time_point{};
    if (drawStart >= nextLog)
    {
        nextLog = drawStart + std::chrono::seconds(10);
        RenderProfiler::Event("minimap mode=top_down tiles=961 extent=30 cpu_ms=" +
                              std::to_string(std::chrono::duration<double, std::milli>(
                                                 std::chrono::steady_clock::now() - drawStart)
                                                 .count()));
    }
}
