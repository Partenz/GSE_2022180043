#include "stdafx.h"
#include "World.h"
#include "RenderProfiler.h"
#include <cmath>

void World::InitializeScene()
{
    m_StorySyncedQuest = -1;
    m_StorySyncedMask = -1;
    m_StoryRetryAfter = {};
    m_TerrainRoot = m_Scene.Spawn<Actor>(m_Scene.Root()).Id();
    m_VillageRoot = m_Scene.Spawn<Actor>(m_Scene.Root()).Id();
    m_EnemyRoot = m_Scene.Spawn<Actor>(m_Scene.Root()).Id();
    m_ProjectileRoot = m_Scene.Spawn<Actor>(m_Scene.Root()).Id();
    m_LootRoot = m_Scene.Spawn<Actor>(m_Scene.Root()).Id();
    m_LegacyRoot = m_Scene.Spawn<Actor>(m_Scene.Root()).Id();
    m_Player = &m_Scene.Spawn<PlayerActor>(m_Scene.Root(), *this);
    for (int marker = 0; marker < 8; ++marker)
    {
        m_Scene.Spawn<StoryActor>(m_VillageRoot, *this, marker);
    }
    for (int slot = 0; slot < 5; ++slot)
    {
        m_Scene.Spawn<CitizenActor>(m_VillageRoot, *this, slot);
    }
    for (int site = 0; site < 5; ++site)
    {
        m_Scene.Spawn<VillageSiteActor>(m_VillageRoot, *this, site);
    }
    m_Scene.Spawn<VillageFacilityActor>(
        m_VillageRoot, *this, VillageFacilityKind::Garden, LevelOne::GardenX, LevelOne::GardenY);
    m_Scene.Spawn<VillageFacilityActor>(
        m_VillageRoot, *this, VillageFacilityKind::MarketSquare, 8, 2);
    m_Scene.Spawn<VillageFacilityActor>(
        m_VillageRoot, *this, VillageFacilityKind::TowerSquare, -8, 2);
    m_Scene.Spawn<VillageFacilityActor>(
        m_VillageRoot, *this, VillageFacilityKind::BellTower, -8, 2);
    for (int stall = 0; stall < 4; ++stall)
    {
        m_Scene.Spawn<VillageFacilityActor>(m_VillageRoot,
                                            *this,
                                            VillageFacilityKind::MarketStall,
                                            stall % 2 == 0 ? 6.0 : 10.0,
                                            stall < 2 ? 0.5 : 4.5,
                                            stall);
    }
    m_Scene.Spawn<HouseActor>(m_VillageRoot, *this, -4.0, -3.0, Color{0.46f, 0.24f, 0.19f});
    m_Scene.Spawn<HouseActor>(m_VillageRoot, *this, 3.0, -4.0, Color{0.29f, 0.36f, 0.38f});
    m_Scene.Spawn<HouseActor>(m_VillageRoot, *this, -5.0, 2.0, Color{0.48f, 0.34f, 0.22f});
    // Keep the original center intact; new homes have setbacks from the streets.
    const Position2D homes[] = {{-8, -3},
                                {-11, -3},
                                {7, -3},
                                {11, -3},
                                {-4, -9},
                                {4, -9},
                                {-7, -9},
                                {7, -9},
                                {-4, 9},
                                {4, 9},
                                {-7, 9},
                                {7, 9}};
    const Color roofs[] = {
        {0.46f, 0.24f, 0.19f}, {0.29f, 0.36f, 0.38f}, {0.48f, 0.34f, 0.22f}, {0.35f, 0.42f, 0.28f}};
    for (int house = 0; house < 12; ++house)
    {
        m_Scene.Spawn<HouseActor>(
            m_VillageRoot, *this, homes[house].x, homes[house].y, roofs[house % 4]);
    }

    struct Neighbor
    {
        double x;
        double y;
        const wchar_t* name;
        const wchar_t* line;
    };

    const Neighbor neighbors[] = {
        {-8,
         -5,
         L"도란 / 대장장이",
         L"사냥꾼의 날붙이를 손보고 있습니다. 부러진 쇠도 다시 벼리면 쓸모가 있지요."},
        {-11,
         -5,
         L"세라 / 목수",
         L"집과 길이 늘어나니 손이 모자라네요. 사람들이 돌아와 살 자리를 만들고 있어요."},
        {7,
         -5,
         L"루카 / 제빵사",
         L"내일 먹을 빵을 굽고 있어요. 따뜻한 냄새가 나면 잠시 쉬어 가세요."},
        {11,
         -5,
         L"미렌 / 여관지기",
         L"동쪽 주거지는 여행자들이 머무는 곳이에요. 광장 모닥불까지 길이 이어져 있어요."},
        {-4,
         7,
         L"하린 / 약초상",
         L"북쪽 텃밭의 약초를 말리고 있어요. 회복 약초는 중앙 시장에서 거래할 수 있어요."},
        {4,
         7,
         L"벤 / 마구장이",
         L"사냥터로 떠나기 전에 장비를 확인하세요. 동쪽 길을 따라가면 사냥꾼들을 만날 수 있어요."},
        {-4,
         -7,
         L"오린 / 직조공",
         L"겨울을 견딜 옷을 짜고 있어요. 돌아올 사람의 몫도 남겨 둡니다."},
        {4,
         -7,
         L"레아 / 기록 수습생",
         L"마을의 이야기를 모으고 있어요. 누군가의 하루가 잊히지 않았으면 좋겠어요."}};
    for (int resident = 0; resident < 8; ++resident)
    {
        const auto& neighbor = neighbors[resident];
        m_Scene.Spawn<NPCActor>(m_VillageRoot,
                                *this,
                                neighbor.x,
                                neighbor.y,
                                roofs[resident % 4],
                                neighbor.name,
                                neighbor.line,
                                resident % 3);
    }
    m_Scene.Spawn<HearthActor>(m_VillageRoot, *this);
    InitializeCapital();
    m_Scene.Spawn<WorldEffectsActor>(m_Scene.Root(), *this);
    m_Scene.Spawn<HUDActor>(m_Scene.Root(), *this);
}

void World::SpawnLoot(double x, double y, DropKind kind, int amount)
{
    auto& loot = m_Scene.Spawn<Loot>(m_LootRoot, *this, 0.0, 0.0, kind, amount);
    loot.SetWorldPosition(x, y);
}

void World::SpawnStarterLoot()
{
    SpawnLoot(0, 6, DropKind::Soul, 6);
    SpawnLoot(-1, 6, DropKind::Soul, 6);
    SpawnLoot(1, 6, DropKind::Soul, 6);
    SpawnLoot(0, 7, DropKind::Upgrade, 1);
}

bool World::HasNavigationPath(double x, double y) const
{
    return m_Navigation.costs.find({static_cast<Coord>(std::floor(x + 0.5)),
                                    static_cast<Coord>(std::floor(y + 0.5))}) !=
           m_Navigation.costs.end();
}

void World::Draw(Renderer& r)
{
    if (!m_ProfilingSceneLogged)
    {
        RenderProfiler::Event("world_seed=" + std::to_string(m_Session.seed));
        RenderProfiler::Event(
            "village layout=expanded_v1 radius=14.5 area_ratio=4.976 houses=15 "
            "citizens=5 ambient_residents=8 streets=cross_ring facilities=detailed_v2");
        RenderProfiler::Event(
            "village facilities_parts=" + std::to_string(m_Scene.Count<VillageFacilityActor>()) +
            " garden_beds=10 crops=60 market_stalls=4 tower_height_px=291 tower_ruined=" +
            std::to_string(m_Story.quest >= 3));
        m_ProfilingSceneLogged = true;
        RenderProfiler::Event(
            "capital center_x=" + std::to_string(LevelOne::CapitalX) +
            " center_y=" + std::to_string(LevelOne::CapitalY) +
            " structures=" + std::to_string(m_Scene.Count<CityStructureActor>()) +
            " wall_layout=grounded_spans_v2 occlusion=ground_footprint_dependencies" +
            " invitation_waypoint_x=" + std::to_string(LevelOne::InvitationWaypointX));
    }
    m_Width = static_cast<float>(r.Width());
    m_Height = static_cast<float>(r.Height());
    Stream();
    RenderProfiler::RecordWorld(m_CameraX, m_CameraY, m_Zoom, m_Chunks.size());
    r.Begin({0.12f, 0.20f, 0.19f});
    m_Scene.Draw(r, RenderLayer::Terrain);
    m_Scene.Draw(r, RenderLayer::GroundEffects);
    const Point feet = Project(m_Player->X(), m_Player->Y());
    const Point topLeft = {feet.x - 12 * m_Zoom, feet.y - 43 * m_Zoom};
    const Point bottomRight = {feet.x + 15 * m_Zoom, feet.y + 3 * m_Zoom};
    bool playerDrawn = false;
    m_Scene.Draw(
        r,
        RenderLayer::World,
        [&](const Actor& actor)
        {
            const Point point = Project(actor.X(), actor.Y());
            return point.x >= -450 * m_Zoom && point.x <= m_Width + 450 * m_Zoom &&
                   point.y >= -150 * m_Zoom && point.y <= m_Height + 520 * m_Zoom;
        },
        [&](const Actor& actor, size_t mark)
        {
            if (playerDrawn && actor.occludesPlayer)
            {
                r.FadeOccluder(mark, topLeft, bottomRight, 0.20f);
            }
            if (&actor == m_Player)
            {
                playerDrawn = true;
            }
        });
    r.FinishWorld();
    DrawQuestDirection(r);
    m_Scene.Draw(r, RenderLayer::UI);
    r.Flush();
}

void World::DrawWorldEffects(Renderer& r)
{
    if (m_ShowChunks)
    {
        for (const auto& entry : m_Chunks)
        {
            const double x = static_cast<double>(entry.first.first * ChunkSize) - 0.5;
            const double y = static_cast<double>(entry.first.second * ChunkSize) - 0.5;
            r.Line(Project(x, y), Project(x + ChunkSize, y), 1, {0.83f, 0.87f, 0.58f, 0.6f});
            r.Line(Project(x, y), Project(x, y + ChunkSize), 1, {0.83f, 0.87f, 0.58f, 0.6f});
        }
    }
    DrawCombatGround(r);
}
