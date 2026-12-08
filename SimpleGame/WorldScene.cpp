#include "stdafx.h"
#include "World.h"
#include "RenderProfiler.h"
#include <cmath>

void World::InitializeScene()
{
    m_CapitalTreasury = 120;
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
    for (int marker = 0; marker < StoryActor::FirstExpeditionMember + StoryActor::ExpeditionSize;
         ++marker)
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
    m_Scene.Spawn<VillageFacilityActor>(m_VillageRoot,
                                        *this,
                                        VillageFacilityKind::MarketSquare,
                                        LevelOne::MarketX,
                                        LevelOne::MarketY);
    m_Scene.Spawn<VillageFacilityActor>(
        m_VillageRoot, *this, VillageFacilityKind::TowerSquare, -8, 2);
    m_Scene.Spawn<VillageFacilityActor>(
        m_VillageRoot, *this, VillageFacilityKind::BellTower, -8, 2);
    m_Scene.Spawn<VillageFacilityActor>(m_Scene.Root(),
                                        *this,
                                        VillageFacilityKind::PrimalAltar,
                                        LevelOne::PrimalAltarX,
                                        LevelOne::PrimalAltarY);
    m_Scene.Spawn<VillageFacilityActor>(m_Scene.Root(),
                                        *this,
                                        VillageFacilityKind::PrimalAltarCourt,
                                        LevelOne::PrimalAltarX,
                                        LevelOne::PrimalAltarCourtY);
    for (const auto record : LevelOne::PrimalAltarRecords)
    {
        m_Scene.Spawn<VillageFacilityActor>(m_Scene.Root(),
                                            *this,
                                            VillageFacilityKind::PrimalAltarRecord,
                                            LevelOne::PrimalAltarX + record.x,
                                            LevelOne::PrimalAltarCourtY + record.y,
                                            0,
                                            record.x < 0 ? 3 : 1);
    }
    for (double side : {-1.0, 1.0})
    {
        m_Scene.Spawn<VillageFacilityActor>(m_Scene.Root(),
                                            *this,
                                            VillageFacilityKind::PrimalAltarGatePillar,
                                            LevelOne::PrimalAltarX + side * 2.35,
                                            LevelOne::PrimalAltarEntranceY - 1.25);
    }
    // Face each stall into the square; opposing sides use opposite rotations.
    for (int side : {-1, 1})
    {
        for (int row = 0; row < LevelOne::MarketSideStallRows; ++row)
        {
            m_Scene.Spawn<VillageFacilityActor>(
                m_VillageRoot,
                *this,
                VillageFacilityKind::MarketStall,
                LevelOne::MarketX + side * LevelOne::MarketStallOffsetX,
                LevelOne::MarketY +
                    (row - (LevelOne::MarketSideStallRows - 1) / 2.0) * LevelOne::MarketStallPitch,
                row + (side > 0 ? 3 : 0),
                side < 0 ? 3 : 1);
        }
        for (int end = 0; end < 2; ++end)
        {
            m_Scene.Spawn<VillageFacilityActor>(
                m_VillageRoot,
                *this,
                VillageFacilityKind::MarketStall,
                LevelOne::MarketX + (end == 0 ? -1 : 1) * LevelOne::MarketEndOffsetX,
                LevelOne::MarketY + side * LevelOne::MarketEndOffsetY,
                6 + end + (side > 0 ? 2 : 0),
                side < 0 ? 0 : 2);
        }
    }
    // Keep the address order stable: saved resident schedules are keyed by address.
    const Position2D homes[] = {
        {-5, -3.5}, {16.5, -3.7}, {-4.5, 8.7}, {-10, -4}, {-5.5, -11.5},
        {-15.5, -3.4}, {-20.6, -3.8}, {21.6, -3.6}, {16.5, -11.4},
        {4.5, 10.4}, {9.4, 10}, {-11, -12.1}, {5.1, -11.8},
        {-16.6, -11.4}, {-21.5, -12.5}, {-17.2, -20.4}, {-11.3, -21.5},
        {-5.6, -21.9}, {5.4, -21.5}, {11.3, -21}, {17.3, -20.4},
        {-9.7, 9.8}, {-14.6, 8.2}, {-19.5, 8.4}, {-24.6, 7.5},
        {-25.4, -3.3}, {14.5, 10.8}, {19.8, 9.7}, {10.7, -12.3}, {21.5, -12.2}};
    static_assert(sizeof(homes) / sizeof(homes[0]) == LevelOne::ResidentsPerTown);
    const Color roofs[] = {
        {0.46f, 0.24f, 0.19f}, {0.29f, 0.36f, 0.38f}, {0.48f, 0.34f, 0.22f}, {0.35f, 0.42f, 0.28f}};
    std::array<HouseActor*, LevelOne::ResidentsPerTown> residences{};
    for (int house = 0; house < LevelOne::ResidentsPerTown; ++house)
    {
        residences[house] = &m_Scene.Spawn<HouseActor>(
            m_VillageRoot, *this, homes[house].x, homes[house].y, roofs[house % 4]);
    }
    for (auto* citizen : m_Scene.FindAll<CitizenActor>())
    {
        citizen->AssignResidence(
            *residences[citizen->state.slot], "erdin", citizen->state.slot + 1);
    }

    struct Neighbor
    {
        const wchar_t* name;
        const wchar_t* line;
    };

    const Neighbor neighbors[] = {
        {L"도란 / 대장장이",
         L"사냥꾼의 날붙이를 손보고 있습니다. 부러진 쇠도 다시 벼리면 쓸모가 있지요."},
        {L"세라 / 목수",
         L"집과 길이 늘어나니 손이 모자라네요. 사람들이 돌아와 살 자리를 만들고 있어요."},
        {L"루카 / 제빵사",
         L"내일 먹을 빵을 굽고 있어요. 따뜻한 냄새가 나면 잠시 쉬어 가세요."},
        {L"미렌 / 여관지기",
         L"동쪽 주거지는 여행자들이 머무는 곳이에요. 광장 모닥불까지 길이 이어져 있어요."},
        {L"하린 / 약초상",
         L"북쪽 텃밭의 약초를 말리고 있어요. 회복 약초는 중앙 시장에서 거래할 수 있어요."},
        {L"벤 / 마구장이",
         L"사냥터로 떠나기 전에 장비를 확인하세요. 동쪽 길을 따라가면 사냥꾼들을 만날 수 있어요."},
        {L"오린 / 직조공",
         L"겨울을 견딜 옷을 짜고 있어요. 돌아올 사람의 몫도 남겨 둡니다."},
        {L"레아 / 기록 수습생",
         L"마을의 이야기를 모으고 있어요. 누군가의 하루가 잊히지 않았으면 좋겠어요."}};
    for (int resident = 0; resident < 8; ++resident)
    {
        const auto& neighbor = neighbors[resident];
        auto& npc = m_Scene.Spawn<NPCActor>(m_VillageRoot,
                                            *this,
                                            homes[5 + resident].x,
                                            homes[5 + resident].y + 2.5,
                                            roofs[resident % 4],
                                            neighbor.name,
                                            neighbor.line,
                                            resident % 3);
        npc.AssignResidence(*residences[5 + resident], "erdin", 6 + resident);
    }
    const wchar_t* additionalNames[] = {L"다온 / 도공",
                                        L"에린 / 양봉가",
                                        L"노아 / 재단사",
                                        L"유나 / 제분사",
                                        L"테오 / 석공",
                                        L"로안 / 나무꾼",
                                        L"리아 / 양치기",
                                        L"핀 / 순찰대원",
                                        L"아린 / 양조사",
                                        L"이안 / 필경사",
                                        L"소라 / 염색공",
                                        L"휴고 / 수레 제작자",
                                        L"엘라 / 치유사",
                                        L"레온 / 사냥꾼",
                                        L"마일로 / 농부",
                                        L"니나 / 바구니 장인",
                                        L"카일 / 잡화상"};
    static_assert(sizeof(additionalNames) / sizeof(additionalNames[0]) ==
                  LevelOne::ResidentsPerTown - 13);
    for (int resident = 13; resident < LevelOne::ResidentsPerTown; ++resident)
    {
        auto& npc = m_Scene.Spawn<NPCActor>(
            m_VillageRoot,
            *this,
            homes[resident].x,
            homes[resident].y + 2.5,
            roofs[resident % 4],
            additionalNames[resident - 13],
            L"이곳에 제 집이 있어요. 일을 마치면 돌아와 이웃들과 하루를 나눕니다.",
            resident % 3);
        npc.AssignResidence(*residences[resident], "erdin", resident + 1);
    }
    m_Scene.Spawn<HearthActor>(m_VillageRoot, *this);
    InitializeCapital();
    RenderProfiler::Event(
        "settlements layout=branched_streets residents_per_town=" +
        std::to_string(LevelOne::ResidentsPerTown) +
        " edge_to_gate_tiles=" + std::to_string(LevelOne::WalkSpeed * LevelOne::TownTravelSeconds) +
        " walking_seconds=" + std::to_string(LevelOne::TownTravelSeconds) + " running_seconds=" +
        std::to_string(LevelOne::WalkSpeed * LevelOne::TownTravelSeconds / LevelOne::RunSpeed));
    for (const auto* resident : m_Scene.FindAll<NPCActor>())
    {
        RenderProfiler::Event("housing village=" + resident->villageId +
                              " resident_id=" + std::to_string(resident->Id()) +
                              " house_id=" + std::to_string(resident->residenceId) +
                              " address=" + std::to_string(resident->homeNumber) +
                              " x=" + std::to_string(resident->residence.x) +
                              " y=" + std::to_string(resident->residence.y));
    }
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
    const bool firstFrame = !m_ProfilingSceneLogged;
    auto traceStage = [&](const char* stage)
    {
        if (firstFrame)
        {
            RenderProfiler::Event(std::string("render first_frame stage=") + stage);
        }
    };
    if (!m_ProfilingSceneLogged)
    {
        RenderProfiler::Event("world_seed=" + std::to_string(m_Session.seed));
        RenderProfiler::Event(
            "village layout=branched_streets houses=30 "
            "citizens=5 ambient_residents=25 facilities=detailed_v2");
        RenderProfiler::Event(
            "village facilities_parts=" + std::to_string(m_Scene.Count<VillageFacilityActor>()) +
            " garden_beds=" + std::to_string(LevelOne::GardenRows * 2) +
            " crops=" + std::to_string(LevelOne::GardenRows * 2 * LevelOne::GardenPlantsPerBed) +
            " market_stalls=" + std::to_string(LevelOne::MarketStallCount) +
            " facility_area_scale=" +
            std::to_string(LevelOne::FacilityScale * LevelOne::FacilityScale) +
            " tower_height_px=291 tower_ruined=" + std::to_string(m_Story.quest >= 3));
        m_ProfilingSceneLogged = true;
        RenderProfiler::Event(
            "capital center_x=" + std::to_string(LevelOne::CapitalX) +
            " center_y=" + std::to_string(LevelOne::CapitalY) +
            " structures=" + std::to_string(m_Scene.Count<CityStructureActor>()) +
            " houses=28 castle_residents=2 residents=30 wall_layout=grounded_spans_v2 "
            "occlusion=ground_footprint_dependencies" +
            " invitation_waypoint_x=" + std::to_string(LevelOne::InvitationWaypointX));
    }
    m_Width = static_cast<float>(r.Width());
    m_Height = static_cast<float>(r.Height());
    traceStage("stream");
    Stream();
    RenderProfiler::RecordWorld(m_CameraX, m_CameraY, m_Zoom, m_Chunks.size());
    traceStage("begin_world");
    r.Begin({0.12f, 0.20f, 0.19f});
    r.SetArtOcclusion(false);
    traceStage("terrain");
    m_Scene.Draw(r, RenderLayer::Terrain);
    traceStage("ground_effects");
    m_Scene.Draw(r, RenderLayer::GroundEffects);
    const Point feet = Project(m_Player->X(), m_Player->Y());
    const Point topLeft = {feet.x - 12 * m_Zoom, feet.y - 43 * m_Zoom};
    const Point bottomRight = {feet.x + 15 * m_Zoom, feet.y + 3 * m_Zoom};
    bool playerDrawn = false;
    traceStage("world_actors");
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
                r.SetArtOcclusion(true, topLeft, bottomRight);
            }
        });
    r.SetArtOcclusion(false);
    traceStage("post_processing");
    r.FinishWorld();
    DrawQuestDirection(r);
    // The minimap traverses the same graph. Run it between complete traversals,
    // never from HUDActor::Draw while the UI traversal scope is still active.
    if (const float miniMapSize = MiniMapSize(); miniMapSize > 0)
    {
        traceStage("minimap");
        DrawMiniMap(r, miniMapSize);
    }
    traceStage("ui");
    m_Scene.Draw(r, RenderLayer::UI);
    r.Flush();
    traceStage("complete");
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
