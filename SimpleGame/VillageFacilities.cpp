#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>

VillageFacilityActor::VillageFacilityActor(
    World& world, VillageFacilityKind kind, double x, double y, int variant, int quarterTurns)
    : WorldActor(world), m_Kind(kind), m_Variant(variant), m_QuarterTurns(quarterTurns % 4)
{
    SetLocalPosition(x, y);
    tickEnabled = false;
    layer = kind == VillageFacilityKind::Garden || kind == VillageFacilityKind::MarketSquare ||
                    kind == VillageFacilityKind::TowerSquare ||
                    kind == VillageFacilityKind::PrimalAltarCourt
                ? RenderLayer::GroundEffects
                : RenderLayer::World;
    occludesPlayer =
        kind == VillageFacilityKind::MarketStall || kind == VillageFacilityKind::BellTower;
    if (kind == VillageFacilityKind::MarketStall)
    {
        const bool sideways = m_QuarterTurns % 2 != 0;
        drawHalfSize = sideways ? Position2D{0.65, 1.15} : Position2D{1.15, 0.65};
        SetCollisionBox(drawHalfSize.x, drawHalfSize.y);
        depthOffset = drawHalfSize.y;
    }
    if (kind == VillageFacilityKind::BellTower)
    {
        SetCollisionBox(1.15, 1.15);
        depthOffset = 1.15;
    }
    switch (kind)
    {
    case VillageFacilityKind::PrimalAltar:
        drawHalfSize = {4.85, 2.15};
        break;
    case VillageFacilityKind::PrimalAltarCourt:
        drawHalfSize = {7.0, 7.5};
        break;
    case VillageFacilityKind::PrimalAltarRecord:
        drawHalfSize = {0.52, 0.72};
        break;
    case VillageFacilityKind::PrimalAltarGatePillar:
        drawHalfSize = {0.78, 0.78};
        break;
    default:
        return;
    }
    if (kind != VillageFacilityKind::PrimalAltarCourt)
    {
        occludesPlayer = true;
        SetCollisionBox(drawHalfSize.x, drawHalfSize.y);
        depthOffset = drawHalfSize.x + drawHalfSize.y;
    }
}

void VillageFacilityActor::Draw(Renderer& r) const
{
    const char* shrineAsset = nullptr;
    switch (m_Kind)
    {
    case VillageFacilityKind::PrimalAltar:
        shrineAsset = "file:LowPolyWorld/Environment/PrimalAltar/Sanctum";
        break;
    case VillageFacilityKind::PrimalAltarCourt:
        shrineAsset = "file:LowPolyWorld/Environment/PrimalAltar/Court";
        break;
    case VillageFacilityKind::PrimalAltarRecord:
        shrineAsset = "file:LowPolyWorld/Environment/PrimalAltar/RecordStele";
        break;
    case VillageFacilityKind::PrimalAltarGatePillar:
        shrineAsset = "file:LowPolyWorld/Environment/PrimalAltar/GatePillar";
        break;
    default:
        break;
    }
    if (shrineAsset)
    {
        ArtDrawRequest model;
        model.asset = shrineAsset;
        model.origin = m_World.Project(X(), Y());
        model.zoom = m_World.m_Zoom;
        model.yaw = m_QuarterTurns * 1.57079633f;
        model.fadeOccluder = occludesPlayer;
        r.DrawArtAsset(model);
        return;
    }
    if (m_Kind == VillageFacilityKind::MarketStall)
    {
        if (m_World.DrawEnvironment(r,
                                    "ENV_ERD_Market_Stall",
                                    X(),
                                    Y(),
                                    2.7f,
                                    1.8f,
                                    2.4f,
                                    3.14159265f + m_QuarterTurns * 1.57079633f,
                                    true))
        {
            return;
        }
    }
    else if (m_Kind == VillageFacilityKind::BellTower)
    {
        const bool ruined = m_World.m_Story.quest >= 3;
        if (m_World.DrawEnvironment(r,
                                    ruined ? "ENV_ERD_BellTower_Ruined"
                                           : "ENV_ERD_BellTower_Intact",
                                    X(),
                                    Y(),
                                    3.0f,
                                    3.0f,
                                    ruined ? 3.0f : 9.1f,
                                    3.14159265f,
                                    true))
        {
            if (m_World.m_Village.festivalSupported)
            {
                for (int lamp = 0; lamp < 5; ++lamp)
                {
                    m_World.DrawEnvironment(r,
                                            "ENV_ERD_Festival_Lantern",
                                            X() - 1 + lamp * 0.5,
                                            Y() + 1.5,
                                            0.22f,
                                            0.22f,
                                            0.35f,
                                            0,
                                            true,
                                            24);
                }
            }
            return;
        }
    }
    const float z = m_World.m_Zoom;
    auto at = [&](double x, double y, float h = 0)
    {
        for (int turn = 0; turn < m_QuarterTurns; ++turn)
        {
            const double oldX = x;
            x = -y;
            y = oldX;
        }
        return m_World.Project(X() + x, Y() + y, h);
    };
    auto ground = [&](double x, double y, double w, double d, Color color)
    {
        r.Polygon({at(x, y), at(x + w, y), at(x + w, y + d), at(x, y + d)}, color);
    };
    auto box = [&](double x, double y, double w, double d, float bottom, float top, Color color)
    {
        const Color dark{color.r * 0.63f, color.g * 0.63f, color.b * 0.63f, color.a};
        const Color light{color.r * 1.12f, color.g * 1.12f, color.b * 1.12f, color.a};
        auto face = [&](double ax, double ay, double bx, double by, double nx, double ny)
        {
            for (int turn = 0; turn < m_QuarterTurns; ++turn)
            {
                const double previous = nx;
                nx = -ny;
                ny = previous;
            }
            if (nx + ny <= 0)
            {
                return;
            }
            const Color lower = nx > 0 ? dark : color;
            const Color upper = nx > 0 ? color : light;
            r.GradientQuad(
                {at(ax, ay, bottom), at(bx, by, bottom), at(bx, by, top), at(ax, ay, top)},
                {lower, lower, upper, upper});
        };
        face(x, y, x + w, y, 0, -1);
        face(x, y, x, y + d, -1, 0);
        face(x + w, y, x + w, y + d, 1, 0);
        face(x, y + d, x + w, y + d, 0, 1);
        r.Polygon({at(x, y, top), at(x + w, y, top), at(x + w, y + d, top), at(x, y + d, top)},
                  light);
    };
    const Color wood{0.42f, 0.27f, 0.15f};
    const Color stone{0.55f, 0.55f, 0.49f};
    if (m_Kind == VillageFacilityKind::Garden)
    {
        const double scale = LevelOne::FacilityScale;
        ground(-LevelOne::GardenWidth / 2,
               -LevelOne::GardenDepth / 2,
               LevelOne::GardenWidth,
               LevelOne::GardenDepth,
               {0.42f, 0.34f, 0.23f});
        for (int row = 0; row < LevelOne::GardenRows; ++row)
        {
            const double y = -2.2 * scale + row * (4.5 * scale / LevelOne::GardenRows);
            for (int side = 0; side < 2; ++side)
            {
                const double x = (side == 0 ? -2.1 : 0.35) * scale;
                const double bedWidth = 1.75 * scale;
                ground(x, y, bedWidth, 0.65, {0.25f, 0.18f, 0.11f});
                r.Line(at(x, y + 0.57), at(x + bedWidth, y + 0.57), 2 * z, {0.53f, 0.37f, 0.21f});
                for (int plant = 0; plant < LevelOne::GardenPlantsPerBed; ++plant)
                {
                    const double px = x + (plant + 0.5) * bedWidth / LevelOne::GardenPlantsPerBed;
                    const double py = y + 0.32;
                    const float height = 8.0f + (plant + row) % 3 * 2.0f;
                    r.Ellipse(at(px, py), 5 * z, 2 * z, {0.06f, 0.09f, 0.04f, 0.35f});
                    r.Line(at(px, py), at(px, py, height), 1.6f * z, {0.27f, 0.43f, 0.13f});
                    r.Line(at(px, py, height * 0.5f),
                           at(px - 0.08, py, height),
                           2.5f * z,
                           {0.41f, 0.64f, 0.22f});
                    r.Line(at(px, py, height * 0.55f),
                           at(px + 0.09, py, height - 1),
                           2.5f * z,
                           {0.20f, 0.48f, 0.22f});
                    if (row % 2 == 0)
                    {
                        r.Ellipse(at(px, py, height), 2.6f * z, 2 * z, {0.72f, 0.48f, 0.27f});
                    }
                }
            }
        }
        ground(-0.17 * scale, -2.4 * scale, 0.34 * scale, 4.8 * scale, {0.16f, 0.33f, 0.35f});
        r.Line(at(-0.09 * scale, -2.3 * scale),
               at(-0.09 * scale, 2.3 * scale),
               1 * z,
               {0.56f, 0.74f, 0.67f, 0.65f});
        for (int bridge = 0; bridge < 3; ++bridge)
        {
            ground(-0.25 * scale, (-1.55 + bridge * 1.65) * scale, 0.5 * scale, 0.2, wood);
        }
        // Low boundary rails leave the central entrance open.
        for (int side : {-1, 1})
        {
            const double length = 4.8 * scale;
            const int segments = static_cast<int>(std::ceil(length / 2.0));
            const float span = static_cast<float>(length / segments);
            bool modeledFence = true;
            for (int segment = 0; segment < segments; ++segment)
            {
                modeledFence = m_World.DrawEnvironment(r,
                                                       "ENV_ERD_Fence_2m",
                                                       X() + side * 2.35 * scale,
                                                       Y() - length / 2 + (segment + 0.5) * span,
                                                       span,
                                                       0.10f,
                                                       0.56f,
                                                       1.57079633f,
                                                       true) &&
                               modeledFence;
            }
            if (modeledFence)
            {
                continue;
            }
            r.Line(at(side * 2.35 * scale, -2.4 * scale, 12),
                   at(side * 2.35 * scale, 2.4 * scale, 12),
                   2 * z,
                   wood);
            const int posts = static_cast<int>(std::ceil(6 * scale));
            for (int post = 0; post < posts; ++post)
            {
                const double y = (-2.4 + post * 4.8 / (posts - 1)) * scale;
                r.Line(at(side * 2.35 * scale, y), at(side * 2.35 * scale, y, 18), 3 * z, wood);
            }
        }
        if (!m_World.DrawEnvironment(r,
                                     "ENV_ERD_Crate",
                                     X() + 1.8 * scale,
                                     Y() + 2.15 * scale,
                                     0.4f,
                                     0.35f,
                                     0.375f,
                                     0,
                                     true))
        {
            box(1.6 * scale, 2.0 * scale, 0.4, 0.35, 0, 12, wood);
        }
    }
    else if (m_Kind == VillageFacilityKind::TowerSquare)
    {
        // The market uses the ordinary generated village terrain; only the tower is paved.
        const double w = 3.4;
        const double d = 3.4;
        ground(-w / 2, -d / 2, w, d, {0.44f, 0.43f, 0.37f});
        for (int row = 0; row < static_cast<int>(d * 2); ++row)
        {
            for (int col = 0; col < static_cast<int>(w * 2); ++col)
            {
                const float tint = ((row * 7 + col * 3) % 5) * 0.018f;
                ground(-w / 2 + col * 0.5 + 0.025,
                       -d / 2 + row * 0.5 + 0.025,
                       (std::min)(0.45, w - col * 0.5 - 0.025),
                       (std::min)(0.45, d - row * 0.5 - 0.025),
                       {0.52f + tint, 0.50f + tint, 0.43f + tint});
            }
        }
        if (m_Kind == VillageFacilityKind::TowerSquare)
        {
            r.Ellipse(at(1.1, 1.7), 70 * z, 25 * z, {0.03f, 0.05f, 0.06f, 0.24f});
        }
    }
    else if (m_Kind == VillageFacilityKind::MarketStall)
    {
        const Color fabrics[] = {{0.68f, 0.28f, 0.20f},
                                 {0.30f, 0.46f, 0.42f},
                                 {0.71f, 0.57f, 0.29f},
                                 {0.36f, 0.36f, 0.55f}};
        const Color cloth = fabrics[m_Variant % 4];
        box(-1.15, -0.65, 2.3, 1.3, 0, 26, wood);
        for (int plank = 0; plank < 6; ++plank)
        {
            const double x = -1.1 + plank * 0.4;
            r.Line(at(x, 0.66, 2), at(x, 0.66, 24), 1 * z, {0.23f, 0.15f, 0.09f});
        }
        for (int side : {-1, 1})
        {
            r.Line(at(side * 1.1, 0.6), at(side * 1.1, 0.6, 69), 4 * z, wood);
        }
        for (int stripe = 0; stripe < 8; ++stripe)
        {
            const double x = -1.35 + stripe * 0.3375;
            const Color color = stripe % 2 ? Color{0.88f, 0.80f, 0.62f} : cloth;
            r.Polygon({at(x, -0.85, 77),
                       at(x + 0.3375, -0.85, 77),
                       at(x + 0.3375, 0.95, 60),
                       at(x, 0.95, 60)},
                      color);
            r.Line(at(x, 0.95, 60), at(x + 0.3375, 0.95, 60), 5 * z, color);
        }
        for (int basket = 0; basket < 3; ++basket)
        {
            const double x = -0.85 + basket * 0.65;
            box(x, -0.15, 0.48, 0.5, 26, 33, {0.57f, 0.39f, 0.20f});
            for (int item = 0; item < 4; ++item)
            {
                const Color goods = m_Variant == 0   ? Color{0.76f, 0.35f, 0.22f}
                                    : m_Variant == 1 ? Color{0.34f, 0.62f, 0.25f}
                                    : m_Variant == 2 ? Color{0.86f, 0.69f, 0.38f}
                                                     : Color{0.66f, 0.70f, 0.71f};
                r.Ellipse(at(x + 0.10 + item % 2 * 0.21, -0.06 + item / 2 * 0.2, 36),
                          5 * z,
                          3.5f * z,
                          goods);
            }
        }
        const Point lamp = at(1.1, 0.6, 49);
        r.Rect(lamp.x - 4 * z, lamp.y - 6 * z, 8 * z, 12 * z, {0.18f, 0.15f, 0.10f});
        r.Ellipse(lamp, 2.5f * z, 4 * z, {1.0f, 0.68f, 0.28f, 1, 1.7f});
    }
    else if (m_Kind == VillageFacilityKind::BellTower)
    {
        const bool ruined = m_World.m_Story.quest >= 3;
        box(-1.45, -1.45, 2.9, 2.9, 0, 9, stone);
        box(-1.3, -1.3, 2.6, 2.6, 9, 18, stone);
        const float height = ruined ? 76.0f : 216.0f;
        box(-1.1, -1.1, 2.2, 2.2, 18, height, stone);
        // Mortar courses and staggered joints follow both visible stone faces.
        for (float h = 27; h < height; h += 12)
        {
            r.Line(at(-1.1, 1.105, h), at(1.1, 1.105, h), 1 * z, {0.30f, 0.32f, 0.29f, 0.6f});
            r.Line(at(1.105, -1.1, h), at(1.105, 1.1, h), 1 * z, {0.24f, 0.26f, 0.25f, 0.6f});
            const double offset = static_cast<int>(h) % 24 == 3 ? -0.55 : 0;
            r.Line(
                at(offset, 1.11, h), at(offset, 1.11, h + 11), 1 * z, {0.30f, 0.32f, 0.29f, 0.6f});
        }
        for (int side : {-1, 1})
        {
            box(side < 0 ? -1.4 : 1.05,
                0.8,
                0.35,
                0.6,
                18,
                ruined ? 65 : 144,
                {0.62f, 0.60f, 0.51f});
        }
        // Recessed entry and narrow window on the front wall.
        r.Polygon({at(-0.35, 1.12, 18),
                   at(0.35, 1.12, 18),
                   at(0.35, 1.12, 49),
                   at(0, 1.12, 58),
                   at(-0.35, 1.12, 49)},
                  {0.15f, 0.17f, 0.15f});
        if (!ruined)
        {
            r.Polygon({at(-0.18, 1.12, 96),
                       at(0.18, 1.12, 96),
                       at(0.18, 1.12, 121),
                       at(0, 1.12, 128),
                       at(-0.18, 1.12, 121)},
                      {0.17f, 0.21f, 0.21f});
            r.Line(at(-0.25, 1.13, 95), at(0.25, 1.13, 95), 3 * z, {0.71f, 0.67f, 0.55f});
            box(-1.22, -1.22, 2.44, 2.44, 149, 158, {0.67f, 0.64f, 0.54f});
            r.Polygon({at(-0.65, 1.13, 166),
                       at(0.65, 1.13, 166),
                       at(0.65, 1.13, 197),
                       at(0, 1.13, 207),
                       at(-0.65, 1.13, 197)},
                      {0.13f, 0.17f, 0.18f});
            const Point bell = at(0, 1.14, 182);
            r.Ellipse(bell, 12 * z, 17 * z, {0.71f, 0.50f, 0.22f});
            r.Ellipse({bell.x, bell.y + 12 * z}, 17 * z, 5 * z, {0.90f, 0.69f, 0.32f});
            r.Line(at(0, 1.14, 203), at(0, 1.14, 188), 2 * z, wood);
            box(-1.3, -1.3, 2.6, 2.6, 216, 225, stone);
            const Point peak = at(0, 0, 276);
            r.Polygon({at(-1.5, 1.5, 225), at(1.5, 1.5, 225), peak}, {0.48f, 0.27f, 0.20f});
            r.Polygon({at(1.5, 1.5, 225), at(1.5, -1.5, 225), peak}, {0.29f, 0.18f, 0.17f});
            for (int tile = 0; tile < 4; ++tile)
            {
                const float h = 233 + tile * 9.0f;
                const double width = 1.25 - tile * 0.24;
                r.Line(at(-width, width, h), at(width, width, h), 1 * z, {0.65f, 0.38f, 0.25f});
            }
            r.Line(peak, at(0, 0, 291), 2 * z, {0.73f, 0.66f, 0.44f});
        }
        else
        {
            for (int rock = 0; rock < 7; ++rock)
            {
                const double x = -1.4 + rock * 0.45;
                box(x, 1.2 + rock % 2 * 0.22, 0.35, 0.38, 0, 9 + rock % 3 * 6, stone);
            }
            r.Line(at(-0.7, 1.13, 72), at(-0.15, 1.13, 51), 2 * z, {0.20f, 0.23f, 0.22f});
        }
        if (m_World.m_Village.festivalSupported)
        {
            for (int lamp = 0; lamp < 5; ++lamp)
            {
                r.Ellipse(at(-1.0 + lamp * 0.5, 1.5, 28), 3 * z, 5 * z, {1.0f, 0.65f, 0.25f, 1, 2});
            }
        }
    }
}
