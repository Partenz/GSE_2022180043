#include "stdafx.h"
#include "World.h"
#include "RenderProfiler.h"
#include <cmath>

void World::InitializeScene()
{
    m_TerrainRoot = m_Scene.Spawn<Actor>(m_Scene.Root()).Id();
    m_VillageRoot = m_Scene.Spawn<Actor>(m_Scene.Root()).Id();
    m_EnemyRoot = m_Scene.Spawn<Actor>(m_Scene.Root()).Id();
    m_ProjectileRoot = m_Scene.Spawn<Actor>(m_Scene.Root()).Id();
    m_LootRoot = m_Scene.Spawn<Actor>(m_Scene.Root()).Id();
    m_LegacyRoot = m_Scene.Spawn<Actor>(m_Scene.Root()).Id();
    m_Player = &m_Scene.Spawn<PlayerActor>(m_Scene.Root(), *this);
    m_Scene.Spawn<NPCActor>(m_VillageRoot,
                            *this,
                            -1.2,
                            0.0,
                            Color{0.67f, 0.40f, 0.23f},
                            L"마라 / 불꽃지기",
                            L"돌아오는 이들을 위해, 이 불은 꺼뜨리지 않아요.",
                            0);
    m_Scene.Spawn<NPCActor>(m_VillageRoot,
                            *this,
                            2.0,
                            0.0,
                            Color{0.40f, 0.51f, 0.59f},
                            L"엘리안 / 여행자",
                            L"저 오래된 돌 너머에는 아직 아무도 모르는 길이 있어요.",
                            1);
    m_Scene.Spawn<NPCActor>(m_VillageRoot,
                            *this,
                            0.0,
                            -2.5,
                            Color{0.54f, 0.44f, 0.63f},
                            L"이보 / 정원사",
                            L"오늘 조금만 돌봐 주면, 내일은 새싹이 돋아날 거예요.",
                            2);
    m_Scene.Spawn<HouseActor>(m_VillageRoot, *this, -4.0, -3.0, Color{0.46f, 0.24f, 0.19f});
    m_Scene.Spawn<HouseActor>(m_VillageRoot, *this, 3.0, -4.0, Color{0.29f, 0.36f, 0.38f});
    m_Scene.Spawn<HouseActor>(m_VillageRoot, *this, -5.0, 2.0, Color{0.48f, 0.34f, 0.22f});
    m_Scene.Spawn<HearthActor>(m_VillageRoot, *this);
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
        m_ProfilingSceneLogged = true;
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
            return point.x >= -220 * m_Zoom && point.x <= m_Width + 220 * m_Zoom &&
                   point.y >= -150 * m_Zoom && point.y <= m_Height + 200 * m_Zoom;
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
