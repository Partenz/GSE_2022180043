#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>

CityStructureActor::CityStructureActor(World& world,
                                       double x,
                                       double y,
                                       double width,
                                       double depth,
                                       float height,
                                       CityStructureKind kind)
    : WorldActor(world), m_Width(width), m_Depth(depth), m_Height(height), m_Kind(kind),
      m_CrenellationsAlongX(width >= depth)
{
    SetLocalPosition(x, y);
    tickEnabled = false;
    drawOrder = 1;
    layer = kind == CityStructureKind::Square ? RenderLayer::GroundEffects : RenderLayer::World;
    occludesPlayer = kind != CityStructureKind::Square && kind != CityStructureKind::Sign;
    depthOffset = depth / 2;
    if (kind != CityStructureKind::Square && kind != CityStructureKind::Sign)
    {
        drawHalfSize = {width / 2, depth / 2};
        SetCollisionBox(width / 2, depth / 2);
    }
}

bool CityStructureActor::CanInteract() const
{
    return m_Kind == CityStructureKind::Sign;
}

std::wstring CityStructureActor::InteractionLabel() const
{
    return X() < LevelOne::CapitalX - 25 ? L"E 레벤하임 길목 안내" : L"E 발테른 성도 안내";
}

void CityStructureActor::Interact()
{
    m_World.m_ObjectTitle = X() < LevelOne::CapitalX - 25 ? L"레벤하임 길목" : L"발테른 성도";
    m_World.m_ObjectMessage = X() < LevelOne::CapitalX - 25
                                  ? L"동쪽 큰길을 따라 발테른 성도로 향하세요. 서쪽 성문으로 "
                                    L"들어가 북쪽 성채 광장에서 백작의 초대를 확인할 수 있습니다."
                                  : L"백작 로데릭 발테른의 성채입니다. 성채 앞 광장에서 현재 "
                                    L"이야기 표식과 E로 상호작용하세요. 성 안은 안전 구역입니다.";
}

void CityStructureActor::Draw(Renderer& r) const
{
    const char* asset = nullptr;
    float width = static_cast<float>(m_Width);
    float depth = static_cast<float>(m_Depth);
    float height = m_Height / 32.0f;
    float yaw = 3.14159265f;
    if (m_Kind == CityStructureKind::Wall)
    {
        asset = "ENV_VAL_Wall_4m";
        height = (m_Height + 10) / 32.0f;
        if (!m_CrenellationsAlongX)
        {
            std::swap(width, depth);
            yaw = 1.57079633f;
        }
        // The 4m wall body has a 4.1m cap. Join bodies, not only overhanging caps.
        width *= 4.1f / 4.0f;
    }
    else if (m_Kind == CityStructureKind::Tower)
    {
        asset = "ENV_VAL_Tower_Square";
        height = (m_Height + 35) / 32.0f;
    }
    else if (m_Kind == CityStructureKind::Keep)
    {
        asset = "ENV_VAL_Keep_Hall";
        height = (m_Height + 60) / 32.0f;
    }
    else if (m_Kind == CityStructureKind::Sign)
    {
        asset = "ENV_ROAD_Signpost";
        width = 1.3f;
        depth = 0.18f;
        height = 1.6f;
    }
    if (asset && m_World.DrawEnvironment(r, asset, X(), Y(), width, depth, height, yaw, true))
    {
        if (m_Kind == CityStructureKind::Sign)
        {
            const Point label = m_World.Project(X(), Y(), 60);
            r.Text(label.x - 38 * m_World.m_Zoom,
                   label.y,
                   X() < LevelOne::CapitalX - 25 ? L"발테른 성도 →" : L"발테른 성채",
                   {0.92f, 0.82f, 0.62f});
        }
        return;
    }
    const float zoom = m_World.m_Zoom;
    auto at = [&](double x, double y, float height = 0)
    {
        return m_World.Project(X() + x, Y() + y, height);
    };
    auto box =
        [&](double x, double y, double width, double depth, float bottom, float top, Color color)
    {
        auto face = [&](double ax, double ay, double bx, double by, float shade)
        {
            const Color base{color.r * shade, color.g * shade, color.b * shade};
            const Color lower{base.r * 0.90f, base.g * 0.90f, base.b * 0.90f};
            const Color upper{base.r * 1.07f, base.g * 1.07f, base.b * 1.07f};
            r.GradientQuad(
                {at(ax, ay, bottom), at(bx, by, bottom), at(bx, by, top), at(ax, ay, top)},
                {lower, lower, upper, upper});
            const double length = std::hypot(bx - ax, by - ay);
            auto joint = [&](double distance, float height)
            {
                const double t = distance / length;
                return at(ax + (bx - ax) * t, ay + (by - ay) * t, height);
            };
            const Color mortar{base.r * 0.51f, base.g * 0.53f, base.b * 0.53f, 0.75f};
            constexpr float courseHeight = 12;
            constexpr double stoneWidth = 1.2;
            for (float height = std::ceil(bottom / courseHeight) * courseHeight; height < top;
                 height += courseHeight)
            {
                if (height > bottom + 0.1f)
                {
                    r.Line(joint(0, height), joint(length, height), 0.85f * zoom, mortar);
                }
            }
            const int firstCourse = static_cast<int>(std::floor(bottom / courseHeight));
            const int lastCourse = static_cast<int>(std::ceil(top / courseHeight));
            for (int course = firstCourse; course < lastCourse; ++course)
            {
                const float lo = (std::max)(bottom, course * courseHeight);
                const float hi = (std::min)(top, (course + 1) * courseHeight);
                // Anchor joints in world space so adjacent wall spans share the same coursing.
                const double origin = bx != ax ? X() + ax : Y() + ay;
                const double stagger = course % 2 ? stoneWidth / 2 : 0;
                const double first = std::floor((origin - stagger) / stoneWidth) + 1;
                for (double distance = first * stoneWidth + stagger - origin;
                     distance < length - 0.04;
                     distance += stoneWidth)
                {
                    r.Line(joint(distance, lo), joint(distance, hi), 0.85f * zoom, mortar);
                }
            }
        };
        // Draw the back surfaces first; both inward and outward wall faces share coursing.
        face(x, y, x + width, y, 0.80f);
        face(x, y, x, y + depth, 0.74f);
        face(x + width, y, x + width, y + depth, 0.65f);
        face(x, y + depth, x + width, y + depth, 1.0f);
        r.Polygon({at(x, y, top),
                   at(x + width, y, top),
                   at(x + width, y + depth, top),
                   at(x, y + depth, top)},
                  {color.r * 1.1f, color.g * 1.1f, color.b * 1.1f});
    };
    if (m_Kind == CityStructureKind::Square)
    {
        for (int y = 0; y < static_cast<int>(m_Depth); ++y)
        {
            for (int x = 0; x < static_cast<int>(m_Width); ++x)
            {
                const double a = -m_Width / 2 + x;
                const double b = -m_Depth / 2 + y;
                const float tint = (x + y * 3) % 4 * 0.015f;
                r.Polygon({at(a, b), at(a + 0.96, b), at(a + 0.96, b + 0.96), at(a, b + 0.96)},
                          {0.53f + tint, 0.53f + tint, 0.48f + tint});
            }
        }
        return;
    }
    if (m_Kind == CityStructureKind::Sign)
    {
        r.Line(at(0, 0), at(0, 0, 39), 4 * zoom, {0.35f, 0.24f, 0.15f});
        const Point p = at(0, 0, 42);
        r.Rect(p.x - 28 * zoom, p.y - 10 * zoom, 56 * zoom, 19 * zoom, {0.46f, 0.33f, 0.20f});
        r.Text(p.x - 38 * zoom,
               p.y - 15 * zoom,
               X() < LevelOne::CapitalX - 25 ? L"발테른 성도 →" : L"발테른 성채",
               {0.92f, 0.82f, 0.62f});
        return;
    }
    const double x = -m_Width / 2;
    const double y = -m_Depth / 2;
    box(x, y, m_Width, m_Depth, 0, m_Height, {0.54f, 0.56f, 0.54f});
    if (m_Kind == CityStructureKind::Wall || m_Kind == CityStructureKind::Tower)
    {
        const bool alongX = m_CrenellationsAlongX;
        const double length = alongX ? m_Width : m_Depth;
        const int count = (std::max)(1, static_cast<int>(std::round(length / 1.3)));
        const double pitch = length / count;
        const double merlonWidth = (std::min)(0.7, pitch * 0.65);
        for (int merlon = 0; merlon < count; ++merlon)
        {
            const double offset = merlon * pitch + (pitch - merlonWidth) / 2;
            box(x + (alongX ? offset : 0),
                y + (alongX ? 0 : offset),
                alongX ? merlonWidth : m_Width,
                alongX ? m_Depth : merlonWidth,
                m_Height,
                m_Height + 10,
                {0.63f, 0.64f, 0.59f});
        }
    }
    if (m_Kind == CityStructureKind::Tower || m_Kind == CityStructureKind::Keep)
    {
        // Close all four pitched surfaces. Two triangles left the rear roof exposed.
        box(x - 0.1,
            y - 0.1,
            m_Width + 0.2,
            m_Depth + 0.2,
            m_Height - 4,
            m_Height + 1,
            {0.63f, 0.64f, 0.59f});
        const Point a = at(x - 0.25, y - 0.25, m_Height + 1);
        const Point b = at(x + m_Width + 0.25, y - 0.25, m_Height + 1);
        const Point c = at(x + m_Width + 0.25, y + m_Depth + 0.25, m_Height + 1);
        const Point d = at(x - 0.25, y + m_Depth + 0.25, m_Height + 1);
        const double ridge = m_Kind == CityStructureKind::Keep ? m_Width * 0.30 : 0.0;
        const float roofHeight = m_Height + (m_Kind == CityStructureKind::Keep ? 60 : 35);
        const Point ridgeLeft = at(-ridge, 0, roofHeight);
        const Point ridgeRight = at(ridge, 0, roofHeight);

        struct RoofPatch
        {
            std::array<Point, 4> points;
            Color color;
            double depth;
        };

        std::array<RoofPatch, 4> patches = {
            {{{a, b, ridgeRight, ridgeLeft}, {0.23f, 0.29f, 0.40f}, y},
             {{a, d, ridgeLeft, ridgeLeft}, {0.25f, 0.31f, 0.43f}, x},
             {{b, c, ridgeRight, ridgeRight}, {0.16f, 0.21f, 0.31f}, x + m_Width},
             {{d, c, ridgeRight, ridgeLeft}, {0.30f, 0.37f, 0.50f}, y + m_Depth}}};
        std::stable_sort(patches.begin(),
                         patches.end(),
                         [](const RoofPatch& lhs, const RoofPatch& rhs)
                         {
                             return lhs.depth < rhs.depth;
                         });
        for (const auto& patch : patches)
        {
            r.GradientQuad(patch.points, {patch.color, patch.color, patch.color, patch.color});
            auto surface = [&](float u, float v)
            {
                const Point eave{patch.points[0].x + (patch.points[1].x - patch.points[0].x) * u,
                                 patch.points[0].y + (patch.points[1].y - patch.points[0].y) * u,
                                 patch.points[0].height +
                                     (patch.points[1].height - patch.points[0].height) * u};
                const Point ridgePoint{
                    patch.points[3].x + (patch.points[2].x - patch.points[3].x) * u,
                    patch.points[3].y + (patch.points[2].y - patch.points[3].y) * u,
                    patch.points[3].height + (patch.points[2].height - patch.points[3].height) * u};
                return Point{eave.x + (ridgePoint.x - eave.x) * v,
                             eave.y + (ridgePoint.y - eave.y) * v,
                             eave.height + (ridgePoint.height - eave.height) * v + 0.05f};
            };
            const Color seam{
                patch.color.r * 1.35f, patch.color.g * 1.30f, patch.color.b * 1.20f, 0.60f};
            for (int row = 1; row < 8; ++row)
            {
                const float v = row / 8.0f;
                r.Line(surface(0, v), surface(1, v), 0.75f * zoom, seam);
                for (int tile = 0; tile < 6; ++tile)
                {
                    const float u = (tile + (row % 2 ? 0.5f : 1.0f)) / 6.0f;
                    if (u < 1)
                    {
                        r.Line(surface(u, (row - 1) / 8.0f), surface(u, v), 0.65f * zoom, seam);
                    }
                }
            }
            r.Line(patch.points[0], patch.points[1], 1.7f * zoom, {0.10f, 0.15f, 0.23f});
        }
        r.Line(ridgeLeft, ridgeRight, 2.0f * zoom, {0.48f, 0.53f, 0.62f});
        const int windowCount = m_Kind == CityStructureKind::Keep ? 7 : 1;
        for (int window = 0; window < windowCount; ++window)
        {
            const double wx =
                windowCount > 1 ? -m_Width * 0.4 + window * m_Width * 0.8 / (windowCount - 1) : 0;
            r.Polygon({at(wx - 0.18, y + m_Depth + 0.02, m_Height - 38),
                       at(wx + 0.18, y + m_Depth + 0.02, m_Height - 38),
                       at(wx + 0.18, y + m_Depth + 0.02, m_Height - 18),
                       at(wx - 0.18, y + m_Depth + 0.02, m_Height - 18)},
                      {0.14f, 0.20f, 0.23f});
        }
        const double bannerX = m_Width / 2 - 0.4;
        const double bannerY = m_Depth / 2 + 0.03;
        r.Polygon({at(bannerX, bannerY, m_Height - 43),
                   at(bannerX + 0.34, bannerY, m_Height - 43),
                   at(bannerX + 0.34, bannerY, m_Height - 75),
                   at(bannerX, bannerY, m_Height - 75)},
                  {0.22f, 0.31f, 0.59f});
        r.Line(at(bannerX + 0.16, bannerY + 0.01, m_Height - 48),
               at(bannerX + 0.16, bannerY + 0.01, m_Height - 68),
               2 * zoom,
               {0.90f, 0.74f, 0.39f});
    }
    if (m_Kind == CityStructureKind::Keep)
    {
        // A two-storey residential keep, with buttresses and an arched main entrance.
        for (double side : {-1.0, 1.0})
        {
            box(side * (m_Width / 2 - 0.7) - 0.25,
                m_Depth / 2 - 0.1,
                0.5,
                0.65,
                0,
                m_Height - 12,
                {0.63f, 0.63f, 0.57f});
        }
        box(-m_Width / 2, m_Depth / 2, m_Width, 0.18, 93, 101, {0.66f, 0.65f, 0.59f});
        for (int window = 0; window < 6; ++window)
        {
            const double wx = -m_Width * 0.38 + window * m_Width * 0.76 / 5;
            const double wy = m_Depth / 2 + 0.03;
            r.Polygon({at(wx - 0.25, wy, 117),
                       at(wx + 0.25, wy, 117),
                       at(wx + 0.25, wy, 142),
                       at(wx, wy, 151),
                       at(wx - 0.25, wy, 142)},
                      {0.14f, 0.20f, 0.24f});
            r.Line(
                at(wx, wy + 0.01, 118), at(wx, wy + 0.01, 144), 1.5f * zoom, {0.71f, 0.66f, 0.51f});
        }
        r.Polygon({at(-1.25, m_Depth / 2 + 0.04),
                   at(1.25, m_Depth / 2 + 0.04),
                   at(1.25, m_Depth / 2 + 0.04, 52),
                   at(0, m_Depth / 2 + 0.04, 68),
                   at(-1.25, m_Depth / 2 + 0.04, 52)},
                  {0.20f, 0.15f, 0.12f});
        r.Line(at(0, m_Depth / 2 + 0.05, 0),
               at(0, m_Depth / 2 + 0.05, 55),
               2 * zoom,
               {0.49f, 0.38f, 0.23f});
    }
}

void World::InitializeCapital()
{
    m_CityRoot = m_Scene.Spawn<Actor>(m_Scene.Root()).Id();
    const double cx = LevelOne::CapitalX;
    const double cy = LevelOne::CapitalY;
    auto structure =
        [&](double x, double y, double width, double depth, float height, CityStructureKind kind)
    {
        // A long wall must interleave with nearby buildings and perpendicular walls.
        // Equal spans cover the original footprint exactly, including gate endpoints.
        const bool alongX = width >= depth;
        const double length = alongX ? width : depth;
        const int spans = kind == CityStructureKind::Wall
                              ? (std::max)(1, static_cast<int>(std::round(length / 1.3)))
                              : 1;
        const double pitch = length / spans;
        for (int span = 0; span < spans; ++span)
        {
            const double offset = -length / 2 + (span + 0.5) * pitch;
            auto& part = m_Scene.Spawn<CityStructureActor>(m_CityRoot,
                                                           *this,
                                                           cx + x + (alongX ? offset : 0),
                                                           cy + y + (alongX ? 0 : offset),
                                                           alongX ? pitch : width,
                                                           alongX ? depth : pitch,
                                                           height,
                                                           kind);
            part.m_CrenellationsAlongX = alongX;
        }
    };
    structure(0, 0, 11, 12, 0, CityStructureKind::Square);
    // Workplaces used by residents: a real central market, garden and bell tower.
    for (double side : {-1.0, 1.0})
    {
        for (double row : {-2.6, 2.6})
        {
            m_Scene.Spawn<VillageFacilityActor>(m_CityRoot,
                                                *this,
                                                VillageFacilityKind::MarketStall,
                                                cx + side * 4,
                                                cy + row,
                                                0,
                                                side < 0 ? 3 : 1);
        }
    }
    m_Scene.Spawn<VillageFacilityActor>(
        m_CityRoot, *this, VillageFacilityKind::Garden, cx, cy + 16);
    m_Scene.Spawn<VillageFacilityActor>(
        m_CityRoot, *this, VillageFacilityKind::BellTower, cx - 7, cy + 14);
    auto& castle = m_Scene.Spawn<CityStructureActor>(
        m_CityRoot, *this, cx, cy - 12, 12, 9, 205, CityStructureKind::Keep);
    structure(0, -5.8, 4, 2.5, 0, CityStructureKind::Square);
    // Align each side wall's outward face with the tower and the front wall's end.
    constexpr double towerOuterX = 10.5 + 4.5 / 2;
    constexpr double towerFrontY = -12.0 + 4.5 / 2;
    constexpr double sideWallWidth = 0.9;
    constexpr double frontWallY = -4.5;
    constexpr double frontWallDepth = 1.2;
    constexpr double frontWallOuterY = frontWallY + frontWallDepth / 2;
    constexpr double entranceHalfWidth = 2.45;
    constexpr double frontWallWidth = towerOuterX - entranceHalfWidth;
    for (double side : {-1.0, 1.0})
    {
        structure(side * 10.5, -12, 4.5, 4.5, 150, CityStructureKind::Tower);
        structure(side * 7.5, -12, 6, 4.5, 115, CityStructureKind::Wall);
        structure(side * 3.9, frontWallY, 2.5, 2.5, 92, CityStructureKind::Tower);
        structure(side * (towerOuterX - sideWallWidth / 2),
                  (towerFrontY + frontWallOuterY) / 2,
                  sideWallWidth,
                  frontWallOuterY - towerFrontY,
                  82,
                  CityStructureKind::Wall);
        structure(side * LevelOne::CapitalWallExtent, -14, 0.8, 22, 46, CityStructureKind::Wall);
        structure(side * LevelOne::CapitalWallExtent, 14, 0.8, 22, 46, CityStructureKind::Wall);
        structure(side * 14, LevelOne::CapitalWallExtent, 22, 0.8, 46, CityStructureKind::Wall);
        structure(side * (entranceHalfWidth + frontWallWidth / 2),
                  frontWallY,
                  frontWallWidth,
                  frontWallDepth,
                  62,
                  CityStructureKind::Wall);
        for (double y : {-24.0, 24.0})
        {
            structure(side * 24, y, 2.5, 2.5, 74, CityStructureKind::Tower);
        }
    }
    structure(0,
              -LevelOne::CapitalWallExtent,
              LevelOne::CapitalWallExtent * 2,
              0.8,
              46,
              CityStructureKind::Wall);
    structure(4, -3.5, 0.4, 0.4, 40, CityStructureKind::Sign);
    m_Scene.Spawn<CityStructureActor>(m_CityRoot,
                                      *this,
                                      LevelOne::InvitationWaypointX,
                                      -2,
                                      0.4,
                                      0.4,
                                      40,
                                      CityStructureKind::Sign);
    const wchar_t* names[] = {L"성문 경비병",
                              L"발테른 성도 상인",
                              L"발테른 성도 여관지기",
                              L"성채 시종",
                              L"로데릭 발테른 / 백작",
                              L"에드윈 발테른"};
    const Position2D positions[] = {{-14, 2}, {6, 3}, {-6, 3}, {-2, -4}, {1.4, -6}, {-1.4, -6}};
    const wchar_t* lines[] = {
        L"서쪽 성문을 통과하셨군요. 북쪽 성채 앞 광장으로 가시면 됩니다.",
        L"에르딘에서 올라온 물자가 이 광장에 모입니다. 성채는 북쪽에 있어요.",
        L"긴 길을 걸어오셨군요. 성벽 안에서 쉬어 가세요.",
        L"백작의 초대를 받았다면 성채 광장의 이야기 표식에서 E로 도착을 알리세요.",
        L"에르딘의 구조 기록을 들었소. 광장의 이야기 표식에서 다음 의뢰를 확인하시오.",
        L"아버지의 초대를 받으셨군요. 이곳에서 조사와 원정 준비를 진행합니다."};
    std::array<Position2D, LevelOne::ResidentsPerTown> homes{};
    homes[0] = {-11, 3};
    homes[1] = {11, 3};
    homes[2] = {-11, 10};
    homes[3] = {11, 10};
    homes[4] = {-5, 10};
    homes[5] = {5, 10};
    int plot = 6;
    for (double y : {-20.0, 20.0})
    {
        for (double x : {-18.0, -12.0, -6.0, 6.0, 12.0, 18.0})
        {
            homes[plot++] = {x, y};
        }
    }
    for (double x : {-20.0, 20.0})
    {
        for (double y : {-14.0, -8.0, -3.0, 3.0, 9.0, 15.0})
        {
            homes[plot++] = {x, y};
        }
    }
    const Color roofs[] = {{0.30f, 0.36f, 0.45f}, {0.47f, 0.30f, 0.24f}, {0.35f, 0.42f, 0.28f}};
    std::array<HouseActor*, LevelOne::ResidentsPerTown> residences{};
    for (int house = 0; house < LevelOne::ResidentsPerTown; ++house)
    {
        if (house == 4 || house == 5)
        {
            continue; // The count and Edwin live in the keep, not separate town houses.
        }
        residences[house] = &m_Scene.Spawn<HouseActor>(
            m_CityRoot, *this, cx + homes[house].x, cy + homes[house].y, roofs[house % 3]);
    }
    for (int resident = 0; resident < 6; ++resident)
    {
        auto& npc = m_Scene.Spawn<NPCActor>(m_CityRoot,
                                            *this,
                                            cx + positions[resident].x,
                                            cy + positions[resident].y,
                                            Color{0.35f, 0.42f, 0.57f},
                                            names[resident],
                                            lines[resident],
                                            resident < 4 ? resident % 3 : -1);
        if (resident >= 4)
        {
            npc.AssignCastleResidence(castle, resident);
        }
        else
        {
            npc.AssignResidence(*residences[resident], "valtern", resident + 1);
        }
    }
    const wchar_t* residents[] = {L"알도 / 석공",
                                  L"브린 / 방어구 장인",
                                  L"셀린 / 재봉사",
                                  L"데릭 / 경비병",
                                  L"에바 / 약제사",
                                  L"페른 / 조경사",
                                  L"길 / 가죽 장인",
                                  L"헬렌 / 빵집 주인",
                                  L"이리스 / 도서관 사서",
                                  L"요한 / 종지기",
                                  L"키라 / 상단원",
                                  L"라스 / 목공",
                                  L"메이 / 도예가",
                                  L"니콜 / 직조공",
                                  L"오웬 / 문서 배달부",
                                  L"페트라 / 광부",
                                  L"퀸 / 보석상",
                                  L"로사 / 식료품상",
                                  L"실라 / 양봉가",
                                  L"토린 / 제분사",
                                  L"우나 / 치유사",
                                  L"베른 / 마구장이",
                                  L"윌 / 수레 장인",
                                  L"제나 / 식당 주인"};
    static_assert(sizeof(residents) / sizeof(residents[0]) == LevelOne::ResidentsPerTown - 6);
    for (int resident = 6; resident < LevelOne::ResidentsPerTown; ++resident)
    {
        auto& npc = m_Scene.Spawn<NPCActor>(
            m_CityRoot,
            *this,
            cx + homes[resident].x,
            cy + homes[resident].y + 2.5,
            roofs[resident % 3],
            residents[resident - 6],
            L"성벽 안의 이 집이 제 보금자리예요. 시장과 광장을 오가며 하루를 보내고 있습니다.",
            resident % 3);
        npc.AssignResidence(*residences[resident], "valtern", resident + 1);
    }
}
