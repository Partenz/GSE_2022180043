#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iterator>
#include <sstream>
#include <vector>

namespace
{
    Color Shade(Color c, float multiplier)
    {
        return {c.r * multiplier, c.g * multiplier, c.b * multiplier, c.a, c.emission};
    }

    Color Glow(Color color, float intensity)
    {
        color.emission = intensity;
        return color;
    }

    Point Offset(Point p, float x, float y)
    {
        return {p.x + x, p.y + y};
    }

    double Blend(double a, double b, double t)
    {
        return a + (b - a) * t;
    }
} // namespace

std::uint64_t World::Hash(Coord x, Coord y) const
{
    // Unsigned overflow is deliberate; deterministic for positive and negative cells.
    std::uint64_t h = static_cast<std::uint64_t>(x) * 0x9E3779B185EBCA87ULL;
    h ^= static_cast<std::uint64_t>(y) * 0xC2B2AE3D27D4EB4FULL;
    h ^= m_Session.seed;
    h ^= h >> 30;
    h *= 0xBF58476D1CE4E5B9ULL;
    h ^= h >> 27;
    h *= 0x94D049BB133111EBULL;
    return h ^ (h >> 31);
}

double World::Noise(double x, double y) const
{
    const Coord ix = static_cast<Coord>(std::floor(x));
    const Coord iy = static_cast<Coord>(std::floor(y));
    double u = x - ix;
    double v = y - iy;
    u = u * u * (3.0 - 2.0 * u);
    v = v * v * (3.0 - 2.0 * v);
    auto value = [this](Coord a, Coord b)
    {
        return (Hash(a, b) & 65535) / 65535.0;
    };
    return Blend(Blend(value(ix, iy), value(ix + 1, iy), u),
                 Blend(value(ix, iy + 1), value(ix + 1, iy + 1), u),
                 v);
}

World::Coord World::ChunkAt(double position)
{
    return static_cast<Coord>(std::floor(position / ChunkSize));
}

double World::RoadDistance(double x, double y) const
{
    // Continuous trails use world coordinates, never chunk edges. Both families
    // cross each other, connecting the village to the expanding road network.
    constexpr double spacing = 64.0;
    const double row = std::floor(y / spacing + 0.5);
    const double column = std::floor(x / spacing + 0.5);
    double bend = std::clamp((std::hypot(x, y) - 24.0) / 27.0, 0.0, 1.0);
    bend = bend * bend * (3.0 - 2.0 * bend);

    const double horizontal =
        row * spacing + (Noise(x * 0.025 + 71.3, row * 13.7 - 19.2) - 0.5) * 18.0 * bend;
    const double vertical =
        column * spacing + (Noise(column * 17.9 + 31.6, y * 0.025 - 47.8) - 0.5) * 18.0 * bend;

    double distance = (std::min)(std::abs(y - horizontal), std::abs(x - vertical));
    if (x >= 0 && x <= LevelOne::CapitalX + LevelOne::CapitalExtent)
    {
        distance = (std::min)(distance, std::abs(y - LevelOne::CapitalY));
    }
    if (LevelOne::InCapital(x, y, 1.5))
    {
        const double localX = x - LevelOne::CapitalX;
        const double localY = y - LevelOne::CapitalY;
        distance = (std::min)(distance, std::abs(localX));
        distance = (std::min)(distance, std::abs(std::abs(localX) - 8.0));
        distance = (std::min)(distance, std::abs(std::abs(localY) - 6.0));
        distance = (std::min)(distance, std::abs(std::abs(localX) - 16.0));
        distance = (std::min)(distance, std::abs(localY + 18.0));
        distance = (std::min)(distance, std::abs(localY - 22.0));
    }
    if (x >= -30 && x <= 26 && y >= -20 && y <= 17)
    {
        using Point = LevelOne::MapPoint;
        struct Lane
        {
            Point start;
            Point end;
        };
        // Lanes branch from the forest road and the garden road into residential plots.
        static constexpr Lane lanes[] = {
            {{-23, -8.4}, {-13, -8.1}}, {{-13, -8.1}, {0, -7.2}},
            {{0, -7.2}, {12, -8.1}}, {{12, -8.1}, {22.5, -7.5}},
            {{-18, -16.3}, {-10, -17.7}}, {{-10, -17.7}, {0, -18}},
            {{0, -18}, {12, -16.7}}, {{12, -16.7}, {18.5, -16.4}},
            {{-25.5, 11.2}, {-15, 12.1}}, {{-15, 12.1}, {-9, 14}},
            {{-9, 14}, {0, 12.8}}, {{0, 12.8}, {8, 13.8}},
            {{8, 13.8}, {15, 15}}, {{15, 15}, {20.5, 13.3}}};
        double distanceSquared = distance * distance;
        for (const auto& lane : lanes)
        {
            distanceSquared = (std::min)(
                distanceSquared, LevelOne::SegmentDistanceSquared(x, y, lane.start, lane.end));
        }
        distance = std::sqrt(distanceSquared);
    }
    if (y >= LevelOne::ForestSanctuaryY && y <= LevelOne::GardenY + 4)
    {
        distance = (std::min)(distance, std::abs(x - LevelOne::ForestBoundaryX));
    }
    if (x >= LevelOne::ForestBoundaryX && x <= LevelOne::PrimalAltarX)
    {
        distance = (std::min)(distance, std::abs(y - LevelOne::PrimalAltarEntranceY));
    }
    if (x >= LevelOne::PrimalAltarX - 3 && x <= LevelOne::FirstfireCraterX + 3 &&
        y >= LevelOne::FirstfireCraterY - 3 && y <= LevelOne::PrimalAltarEntranceY + 3)
    {
        const auto& trail = LevelOne::ArcadionTrail;
        double nearestSquared = distance * distance;
        for (size_t segment = 1; segment < std::size(trail); ++segment)
        {
            nearestSquared = (std::min)(
                nearestSquared,
                LevelOne::SegmentDistanceSquared(x, y, trail[segment - 1], trail[segment]));
        }
        distance = std::sqrt(nearestSquared);
    }
    return distance;
}

Tile World::GenerateTerrain(Coord x, Coord y) const
{
    const auto hash = Hash(x, y);
    const double distance = std::hypot(static_cast<double>(x), static_cast<double>(y));
    const double roadDistance = RoadDistance(static_cast<double>(x), static_cast<double>(y));
    const double roadWidth = 1.55 + Noise(x * 0.045 + 12.7, y * 0.045 - 9.1) * 0.35;
    Tile tile = {
        Ground::Grass, Prop::None, static_cast<float>(0.93 + Noise(x * 0.055, y * 0.055) * 0.12)};
    if (LevelOne::InFirstfireCrater(x, y))
    {
        const double dx = x - LevelOne::FirstfireCraterX;
        const double dy = y - LevelOne::FirstfireCraterY;
        const double radius = std::hypot(dx, dy);
        const double contour = radius + (Noise(x * 0.09 + 17, y * 0.09 - 42) - 0.5) * 2.8;
        if (roadDistance < roadWidth && radius > LevelOne::ArcadionBattleRadius)
        {
            tile.ground = Ground::VolcanicTrail;
        }
        else if (contour >= 16.0 && contour < 21.5)
        {
            tile.ground = Ground::VolcanicRim;
            // Stagger the largest outcrops around the rim and leave the approach open.
            if (roadDistance > 3.1 && radius > LevelOne::ArcadionBattleRadius + 2.0)
            {
                if (x % 3 == 0 && (y - x / 3) % 3 == 0)
                {
                    tile.prop = Prop::VolcanicRidge;
                }
                else if (hash % 17 == 0)
                {
                    tile.prop = Prop::VolcanicRock;
                }
            }
        }
        else
        {
            const double strata = Noise(x * 0.14 + 37, y * 0.14 + 11);
            tile.ground =
                radius < 5.0 || strata < 0.49 ? Ground::VolcanicAsh : Ground::VolcanicBasalt;
            if (radius > 21.0 && roadDistance > 2.8 && hash % 6 == 0)
            {
                tile.prop = hash % 5 == 0 ? Prop::VolcanicRock : Prop::CharredTree;
            }
        }
        return tile;
    }
    const bool arena =
        std::hypot(static_cast<double>(x) - LevelOne::BossX, static_cast<double>(y)) < 6.0;
    const bool workplace =
        std::hypot(static_cast<double>(x) - LevelOne::HuntingX, static_cast<double>(y)) < 3.0 ||
        std::hypot(static_cast<double>(x) - LevelOne::ForestBoundaryX,
                   static_cast<double>(y) - LevelOne::ForestBoundaryY) < 4.0 ||
        std::hypot(static_cast<double>(x) - LevelOne::GardenX,
                   static_cast<double>(y) - LevelOne::GardenY) < LevelOne::GardenClearRadius;
    const bool forestClearing = LevelOne::InForestQuestClearing(x, y);
    if (roadDistance < roadWidth || distance < 2.8)
    {
        tile.ground = Ground::Path;
    }
    else if (arena || workplace || forestClearing || LevelOne::InCapital(x, y, 2.0))
    {
        // Keep an open arena connected to the main road, independent of the seed.
        return tile;
    }
    else if (!LevelOne::InErdin(x, y, 2.0) && roadDistance > 2.8 &&
             Noise(x * 0.045, y * 0.045) < 0.28)
    {
        tile.ground = Ground::Water;
    }
    else if (Noise(x * 0.12 + 23.0, y * 0.12 - 7.0) > 0.68)
    {
        tile.ground = Ground::Flowers;
    }

    if (tile.ground != Ground::Water && tile.ground != Ground::Path &&
        !LevelOne::InErdin(x, y, 1.0) && roadDistance > 2.8 && !arena && !workplace &&
        !LevelOne::InCapital(x, y, 2.0))
    {
        const double forest = Noise(x * 0.09 + 43.0, y * 0.09 - 17.0);
        if (hash % 100 < (forest > 0.47 ? 28 : 6))
        {
            tile.prop = Prop::Tree;
        }
        else if (hash % 83 == 0)
        {
            tile.prop = Prop::Rock;
        }
        else if (hash % 347 == 0)
        {
            tile.prop = Prop::Pillar;
        }
    }
    return tile;
}

bool World::IsInteractable(Prop prop)
{
    return prop == Prop::Chest || prop == Prop::Herb || prop == Prop::Lore || prop == Prop::Shrine;
}

bool World::IsSolid(Prop prop)
{
    return prop != Prop::None && prop != Prop::Herb;
}

const wchar_t* World::ObjectName(Prop prop)
{
    switch (prop)
    {
    case Prop::Chest:
        return L"여행자의 보급 상자";
    case Prop::Herb:
        return L"별잎 약초";
    case Prop::Lore:
        return L"오래된 기록석";
    case Prop::Shrine:
        return L"잊힌 성소";
    default:
        return L"";
    }
}

Tile World::Generate(Coord x, Coord y) const
{
    Tile tile = GenerateTerrain(x, y);
    // Accessible examples near home, independent of the procedural seed.
    if (x == 2 && y == 2)
    {
        tile.prop = Prop::Chest;
    }
    else if (x == -2 && y == 3)
    {
        tile.prop = Prop::Herb;
    }
    else if (x == 2 && y == -2)
    {
        tile.prop = Prop::Lore;
    }
    else if (x == -3 && y == -6)
    {
        tile.prop = Prop::Shrine;
    }
    else
    {
        if (LevelOne::InErdin(x, y, 1.0) || LevelOne::InForestQuestClearing(x, y) ||
            LevelOne::InFirstfireCrater(x, y) ||
            std::hypot(static_cast<double>(x) - LevelOne::BossX, static_cast<double>(y)) < 6.0 ||
            std::hypot(static_cast<double>(x) - LevelOne::HuntingX, static_cast<double>(y)) < 3.0 ||
            std::hypot(static_cast<double>(x) - LevelOne::ForestBoundaryX,
                       static_cast<double>(y) - LevelOne::ForestBoundaryY) < 4.0 ||
            std::hypot(static_cast<double>(x) - LevelOne::GardenX,
                       static_cast<double>(y) - LevelOne::GardenY) < LevelOne::GardenClearRadius ||
            LevelOne::InCapital(x, y, 2.0) || tile.ground == Ground::Water ||
            tile.ground == Ground::Path ||
            RoadDistance(static_cast<double>(x), static_cast<double>(y)) < 2.8 ||
            tile.prop != Prop::None)
        {
            return tile;
        }
        // One candidate per 6x6 region. Floor division keeps negative coordinates stable.
        const Coord cellX = static_cast<Coord>(std::floor(static_cast<double>(x) / 6.0));
        const Coord cellY = static_cast<Coord>(std::floor(static_cast<double>(y) / 6.0));
        const auto hash = Hash(cellX, cellY);
        if (x != cellX * 6 + 1 + static_cast<Coord>(hash % 4) ||
            y != cellY * 6 + 1 + static_cast<Coord>((hash >> 8) % 4))
        {
            return tile;
        }
        // At least one unobstructed neighboring tile. Check terrain only to avoid recursion.
        bool accessible = false;
        for (const auto& step : {std::make_pair(-1, 0),
                                 std::make_pair(1, 0),
                                 std::make_pair(0, -1),
                                 std::make_pair(0, 1)})
        {
            const Tile neighbor = GenerateTerrain(x + step.first, y + step.second);
            if (neighbor.ground != Ground::Water && neighbor.prop == Prop::None)
            {
                accessible = true;
            }
        }
        if (!accessible)
        {
            return tile;
        }
        const unsigned kind = static_cast<unsigned>((hash >> 16) % 10);
        tile.prop = kind < 4   ? Prop::Herb
                    : kind < 7 ? Prop::Chest
                    : kind < 9 ? Prop::Lore
                               : Prop::Shrine;
    }
    return tile;
}

bool World::ObjectUsed(Coord x, Coord y) const
{
    return m_UsedObjects.find(std::make_pair(x, y)) != m_UsedObjects.end();
}

const Tile& World::GetTile(Coord x, Coord y)
{
    const Coord cx = ChunkAt(static_cast<double>(x));
    const Coord cy = ChunkAt(static_cast<double>(y));
    const auto key = std::make_pair(cx, cy);
    auto found = m_Chunks.find(key);
    if (found == m_Chunks.end())
    {
        auto& chunk = m_Scene.Spawn<TerrainChunkActor>(m_TerrainRoot, *this, cx, cy);
        for (int row = 0; row < ChunkSize; ++row)
        {
            for (int col = 0; col < ChunkSize; ++col)
            {
                const Coord wx = cx * ChunkSize + col;
                const Coord wy = cy * ChunkSize + row;
                const Tile tile = Generate(wx, wy);
                chunk.tiles[row * ChunkSize + col] = tile;
                if (tile.ground == Ground::Water)
                {
                    auto& water = m_Scene.Spawn<Actor>(chunk.Id());
                    water.SetLocalPosition(static_cast<double>(col), static_cast<double>(row));
                    water.SetCollisionBox(0.5, 0.5);
                }
                if (tile.prop != Prop::None)
                {
                    auto& prop =
                        m_Scene.Spawn<PropActor>(chunk.Id(), *this, wx, wy, tile.prop, tile.tint);
                    prop.SetLocalPosition(static_cast<double>(col), static_cast<double>(row));
                }
            }
        }
        found = m_Chunks.emplace(key, chunk.Id()).first;
    }
    const auto* chunk = m_Scene.Get<TerrainChunkActor>(found->second);
    return chunk->tiles[static_cast<size_t>(y - cy * ChunkSize) * ChunkSize +
                        static_cast<size_t>(x - cx * ChunkSize)];
}

Color World::GroundColor(const Tile& tile)
{
    Color color = {0.34f, 0.43f, 0.28f};

    switch (tile.ground)
    {
    case Ground::Path:
        color = {0.56f, 0.53f, 0.40f};
        break;
    case Ground::Water:
        color = {0.22f, 0.38f, 0.40f};
        break;
    case Ground::Flowers:
        color = {0.38f, 0.46f, 0.29f};
        break;
    case Ground::VolcanicTrail:
        color = {0.37f, 0.28f, 0.22f};
        break;
    case Ground::VolcanicAsh:
        color = {0.28f, 0.23f, 0.21f};
        break;
    case Ground::VolcanicBasalt:
        color = {0.36f, 0.19f, 0.14f};
        break;
    case Ground::VolcanicRim:
        color = {0.22f, 0.18f, 0.17f};
        break;
    default:
        break;
    }

    return Shade(color, tile.tint);
}

void World::PrepareGroundCorners(const TerrainChunkActor& chunk)
{
    if (chunk.colorsReady)
    {
        return;
    }

    // Sample the same four tiles on both sides of a chunk boundary.
    for (int row = 0; row <= ChunkSize; ++row)
    {
        for (int col = 0; col <= ChunkSize; ++col)
        {
            Color color = {0, 0, 0};
            for (int dy : {-1, 0})
            {
                for (int dx : {-1, 0})
                {
                    const int x = col + dx;
                    const int y = row + dy;
                    const bool local = x >= 0 && x < ChunkSize && y >= 0 && y < ChunkSize;
                    const Tile& tile = local ? chunk.tiles[y * ChunkSize + x]
                                             : GetTile(chunk.cx * ChunkSize + x,
                                                       chunk.cy * ChunkSize + y);
                    const Color sample = GroundColor(tile);
                    color.r += sample.r * 0.25f;
                    color.g += sample.g * 0.25f;
                    color.b += sample.b * 0.25f;
                }
            }
            chunk.groundCorners[row * (ChunkSize + 1) + col] = color;
        }
    }
    chunk.colorsReady = true;
}

void World::Stream()
{
    // Cover the inverse-projected viewport plus tall props; unload distant chunks.
    const int radius =
        static_cast<int>(std::ceil(
            (m_Width / (128.0f * m_Zoom) + m_Height / (64.0f * m_Zoom) + 9.0f) / ChunkSize)) +
        1;
    const Coord cx = ChunkAt(m_CameraX);
    const Coord cy = ChunkAt(m_CameraY);
    for (auto it = m_Chunks.begin(); it != m_Chunks.end();)
    {
        // NPCs simulate off camera. Keep loaded settlement/navigation chunks resident,
        // otherwise every off-screen footstep would unload/recreate the same terrain actors.
        const auto overlaps = [&](double x, double y, double extent)
        {
            return it->first.first >= ChunkAt(x - extent) &&
                   it->first.first <= ChunkAt(x + extent) &&
                   it->first.second >= ChunkAt(y - extent) &&
                   it->first.second <= ChunkAt(y + extent);
        };
        const bool villageChunk =
            overlaps(0, 0, LevelOne::CitizenNavigationExtent) ||
            overlaps(LevelOne::CapitalX, LevelOne::CapitalY, LevelOne::CapitalWallExtent);
        if (!villageChunk &&
            (std::abs(it->first.first - cx) > radius || std::abs(it->first.second - cy) > radius))
        {
            m_Scene.Destroy(it->second);
            it = m_Chunks.erase(it);
        }
        else
        {
            ++it;
        }
    }
    for (Coord y = cy - radius; y <= cy + radius; ++y)
    {
        for (Coord x = cx - radius; x <= cx + radius; ++x)
        {
            GetTile(x * ChunkSize, y * ChunkSize);
        }
    }
}

bool World::Walkable(double x, double y)
{
    for (double dy : {-0.18, 0.18})
    {
        for (double dx : {-0.18, 0.18})
        {
            // Load procedural terrain before querying its actor collision nodes.
            GetTile(static_cast<Coord>(std::floor(x + dx + 0.5)),
                    static_cast<Coord>(std::floor(y + dy + 0.5)));
            if (m_Scene.IsBlocked(x + dx, y + dy))
            {
                return false;
            }
        }
    }
    return true;
}

void World::Update(float dt, float screenX, float screenY, bool running)
{
    if (m_Paused || m_Story.failed)
    {
        return;
    }
    m_Time += dt;
    UpdateVillage(dt);
    UpdateStory(dt);
    if (m_Story.failed)
    {
        return;
    }
    if (m_Player->progress.dead)
    {
        return;
    }
    const NPCActor* speaker = m_Scene.Get<NPCActor>(m_Dialog);
    if (speaker && !speaker->IsVisible())
    {
        speaker = nullptr;
    }
    if (!speaker)
    {
        m_Dialog = 0;
    }
    if (speaker || !m_ObjectMessage.empty())
    {
        m_Moving = false;
        return;
    }
    m_Player->SetInput(screenX, screenY, running);
    m_Scene.Update(dt);
}

void World::Zoom(int direction)
{
    m_Zoom = (std::max)(0.6f, (std::min)(1.8f, m_Zoom + direction * 0.1f));
}

void World::ReturnHome()
{
    if (m_Player->progress.dead || m_Story.failed)
    {
        return;
    }
    for (auto* actor : m_Scene.FindAll<Enemy>())
    {
        const auto& enemy = *actor;
        if (enemy.health > 0.0f &&
            std::hypot(enemy.X() - m_Player->X(), enemy.Y() - m_Player->Y()) < 10.0)
        {
            Notify(L"주변에 적이 있어 귀환할 수 없습니다. 거리를 벌린 뒤 R을 누르세요.");
            return;
        }
    }
    m_Player->SetWorldPosition(0.0, 2.5);
    m_CameraX = 0.0;
    m_CameraY = 2.5;
    m_Dialog = 0;
    m_ObjectTitle.clear();
    m_ObjectMessage.clear();
    m_Navigation.timer = 0.0f;
    m_Scene.ClearChildren(m_ProjectileRoot);
}

bool World::CanReach(double x, double y)
{
    const double distance = std::hypot(x - m_Player->X(), y - m_Player->Y());
    // Stop before the target's solid tile; prevent interaction across intervening obstacles.
    for (double step = 0.15; step < distance - 0.8; step += 0.15)
    {
        if (!Walkable(Blend(m_Player->X(), x, step / distance),
                      Blend(m_Player->Y(), y, step / distance)))
        {
            return false;
        }
    }
    return true;
}

ActorId World::FindInteraction()
{
    StoryActor* closest = nullptr;
    double storyDistance = 1.8;
    for (auto* marker : m_Scene.FindAll<StoryActor>())
    {
        const double distance =
            std::hypot(marker->X() - m_Player->X(), marker->Y() - m_Player->Y());
        if (marker->CanInteract() && distance < storyDistance && CanReach(marker->X(), marker->Y()))
        {
            closest = marker;
            storyDistance = distance;
        }
    }
    if (closest)
    {
        return closest->Id();
    }

    ActorId nearest = 0;
    double distance = 1.8;
    for (Actor* actor : m_Scene.FindAll<Actor>())
    {
        if (!actor->CanInteract() || !actor->IsVisible())
        {
            continue;
        }
        const Position2D target = actor->InteractionPosition();
        const double d = std::hypot(m_Player->X() - target.x, m_Player->Y() - target.y);
        if (d < distance && CanReach(target.x, target.y))
        {
            nearest = actor->Id();
            distance = d;
        }
    }
    return nearest;
}

void World::UseObject(Coord x, Coord y, Prop prop)
{
    const bool used = ObjectUsed(x, y);
    m_ObjectTitle = ObjectName(prop);
    switch (prop)
    {
    case Prop::Chest:
        if (used)
        {
            m_ObjectMessage = L"상자는 비어 있다. 챙긴 물자는 이미 가방에 넣어 두었다.";
        }
        else
        {
            const std::uint64_t amount = 3 + Hash(x, y) % 5;
            m_Fragments += amount;
            m_UsedObjects.emplace(x, y);
            SpawnLoot(m_Player->X(), m_Player->Y(), DropKind::Upgrade, 1);
            SpawnLoot(m_Player->X(), m_Player->Y(), DropKind::Soul, 10);
            m_ObjectMessage =
                L"누군가 다음 여행자를 위해 남겨 둔 물자다.\n빛 조각 " + std::to_wstring(amount) +
                L"개를 얻었다.\n강화석과 영혼석도 발견했다. 창을 닫으면 자동으로 습득한다.";
        }
        break;
    case Prop::Herb:
        if (used)
        {
            m_ObjectMessage = L"여린 뿌리가 남아 있다. 다시 자랄 수 있도록 그대로 두자.";
        }
        else
        {
            ++m_Herbs;
            m_UsedObjects.emplace(x, y);
            SpawnLoot(m_Player->X(), m_Player->Y(), DropKind::Heal, 20);
            m_ObjectMessage = L"잎 끝에서 희미한 빛이 난다. 뿌리를 다치지 않게 잎을 모았다.\n별잎 "
                              L"약초 1개를 얻었다. 남은 잎으로 만든 회복약은 창을 닫으면 습득한다.";
        }
        break;
    case Prop::Lore:
    {
        const wchar_t* records[] = {
            L"길을 잃은 이여, 불빛을 따라오라. 그대의 이름을 몰라도 자리는 비워 두겠다.",
            L"우리가 심은 나무의 그늘에서, 언젠가 모르는 누군가가 쉬어 가기를.",
            L"떠난 이를 대신할 수는 없어도, 그가 지키던 약속은 이어 갈 수 있다.",
            L"겨울을 넘긴 날, 우리는 빵 한 덩이를 나누었다. 마을은 그날을 봄이라 불렀다."};
        m_ObjectMessage = std::wstring(L"돌에 남은 글을 읽었다.\n\n") + records[Hash(x, y) % 4];
        if (!used)
        {
            ++m_Records;
            m_UsedObjects.emplace(x, y);
        }
    }
    break;
    case Prop::Shrine:
        if (used)
        {
            m_ObjectMessage = L"작은 불빛이 조용히 빛나고 있다. 이곳을 지나는 누군가에게 길잡이가 "
                              L"되어 줄 것이다.";
        }
        else if (m_Herbs == 0)
        {
            m_ObjectMessage = L"불이 꺼진 작은 성소다.\n별잎 약초 1개가 있으면 향을 피워 불을 밝힐 "
                              L"수 있을 것 같다.";
        }
        else
        {
            --m_Herbs;
            ++m_Shrines;
            m_UsedObjects.emplace(x, y);
            m_ObjectMessage =
                L"별잎 약초 1개를 바치자 따뜻한 불빛이 피어났다.\n잊힌 성소에 다시 빛을 밝혔다.";
        }
        break;
    default:
        m_ObjectTitle.clear();
        m_ObjectMessage.clear();
        break;
    }
    if (!used && ObjectUsed(x, y))
    {
        ++m_Player->progress.life.objectsUsed;
        m_SaveRequested = true;
    }
}

void World::Interact()
{
    if (m_Paused || m_Player->progress.dead || m_Story.failed)
    {
        return;
    }
    if (m_Dialog != 0)
    {
        m_Dialog = 0;
        return;
    }
    if (!m_ObjectMessage.empty())
    {
        m_ObjectTitle.clear();
        m_ObjectMessage.clear();
        return;
    }
    m_Moving = false;
    if (Actor* actor = m_Scene.Get(FindInteraction()))
    {
        actor->Interact();
    }
}

Point World::Project(double x, double y, float height) const
{
    const double dx = x - m_CameraX;
    const double dy = y - m_CameraY;
    if (m_TopDownPass)
    {
        return {m_TopDownCenter.x + static_cast<float>(dx) * 32.0f * m_Zoom,
                m_TopDownCenter.y + static_cast<float>(dy) * 32.0f * m_Zoom,
                height};
    }
    return {m_Width * 0.5f + static_cast<float>(dx - dy) * 32.0f * m_Zoom,
            m_Height * 0.52f + static_cast<float>(dx + dy) * 16.0f * m_Zoom - height * m_Zoom,
            height};
}

void World::Diamond(Renderer& r, double x, double y, float radius, Color color)
{
    r.Polygon({Project(x - radius, y - radius),
               Project(x + radius, y - radius),
               Project(x + radius, y + radius),
               Project(x - radius, y + radius)},
              color);
}

bool World::DrawEnvironment(Renderer& r,
                            const char* asset,
                            double x,
                            double y,
                            float width,
                            float depth,
                            float height,
                            float yaw,
                            bool stretch,
                            float elevation)
{
    ArtDrawRequest model;
    model.asset = asset;
    model.origin = Project(x, y);
    model.zoom = m_Zoom;
    model.fitWidth = width;
    model.fitDepth = depth;
    model.fitHeight = height;
    model.yaw = yaw;
    model.stretchToFit = stretch;
    model.groundCentered = true;
    model.fadeOccluder = true;
    model.heightOffset = elevation;
    return r.DrawArtAsset(model);
}

void World::DrawProp(Renderer& r, double x, double y, Prop prop, float tint)
{
    const auto variant = Hash(static_cast<Coord>(std::floor(x)), static_cast<Coord>(std::floor(y)));
    const char* asset = nullptr;
    float width = 1.0f;
    float height = 0;
    float yaw = 0;
    float depth = 0;
    if (prop == Prop::Tree)
    {
        asset = variant % 3 ? "ENV_EDL_Tree_Oak_A" : "ENV_EDL_Tree_Pine_A";
        width = 1.8f;
        height = 3.0f + (tint - 1) * 0.5f;
    }
    else if (prop == Prop::Rock)
    {
        const char* rocks[] = {"ENV_EDL_Rock_00", "ENV_EDL_Rock_01", "ENV_EDL_Rock_02"};
        asset = rocks[variant % 3];
    }
    else if (prop == Prop::Pillar)
    {
        asset = "ENV_SIL_Ruined_Pillar";
        width = 0.8f;
        height = 1.7f;
    }
    else if (prop == Prop::CharredTree)
    {
        asset = "ENV_CRA_Tree_Charred";
        width = 1.6f;
        height = 2.8f;
    }
    else if (prop == Prop::VolcanicRock)
    {
        asset = "ENV_CRA_Rock_03";
        width = 1.25f;
    }
    else if (prop == Prop::VolcanicRidge)
    {
        asset = "ENV_CRA_DragonSpine_Ridge";
        width = 3.45f;
        depth = 1.65f;
        height = 2.55f + static_cast<float>(variant % 13) * 0.1f;
        yaw = static_cast<float>(
            std::atan2(x - LevelOne::FirstfireCraterX, LevelOne::FirstfireCraterY - y));
    }
    if (asset &&
        DrawEnvironment(r, asset, x, y, width, depth > 0 ? depth : width, height, yaw, depth > 0))
    {
        return;
    }
    const Point p = Project(x, y);
    const float z = m_Zoom;
    r.Ellipse(Offset(p, 13 * z, 3 * z), 25 * z, 10 * z, {0.07f, 0.12f, 0.11f, 0.22f});
    if (prop == Prop::Tree)
    {
        const float height = (68.0f + tint * 18.0f) * z;
        r.Rect(p.x - 4 * z, p.y - 30 * z, 8 * z, 30 * z, {0.27f, 0.21f, 0.14f});
        const Color leaf = Shade({0.20f, 0.34f, 0.25f}, tint);
        for (int layer = 0; layer < 3; ++layer)
        {
            const float bottom = p.y - (18 + layer * 18) * z;
            const float half = (29 - layer * 6) * z;
            const Point top = {p.x, p.y - height - layer * 3 * z};
            r.Polygon({top, {p.x + half, bottom}, {p.x, bottom + 8 * z}, {p.x - half, bottom}},
                      leaf);
            r.Polygon({top, {p.x, bottom + 8 * z}, {p.x - half, bottom}}, Shade(leaf, 1.17f));
        }
    }
    else if (prop == Prop::Rock || prop == Prop::VolcanicRock || prop == Prop::VolcanicRidge)
    {
        const Color stone =
            prop == Prop::Rock ? Color{0.43f, 0.47f, 0.42f} : Color{0.29f, 0.22f, 0.20f};
        r.Polygon({Offset(p, -15 * z, -3 * z),
                   Offset(p, -10 * z, -19 * z),
                   Offset(p, 6 * z, -23 * z),
                   Offset(p, 17 * z, -8 * z),
                   Offset(p, 11 * z, 3 * z),
                   Offset(p, -5 * z, 6 * z)},
                  stone);
        r.Polygon({Offset(p, -10 * z, -19 * z),
                   Offset(p, 6 * z, -23 * z),
                   Offset(p, 3 * z, -7 * z),
                   Offset(p, -15 * z, -3 * z)},
                  Shade(stone, 1.3f));
    }
    else if (prop == Prop::CharredTree)
    {
        const Color bark{0.24f, 0.17f, 0.14f};
        const Point trunk = Project(x, y, 80);
        r.Line(p, trunk, 7 * z, bark);
        r.Line(Offset(trunk, 0, 18 * z), Offset(trunk, -13 * z, 5 * z), 3 * z, bark);
        r.Line(Offset(trunk, 0, 29 * z), Offset(trunk, 16 * z, 11 * z), 4 * z, bark);
    }
    else if (prop == Prop::Pillar)
    {
        Diamond(r, x, y, 0.45f, {0.36f, 0.41f, 0.38f});
        r.Polygon({Offset(p, -9 * z, -4 * z),
                   Offset(p, -9 * z, -48 * z),
                   Offset(p, 0, -54 * z),
                   Offset(p, 0, 1 * z)},
                  {0.62f, 0.63f, 0.52f});
        r.Polygon({Offset(p, 0, 1 * z),
                   Offset(p, 0, -54 * z),
                   Offset(p, 11 * z, -49 * z),
                   Offset(p, 11 * z, -5 * z)},
                  {0.43f, 0.48f, 0.43f});
        r.Line(Offset(p, 1 * z, -38 * z), Offset(p, 6 * z, -31 * z), 2 * z, {0.20f, 0.29f, 0.26f});
        r.Ellipse(Offset(p, 2 * z, -26 * z), 2 * z, 5 * z, {0.85f, 0.71f, 0.38f, 0.8f});
    }
}

void World::DrawObject(Renderer& r, Coord tileX, Coord tileY, Prop prop, double x, double y)
{
    const Point p = Project(static_cast<double>(x), static_cast<double>(y));
    const float z = m_Zoom;
    const bool used = ObjectUsed(tileX, tileY);
    const Color gold = {0.90f, 0.73f, 0.43f};
    const char* asset = prop == Prop::Herb ? (used ? "ENV_EDL_Bush_Green" : "ENV_EDL_Bush_Harvest")
                        : prop == Prop::Lore   ? "ENV_SIL_Ruined_Pillar"
                        : prop == Prop::Shrine ? "ENV_SIL_Primal_Altar"
                                               : nullptr;
    const float modelHeight = prop == Prop::Herb   ? (used ? 0.2f : 0.7f)
                              : prop == Prop::Lore ? 1.7f
                                                   : 0.7f;
    const float footprint = prop == Prop::Shrine ? 1.0f : 0.8f;
    if (asset && DrawEnvironment(r, asset, x, y, footprint, footprint, modelHeight, 0, true))
    {
        if (!used)
        {
            const Point marker = Project(x, y, modelHeight * 32 + 12 + std::sin(m_Time * 2) * 2);
            r.Polygon({Offset(marker, 0, -3 * z),
                       Offset(marker, 3 * z, 0),
                       Offset(marker, 0, 3 * z),
                       Offset(marker, -3 * z, 0)},
                      {gold.r, gold.g, gold.b, 0.85f});
        }
        else if (prop == Prop::Shrine)
        {
            const Point flame = Project(x, y, modelHeight * 32);
            r.Polygon({Offset(flame, -5 * z, 0),
                       Offset(flame, 0, (-14 + std::sin(m_Time * 5) * 2) * z),
                       Offset(flame, 6 * z, 0)},
                      Glow({1, 0.77f, 0.30f}, 5));
        }
        return;
    }
    auto at = [&](float dx, float dy)
    {
        return Offset(p, dx * z, dy * z);
    };
    r.Ellipse(at(4, 2), 19 * z, 7 * z, {0.07f, 0.12f, 0.11f, 0.25f});
    float markerHeight = 30;
    if (prop == Prop::Chest)
    {
        r.Polygon({at(-17, -5), at(4, 4), at(4, -12), at(-17, -21)}, {0.50f, 0.32f, 0.17f});
        r.Polygon({at(4, 4), at(19, -5), at(19, -21), at(4, -12)}, {0.32f, 0.23f, 0.14f});
        r.Polygon({at(-17, -21), at(-2, -30), at(19, -21), at(4, -12)},
                  used ? Color{0.12f, 0.15f, 0.12f} : Color{0.65f, 0.44f, 0.22f});
        if (used)
        {
            r.Polygon({at(-17, -21), at(-2, -30), at(-3, -44), at(-18, -35)},
                      {0.52f, 0.36f, 0.21f});
            r.Line(at(-18, -35), at(-3, -44), 2 * z, gold);
        }
        r.Line(at(-12, -19), at(-12, -4), 2 * z, {0.72f, 0.61f, 0.35f});
        r.Line(at(0, -14), at(0, 1), 2 * z, {0.72f, 0.61f, 0.35f});
        r.Rect(p.x - 5 * z, p.y - 12 * z, 5 * z, 6 * z, used ? Color{0.34f, 0.31f, 0.23f} : gold);
        markerHeight = 43;
    }
    else if (prop == Prop::Herb)
    {
        r.Ellipse(p, 12 * z, 5 * z, {0.26f, 0.31f, 0.19f});
        r.Line(at(0, 0), at(0, used ? -5.0f : -19.0f), 2 * z, {0.40f, 0.57f, 0.28f});
        if (used)
        {
            r.Line(at(-4, 0), at(-2, -5), 2 * z, {0.34f, 0.43f, 0.25f});
            r.Line(at(3, 0), at(4, -4), 2 * z, {0.34f, 0.43f, 0.25f});
        }
        else
        {
            for (int i = 0; i < 3; ++i)
            {
                const float h = -6.0f - i * 5;
                r.Polygon({at(0, h), at(-12 + i * 2.0f, h - 7), at(-9 + i * 2.0f, h + 1)},
                          {0.43f, 0.63f, 0.34f});
                r.Polygon({at(0, h), at(10 - i * 2.0f, h - 8), at(9 - i * 2.0f, h)},
                          {0.58f, 0.73f, 0.42f});
            }
            r.Ellipse(at(0, -22), 4 * z, 4 * z, Glow({0.84f, 0.78f, 0.95f}, 1.8f));
            r.Ellipse(at(0, -22), 2 * z, 2 * z, gold);
        }
    }
    else if (prop == Prop::Lore)
    {
        DrawProp(r, static_cast<double>(x), static_cast<double>(y), Prop::Pillar, 1);
        for (int i = 0; i < 3; ++i)
        {
            r.Line(at(-7, -35 + i * 6.0f),
                   at(-2, -38 + i * 6.0f),
                   z,
                   used ? Color{0.45f, 0.75f, 0.73f} : gold);
        }
        markerHeight = 65;
    }
    else if (prop == Prop::Shrine)
    {
        Diamond(r, static_cast<double>(x), static_cast<double>(y), 0.45f, {0.51f, 0.51f, 0.42f});
        r.Rect(p.x - 15 * z, p.y - 43 * z, 7 * z, 40 * z, {0.50f, 0.54f, 0.47f});
        r.Rect(p.x + 8 * z, p.y - 43 * z, 7 * z, 40 * z, {0.37f, 0.44f, 0.40f});
        r.Polygon({at(-21, -40), at(0, -61), at(21, -40)}, {0.57f, 0.59f, 0.49f});
        r.Polygon({at(-13, -40), at(0, -52), at(13, -40)}, {0.29f, 0.38f, 0.34f});
        r.Rect(p.x - 7 * z, p.y - 17 * z, 14 * z, 13 * z, {0.34f, 0.37f, 0.31f});
        r.Ellipse(at(0, -17), 9 * z, 3 * z, {0.60f, 0.55f, 0.39f});
        if (used)
        {
            // Render only the luminous source; post-processing supplies the halo.
            r.Polygon({at(-5, -19), at(0, -35 + std::sin(m_Time * 5) * 2), at(6, -19)},
                      Glow({1.0f, 0.77f, 0.30f}, 5.0f));
            r.Ellipse(at(0, -24), 2 * z, 5 * z, Glow({1.0f, 0.95f, 0.64f}, 8.0f));
        }
        markerHeight = 71;
    }
    if (!used)
    {
        const float floatY = -markerHeight + std::sin(m_Time * 2.0f) * 2;
        // A small translucent glint identifies untouched objects without triggering occlusion fades.
        r.Polygon({at(0, floatY - 3), at(3, floatY), at(0, floatY + 3), at(-3, floatY)},
                  {gold.r, gold.g, gold.b, 0.85f});
    }
}

void World::DrawHouse(Renderer& r, const HouseActor& h)
{
    const char* asset = h.villageId == "valtern" ? "ENV_VAL_Townhouse"
                        : h.number % 2           ? "ENV_ERD_House_Timber_A"
                                                 : "ENV_ERD_House_Timber_B";
    if (h.villageId != "valtern")
    {
        if (h.residentName.find(L"대장장이") != std::wstring::npos)
        {
            asset = "ENV_ERD_Smithy";
        }
        else if (h.residentName.find(L"약초") != std::wstring::npos)
        {
            asset = "ENV_ERD_Herbalist";
        }
        else if (h.residentName.find(L"여관") != std::wstring::npos)
        {
            asset = "ENV_ERD_Inn_Lantern";
        }
    }
    // Authored doors face -Y; village entrances and interaction points are on +Y.
    if (DrawEnvironment(r, asset, h.X(), h.Y(), 2.7f, 2.3f, 3.0f, 3.14159265f, true))
    {
        return;
    }
    const float z = m_Zoom;
    auto at = [&](double dx, double dy, float height)
    {
        return Project(h.X() + dx, h.Y() + dy, height);
    };
    r.Ellipse(at(0.65, 0.5, 0), 75 * z, 26 * z, {0.08f, 0.12f, 0.10f, 0.25f});
    const Point left = at(-1.15, 0.95, 0);
    const Point front = at(1.15, 0.95, 0);
    const Point right = at(1.15, -0.95, 0);
    const Point lt = at(-1.15, 0.95, 50);
    const Point ft = at(1.15, 0.95, 50);
    const Point rt = at(1.15, -0.95, 50);
    r.Polygon({left, front, ft, lt}, {0.70f, 0.64f, 0.48f});
    r.Polygon({front, right, rt, ft}, {0.48f, 0.46f, 0.35f});
    for (double x : {-1.15, 0.0, 1.15})
    {
        r.Line(at(x, 0.96, 0), at(x, 0.96, 50), 4 * z, {0.29f, 0.25f, 0.18f});
    }
    for (double y : {-0.95, 0.95})
    {
        r.Line(at(1.16, y, 0), at(1.16, y, 50), 4 * z, {0.25f, 0.23f, 0.17f});
    }
    r.Line(at(-1.15, 0.96, 12), at(1.15, 0.96, 12), 4 * z, {0.40f, 0.36f, 0.27f});
    // Front door and warm window are geometry on the two visible walls.
    r.Polygon({at(0.22, 0.97, 0), at(0.78, 0.97, 0), at(0.78, 0.97, 32), at(0.22, 0.97, 32)},
              {0.25f, 0.23f, 0.17f});
    r.Polygon({at(-0.88, 0.98, 23), at(-0.32, 0.98, 23), at(-0.32, 0.98, 39), at(-0.88, 0.98, 39)},
              Glow({0.92f, 0.69f, 0.33f}, 3.2f));
    r.Line(at(-0.60, 0.99, 23), at(-0.60, 0.99, 39), 2 * z, {0.40f, 0.31f, 0.20f});
    r.Polygon({at(1.18, -0.50, 23), at(1.18, 0.18, 23), at(1.18, 0.18, 38), at(1.18, -0.50, 38)},
              Glow({0.80f, 0.58f, 0.28f}, 2.5f));
    // Ridge follows the world X axis. Far roof first, then the near slope and gable.
    const Point ridgeA = at(-1.38, 0, 83);
    const Point ridgeB = at(1.38, 0, 83);
    r.Polygon({at(-1.38, -1.20, 49), at(1.38, -1.20, 49), ridgeB, ridgeA}, Shade(h.roof, 0.85f));
    r.Polygon({ridgeA, ridgeB, at(1.38, 1.20, 49), at(-1.38, 1.20, 49)}, h.roof);
    r.Polygon({ridgeB, at(1.38, -1.20, 49), at(1.38, 1.20, 49)}, Shade(h.roof, 0.7f));
    for (double x : {-1.1, -0.55, 0.0, 0.55, 1.1})
    {
        r.Line(at(x, 0, 83), at(x, 1.20, 49), 1 * z, Shade(h.roof, 1.25f));
    }
    r.Line(ridgeA, ridgeB, 3 * z, Shade(h.roof, 1.4f));
    const Point chimney = at(-0.7, -0.35, 71);
    r.Rect(chimney.x - 5 * z, chimney.y - 22 * z, 10 * z, 25 * z, {0.40f, 0.38f, 0.32f});
    r.Rect(chimney.x - 7 * z, chimney.y - 24 * z, 14 * z, 5 * z, {0.53f, 0.50f, 0.42f});
    for (int i = 0; i < 3; ++i)
    {
        const float rise = std::fmod(m_Time * 8 + i * 13.0f, 40.0f);
        r.Ellipse(Offset(chimney, (std::sin(m_Time + i) * 4 + rise * 0.18f) * z, (-30 - rise) * z),
                  (5 + rise * 0.13f) * z,
                  (4 + rise * 0.09f) * z,
                  {0.77f, 0.77f, 0.65f, 0.18f * (1 - rise / 40)});
    }
}

void World::DrawPerson(Renderer& r, double x, double y, Color coat, bool player)
{
    const Point p = Project(x, y);
    const float z = m_Zoom;
    const float bob = player && m_Moving ? std::sin(m_Walk) * 1.4f * z : 0.0f;
    r.Ellipse(Offset(p, 3 * z, 2 * z), 10 * z, 4 * z, {0.05f, 0.10f, 0.09f, 0.33f});
    const Point b = Offset(p, 0, bob);
    const float stride = player && m_Moving ? std::sin(m_Walk) * 3 * z : 0;
    r.Line(Offset(b, -3 * z, -11 * z), Offset(p, -4 * z + stride, 0), 4 * z, {0.20f, 0.23f, 0.22f});
    r.Line(Offset(b, 3 * z, -11 * z), Offset(p, 4 * z - stride, 0), 4 * z, {0.16f, 0.19f, 0.18f});
    r.Polygon({Offset(b, -6 * z, -28 * z),
               Offset(b, 5 * z, -28 * z),
               Offset(b, 9 * z, -9 * z),
               Offset(b, -9 * z, -9 * z)},
              Shade(coat, 0.7f));
    r.Polygon({Offset(b, -5 * z, -28 * z),
               Offset(b, 4 * z, -28 * z),
               Offset(b, 5 * z, -12 * z),
               Offset(b, -6 * z, -12 * z)},
              coat);
    r.Line(Offset(b, -5 * z, -16 * z), Offset(b, 6 * z, -16 * z), 2 * z, {0.31f, 0.26f, 0.18f});
    r.Ellipse(Offset(b, 0, -33 * z), 5 * z, 6 * z, {0.80f, 0.65f, 0.45f});
    r.Polygon({Offset(b, -6 * z, -33 * z),
               Offset(b, -5 * z, -39 * z),
               Offset(b, 4 * z, -40 * z),
               Offset(b, 6 * z, -33 * z)},
              player ? Color{0.27f, 0.24f, 0.20f} : Shade(coat, 0.65f));
    if (player)
    {
        r.Line(Offset(b, 7 * z, -23 * z), Offset(b, 12 * z, -4 * z), 2 * z, {0.72f, 0.65f, 0.43f});
        r.Ellipse(Offset(b, 10 * z, -21 * z), 3 * z, 4 * z, Glow({1.0f, 0.78f, 0.32f}, 6.0f));
        r.Polygon({Offset(b, 0, -52 * z),
                   Offset(b, 4 * z, -47 * z),
                   Offset(b, 0, -43 * z),
                   Offset(b, -4 * z, -47 * z)},
                  {0.94f, 0.80f, 0.49f});
    }
}

void World::DrawHearth(Renderer& r, const HearthActor& hearth)
{
    Point p = Project(hearth.X(), hearth.Y());
    const float z = m_Zoom;
    // No ground-space glow rings: the HDR flame becomes the bloom source.
    if (DrawEnvironment(r, "ENV_ERD_Campfire_Unlit", hearth.X(), hearth.Y(), 1.2f, 1.2f))
    {
        p.y += 27 * z;
    }
    else
    {
        Diamond(r, hearth.X(), hearth.Y(), 0.6f, {0.42f, 0.43f, 0.35f});
        r.Rect(p.x - 4 * z, p.y - 34 * z, 8 * z, 32 * z, {0.30f, 0.28f, 0.22f});
        r.Polygon({Offset(p, -14 * z, -32 * z),
                   Offset(p, 14 * z, -32 * z),
                   Offset(p, 8 * z, -23 * z),
                   Offset(p, -8 * z, -23 * z)},
                  {0.34f, 0.29f, 0.20f});
    }
    const float flicker = std::sin(m_Time * 7) * 3 * z;
    r.Polygon({Offset(p, -10 * z, -32 * z),
               Offset(p, -5 * z, -45 * z),
               Offset(p, -1 * z, -40 * z),
               Offset(p, 4 * z, -53 * z + flicker),
               Offset(p, 10 * z, -32 * z)},
              Glow({0.93f, 0.48f, 0.17f}, 4.0f));
    r.Polygon(
        {Offset(p, -5 * z, -31 * z), Offset(p, 0, -45 * z + flicker), Offset(p, 5 * z, -31 * z)},
        Glow({1.0f, 0.84f, 0.43f}, 7.0f));
}

void World::DrawTerrain(Renderer& r, const TerrainChunkActor& chunk)
{
    const double offsetX = chunk.X() - static_cast<double>(chunk.cx * ChunkSize);
    const double offsetY = chunk.Y() - static_cast<double>(chunk.cy * ChunkSize);
    const Point center = Project(chunk.X() + 7.5, chunk.Y() + 7.5);
    const float halfWidth = ChunkSize * 32.0f * m_Zoom;
    const float halfHeight = ChunkSize * 16.0f * m_Zoom;
    if (!m_TopDownPass &&
        (center.x + halfWidth < -110 * m_Zoom || center.x - halfWidth > m_Width + 110 * m_Zoom ||
         center.y + halfHeight < -40 * m_Zoom || center.y - halfHeight > m_Height + 150 * m_Zoom))
    {
        return;
    }
    if (!m_TopDownPass)
    {
        PrepareGroundCorners(chunk);
    }
    for (Coord y = chunk.cy * ChunkSize; y < (chunk.cy + 1) * ChunkSize; ++y)
    {
        for (Coord x = chunk.cx * ChunkSize; x < (chunk.cx + 1) * ChunkSize; ++x)
        {
            const double worldX = static_cast<double>(x) + offsetX;
            const double worldY = static_cast<double>(y) + offsetY;
            if (m_TopDownPass && (std::abs(worldX - m_CameraX) > MiniMapHalfExtent + 1 ||
                                  std::abs(worldY - m_CameraY) > MiniMapHalfExtent + 1))
            {
                continue;
            }
            const Point p = Project(worldX, worldY);
            if (p.x < -110 * m_Zoom || p.x > m_Width + 110 * m_Zoom || p.y < -40 * m_Zoom ||
                p.y > m_Height + 150 * m_Zoom)
            {
                continue;
            }
            const auto row = static_cast<size_t>(y - chunk.cy * ChunkSize);
            const auto col = static_cast<size_t>(x - chunk.cx * ChunkSize);
            const Tile& tile = chunk.tiles[row * ChunkSize + col];
            if (m_TopDownPass)
            {
                const float size = 32 * m_Zoom;
                r.Rect(p.x - size / 2, p.y - size / 2, size, size, GroundColor(tile));
                continue;
            }
            const auto corner = row * (ChunkSize + 1) + col;
            r.GradientQuad({Project(worldX - 0.5, worldY - 0.5),
                            Project(worldX + 0.5, worldY - 0.5),
                            Project(worldX + 0.5, worldY + 0.5),
                            Project(worldX - 0.5, worldY + 0.5)},
                           {chunk.groundCorners[corner],
                            chunk.groundCorners[corner + 1],
                            chunk.groundCorners[corner + ChunkSize + 2],
                            chunk.groundCorners[corner + ChunkSize + 1]});
            const auto h = Hash(x, y);
            if (tile.ground == Ground::Water && h % 3 == 0)
            {
                const float wave =
                    static_cast<float>(std::sin(m_Time * 1.7 + x * 0.35 + y * 0.4)) * 3 * m_Zoom;
                r.Line(Offset(p, -10 * m_Zoom, wave),
                       Offset(p, 9 * m_Zoom, wave),
                       m_Zoom,
                       {0.59f, 0.73f, 0.66f, 0.28f});
            }
            else if (tile.ground == Ground::Path && h % 3 == 0)
            {
                r.Line(Offset(p, -8 * m_Zoom, 0),
                       Offset(p, -1 * m_Zoom, 3 * m_Zoom),
                       m_Zoom,
                       {0.36f, 0.37f, 0.29f, 0.3f});
                r.Line(Offset(p, 6 * m_Zoom, -4 * m_Zoom),
                       Offset(p, 11 * m_Zoom, -2 * m_Zoom),
                       m_Zoom,
                       {0.76f, 0.70f, 0.53f, 0.5f});
            }
            else if (tile.ground == Ground::VolcanicBasalt && h % 5 == 0)
            {
                const double side = (h & 8) ? 1.0 : -1.0;
                const Point bend = Project(worldX + 0.08, worldY - 0.06 * side);
                const Color ember = Glow({0.74f, 0.22f, 0.08f, 0.8f}, 1.4f);
                r.Line(Project(worldX - 0.40, worldY + 0.28 * side), bend, 1.3f * m_Zoom, ember);
                r.Line(bend, Project(worldX + 0.42, worldY + 0.12 * side), m_Zoom, ember);
            }
            else if (tile.ground == Ground::Flowers)
            {
                for (int i = 0; i < 3; ++i)
                {
                    r.Rect(p.x + (i * 9 - 10) * m_Zoom,
                           p.y + ((h >> (i * 3)) % 7 - 3.0f) * m_Zoom,
                           2 * m_Zoom,
                           2 * m_Zoom,
                           {0.85f, 0.74f, 0.44f});
                }
            }
        }
    }
}

void World::DrawHUD(Renderer& r)
{
    const Color ink = {0.90f, 0.87f, 0.75f};
    const Color muted = {0.64f, 0.71f, 0.65f};
    const Color gold = {0.90f, 0.73f, 0.43f};
    const bool wide = m_Width >= 800 && m_Height >= 550;
    r.Rect(20, 20, wide ? 302.0f : 280.0f, 138, {0.08f, 0.14f, 0.14f, 0.93f});
    r.Rect(20, 20, 3, 138, gold);
    r.Text(38, 44, L"삶과 세계 · 제" + std::to_wstring(m_Session.generation) + L"대 여정", gold);
    const bool village = LevelOne::IsSafe(m_Player->X(), m_Player->Y());
    const bool crater = LevelOne::InFirstfireCrater(m_Player->X(), m_Player->Y());
    const wchar_t* villageName = m_Story.quest == 0 || m_Story.quest >= 37 ? L"에르딘 · 등불 수확제"
                                 : m_Story.quest <= 3 ? L"에르딘 · 붉은 날개"
                                                      : L"에르딘 · 복구의 나날";
    r.Text(38,
           70,
           LevelOne::InCapital(m_Player->X(), m_Player->Y()) ? L"발테른 성도 · 백작령"
           : crater                                          ? L"첫불의 분화구"
           : village                                         ? villageName
                                                             : L"영지의 길 · 야외",
           ink,
           true);
    r.Text(38, 94, L"소지금 " + std::to_wstring(m_Coins) + L"닢 · N 주민 현황", muted);
    r.Text(38,
           120,
           L"약초 " + std::to_wstring(m_Herbs) + L"  ·  빛 조각 " + std::to_wstring(m_Fragments),
           ink);
    r.Text(38,
           144,
           L"기록석 " + std::to_wstring(m_Records) + L"  ·  밝힌 성소 " +
               std::to_wstring(m_Shrines),
           muted);

    const Actor* target = m_Scene.Get(FindInteraction());
    if (target && m_Dialog == 0 && m_ObjectMessage.empty() && !m_Player->progress.dead)
    {
        const Point p = Project(target->X(), target->Y(), target->InteractionHeight());
        const float boxWidth = dynamic_cast<const PropActor*>(target) ? 280.0f : 180.0f;
        const float left =
            (std::max)(8.0f, (std::min)(p.x - boxWidth * 0.5f, m_Width - boxWidth - 8));
        r.Rect(left, p.y - 19, boxWidth, 28, {0.08f, 0.14f, 0.14f, 0.9f});
        r.Text(left + 10, p.y, target->InteractionLabel(), gold);
    }

    const float bottom = m_Height - 108;
    r.Rect(20, bottom, m_Width - 40, 88, {0.08f, 0.14f, 0.14f, 0.94f});
    r.Text(34,
           bottom + 19,
           wide ? "WASD / ARROWS  Move     SHIFT  Run     WHEEL / +/-  Zoom     E  Interact     V  "
                  "Range   F9 Save"
                : "WASD Move   E Interact   R Home",
           ink);
    std::ostringstream status;
    status << std::fixed << std::setprecision(1) << "X " << m_Player->X() << "  Y "
           << m_Player->Y();
    if (wide)
    {
        status << "     CHUNKS " << m_Chunks.size() << "     C Grid   R Home   P Pause   ESC Exit";
    }
    r.Text(34, bottom + 36, status.str(), muted);
    const auto& effects = r.Post().Options();
    auto onOff = [](bool enabled)
    {
        return enabled ? "ON" : "OFF";
    };
    std::ostringstream fx;
    if (!r.Post().Available())
    {
        fx << "FX UNAVAILABLE / see console";
    }
    else
    {
        fx << "F1 FX " << onOff(effects.enabled);
        if (wide)
        {
            fx << "   F2 Bloom " << onOff(effects.bloom) << "   F3 Vignette "
               << onOff(effects.vignette) << "   F4 Edge blur " << onOff(effects.edgeBlur)
               << "   F5 HDR " << onOff(effects.toneMapping);
        }
        else
        {
            fx << "   F2-F5 Effects";
        }
    }
    r.Text(34, bottom + 56, fx.str(), gold);
    std::ostringstream exposure;
    exposure << std::fixed << std::setprecision(2) << "[ / ] Exposure " << effects.exposure
             << "   F6 Reset";
    r.Text(34, bottom + 74, exposure.str(), muted);

    const NPCActor* speaker = m_Scene.Get<NPCActor>(m_Dialog);
    if (speaker && !speaker->IsVisible())
    {
        speaker = nullptr;
    }
    if (!speaker)
    {
        m_Dialog = 0;
    }
    if (speaker || !m_ObjectMessage.empty())
    {
        const bool dialogue = speaker != nullptr;
        const std::wstring title = dialogue ? speaker->name : m_ObjectTitle;
        const std::wstring body = dialogue ? speaker->Dialogue() : m_ObjectMessage;
        const float width = (std::min)(620.0f, m_Width - 40);
        const float textWidth = (std::max)(1.0f, width - 36);
        const std::wstring footer = L"전투만 멈춥니다 · 주민은 생활 중 · E 닫기";
        const int nameLines = r.TextLines(title, textWidth, true);
        const int bodyLines = r.TextLines(body, textWidth);
        const int footerLines = r.TextLines(footer, textWidth);
        const float bodyBaseline = 30.0f + nameLines * 28.0f;
        const float footerBaseline = bodyBaseline + bodyLines * 24.0f + 8.0f;
        const float height = footerBaseline + (footerLines - 1) * 24.0f + 18.0f;
        const float x = (m_Width - width) * 0.5f;
        const float y = bottom - height - 12;
        r.Rect(x, y, width, height, {0.09f, 0.15f, 0.15f, 0.98f});
        r.Rect(x, y, 3, height, gold);
        r.Text(x + 18, y + 30, title, gold, true, textWidth);
        // Fixed short preview; AI generation will replace this in a later milestone.
        r.Text(x + 18, y + bodyBaseline, body, ink, false, textWidth);
        r.Text(x + 18, y + footerBaseline, footer, muted, false, textWidth);
    }
    DrawVillageHUD(r);
    if (m_Paused)
    {
        r.Rect(m_Width * 0.5f - 85, 130, 170, 40, {0.08f, 0.14f, 0.14f, 0.95f});
        r.Text(m_Width * 0.5f - 60, 156, "PAUSED / P", gold, true);
    }
}
