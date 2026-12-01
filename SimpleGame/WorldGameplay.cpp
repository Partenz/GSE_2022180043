#include "stdafx.h"
#include "World.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <iomanip>
#include <sstream>

namespace
{
    constexpr double BossX = LevelOne::BossX;
    constexpr double BossY = LevelOne::BossY;
    constexpr int BossKills = LevelOne::BossKills;
    constexpr int FlowRadius = 20;

    std::pair<std::int64_t, std::int64_t> Cell(double x, double y)
    {
        return {static_cast<std::int64_t>(std::floor(x + 0.5)),
                static_cast<std::int64_t>(std::floor(y + 0.5))};
    }
} // namespace

World::World()
{
    InitializeScene();
    const auto clock = static_cast<std::uint64_t>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count());
    m_Session.seed = static_cast<std::uint32_t>(clock ^ (clock >> 32));
    m_Session.random.seed(m_Session.seed);
    m_Scene.ClearChildren(m_LootRoot);
    SpawnStarterLoot();
    Notify(L"에르딘에 오신 것을 환영합니다. J로 이야기를 확인하고 주민 3명과 대화해 보세요.");
}

void World::Notify(const std::wstring& message)
{
    m_Session.notice = message;
    m_Session.noticeTimer = 5.0f;
}

void World::ToggleAttackRange()
{
    m_Session.showRange = !m_Session.showRange;
}

void World::MoveUnit(Actor& actor, double dx, double dy)
{
    if (Walkable(actor.X() + dx, actor.Y()))
    {
        actor.Translate(dx, 0);
    }
    if (Walkable(actor.X(), actor.Y() + dy))
    {
        actor.Translate(0, dy);
    }
}

bool World::ClearShot(double x, double y, double targetX, double targetY)
{
    const double distance = std::hypot(targetX - x, targetY - y);
    const int steps = (std::max)(1, static_cast<int>(std::ceil(distance / 0.2)));
    for (int i = 1; i <= steps; ++i)
    {
        const double t = static_cast<double>(i) / steps;
        if (!Walkable(x + (targetX - x) * t, y + (targetY - y) * t))
        {
            return false;
        }
    }

    return true;
}

void World::BuildFlow()
{
    m_Navigation.costs.clear();
    const auto root = Cell(m_Player->X(), m_Player->Y());
    std::deque<std::pair<Coord, Coord>> queue;
    m_Navigation.costs.emplace(root, 0);
    queue.push_back(root);

    while (!queue.empty())
    {
        const auto cell = queue.front();
        queue.pop_front();
        const int nextDistance = m_Navigation.costs.at(cell) + 1;
        for (const auto& direction : {std::make_pair(-1, 0),
                                      std::make_pair(1, 0),
                                      std::make_pair(0, -1),
                                      std::make_pair(0, 1)})
        {
            const auto next =
                std::make_pair(cell.first + direction.first, cell.second + direction.second);
            if (std::abs(next.first - root.first) > FlowRadius ||
                std::abs(next.second - root.second) > FlowRadius ||
                m_Navigation.costs.find(next) != m_Navigation.costs.end())
            {
                continue;
            }

            if (Walkable(static_cast<double>(next.first), static_cast<double>(next.second)))
            {
                m_Navigation.costs.emplace(next, nextDistance);
                queue.push_back(next);
            }
        }
    }
}

Point World::FlowDirection(double x, double y) const
{
    const auto cell = Cell(x, y);
    const auto root = Cell(m_Player->X(), m_Player->Y());
    double targetX = m_Player->X();
    double targetY = m_Player->Y();
    if (cell != root)
    {
        const auto current = m_Navigation.costs.find(cell);
        if (current == m_Navigation.costs.end())
        {
            return {0, 0};
        }

        int distance = current->second;
        targetX = static_cast<double>(cell.first);
        targetY = static_cast<double>(cell.second);
        for (const auto& direction : {std::make_pair(-1, 0),
                                      std::make_pair(1, 0),
                                      std::make_pair(0, -1),
                                      std::make_pair(0, 1)})
        {
            const auto next =
                std::make_pair(cell.first + direction.first, cell.second + direction.second);
            const auto found = m_Navigation.costs.find(next);
            if (found != m_Navigation.costs.end() && found->second < distance)
            {
                distance = found->second;
                targetX = static_cast<double>(next.first);
                targetY = static_cast<double>(next.second);
            }
        }
    }

    const double length = std::hypot(targetX - x, targetY - y);
    if (length < 0.01)
    {
        return {0, 0};
    }

    return {static_cast<float>((targetX - x) / length), static_cast<float>((targetY - y) / length)};
}

void World::SpawnEnemies(float dt)
{
    if ((m_Story.quest >= 1 && m_Story.quest <= 3) || (m_Story.quest >= 29 && m_Story.quest <= 38))
    {
        return;
    }
    if (m_Level.cleared)
    {
        return;
    }

    if (m_Story.quest == 39 && !m_Level.bossSpawned && m_Player->progress.life.kills >= BossKills &&
        m_Player->progress.level >= 3 && m_Player->progress.weaponRank >= 1)
    {
        auto& boss = m_Scene.Spawn<Enemy>(m_EnemyRoot, *this);
        boss.SetWorldPosition(BossX, BossY);
        boss.health = 380.0f;
        boss.maxHealth = boss.health;
        boss.boss = true;
        boss.attackTimer = 2.0f;

        m_Level.bossSpawned = true;
        Notify(L"보스 '잿빛 수호자'가 깨어났습니다. X 32 / Y 0의 공터로 향하세요.");
    }

    m_Level.spawnTimer -= dt;
    if (LevelOne::IsSafe(m_Player->X(), m_Player->Y()) || m_Level.spawnTimer > 0.0f)
    {
        return;
    }

    m_Level.spawnTimer = m_Level.bossSpawned ? 4.0f : 2.2f;
    if (m_Scene.Count<Enemy>() >= (m_Level.bossSpawned ? 8U : 14U))
    {
        return;
    }

    std::uniform_real_distribution<double> angle(0.0, 6.283185307);
    std::uniform_real_distribution<double> radius(7.0, 11.0);
    for (int attempt = 0; attempt < 32; ++attempt)
    {
        const double a = angle(m_Session.random);
        const double r = radius(m_Session.random);
        const auto cell = Cell(m_Player->X() + std::cos(a) * r, m_Player->Y() + std::sin(a) * r);
        const double x = static_cast<double>(cell.first);
        const double y = static_cast<double>(cell.second);
        if (LevelOne::IsSafe(x, y, 1.0) ||
            m_Navigation.costs.find(cell) == m_Navigation.costs.end() || !Walkable(x, y))
        {
            continue;
        }

        bool occupied = false;
        for (auto* actor : m_Scene.FindAll<Enemy>())
        {
            const auto& enemy = *actor;
            if (std::hypot(enemy.X() - x, enemy.Y() - y) < 1.2)
            {
                occupied = true;
            }
        }

        if (!occupied)
        {
            auto& enemy = m_Scene.Spawn<Enemy>(m_EnemyRoot, *this);
            enemy.SetWorldPosition(x, y);
            const unsigned roll = m_Session.random();
            enemy.species = m_Story.quest >= 28   ? 4 + roll % 3
                            : m_Story.quest >= 16 ? 4 + roll % 2
                            : m_Story.quest >= 12 ? 2 + roll % 2
                                                  : roll % 2;
            enemy.fast = enemy.species == 0 || enemy.species == 2 || enemy.species == 4;
            const float health[] = {30, 50, 44, 28, 55, 80, 95};
            enemy.health = health[enemy.species];
            enemy.maxHealth = enemy.health;

            return;
        }
    }
}

void World::GainExperience(int amount)
{
    m_Player->progress.life.experienceEarned += amount;
    m_Player->progress.experience += amount;
    while (m_Player->progress.level < 20 &&
           m_Player->progress.experience >= m_Player->progress.ExperienceRequired())
    {
        m_Player->progress.experience -= m_Player->progress.ExperienceRequired();
        ++m_Player->progress.level;
        const float healing =
            (std::min)(24.0f, m_Player->progress.MaxHealth() - m_Player->progress.health);
        m_Player->progress.health += healing;
        m_Player->progress.life.healing += healing;
        Notify(L"레벨 " + std::to_wstring(m_Player->progress.level) +
               L"! 공격력·공격 속도·최대 체력·흡수 범위가 증가했습니다.");
    }

    if (m_Player->progress.level == 20)
    {
        m_Player->progress.experience = 0;
    }
}

void World::DamagePlayer(float amount)
{
    if (m_Player->progress.dead || m_Player->progress.invulnerability > 0.0f ||
        LevelOne::IsSafe(m_Player->X(), m_Player->Y()))
    {
        return;
    }

    if (m_Story.quest >= 27)
    {
        amount *= 0.8f;
    }
    const float actual = (std::min)(amount, m_Player->progress.health);
    m_Player->progress.life.damageTaken += actual;
    m_Player->progress.health = (std::max)(0.0f, m_Player->progress.health - amount);
    m_Player->progress.invulnerability = 0.75f;
    if (m_Player->progress.health <= 0.0f)
    {
        Die();
    }
}

void World::TriggerTestDeath()
{
    if (!m_Story.failed)
    {
        Die();
    }
}

void World::Die()
{
    if (m_Player->progress.dead)
    {
        return;
    }

    // Latch death before publishing the record: one death creates exactly one NPC.
    m_Player->progress.health = 0.0f;
    m_Player->progress.dead = true;
    m_Moving = false;
    auto& npc = m_Scene.Spawn<LegacyNPC>(m_LegacyRoot, *this);
    npc.SetWorldPosition(m_Player->X(), m_Player->Y());
    npc.generation = m_Session.generation;
    npc.level = m_Player->progress.level;
    npc.weaponRank = m_Player->progress.weaponRank;
    npc.record = m_Player->progress.life;
    npc.name = L"제" + std::to_wstring(npc.generation) + L"대 삶의 전승자";
    npc.personality = npc.record.objectsUsed + npc.record.pickups > npc.record.kills * 2
                          ? L"작은 흔적과 물자를 소중히 여기는 수집가"
                          : L"위협에 맞서 길을 여는 개척자";
    npc.pattern = npc.record.runningSeconds > npc.record.seconds * 0.25f
                      ? L"빠르게 움직이며 거리를 벌리는 습관"
                      : L"주변을 살피며 천천히 이동하는 습관";
    npc.emotion = npc.record.lowHealthSeconds > 8.0f ? L"위태로운 순간에도 버텨 낸 긴장과 의지"
                                                     : L"여행을 미처 끝내지 못한 아쉬움";
    npc.line = L"나는 " + npc.personality + L"의 삶을 이어받았어요.\n" + npc.pattern +
               L"이 남아 있고, " + npc.emotion + L"를 품고 있지요.\n\n" + L"이전 삶: 레벨 " +
               std::to_wstring(npc.level) + L", 무기 +" + std::to_wstring(npc.weaponRank) +
               L", 처치 " + std::to_wstring(npc.record.kills) + L", 습득 " +
               std::to_wstring(npc.record.pickups) + L"회.\n" + L"여행 " +
               std::to_wstring(static_cast<int>(npc.record.seconds)) + L"초, 이동 " +
               std::to_wstring(static_cast<int>(npc.record.distance)) +
               L"타일. 당신의 다음 길은 어떨까요?";
    m_Player->SetVisible(false);
    m_Scene.ClearChildren(m_ProjectileRoot);
    m_Dialog = 0;
    m_ObjectMessage.clear();
    m_ObjectTitle.clear();
    m_SaveRequested = true;
}

void World::StartNextLife()
{
    if (m_Story.failed)
    {
        LoadGame(true);
        return;
    }
    if (!m_Player->progress.dead)
    {
        return;
    }

    const Position2D deathSite = m_Player->WorldPosition();
    const int previousGeneration = m_Session.generation;
    ++m_Session.generation;
    m_Player->progress.level = 1;
    m_Player->progress.experience = 0;
    m_Player->progress.weaponRank = 0;
    m_Player->progress.health = m_Player->progress.MaxHealth();
    m_Player->progress.life = LifeRecord{};
    m_Player->progress.dead = false;
    m_Player->SetVisible(true);
    m_Scene.ClearChildren(m_ProjectileRoot);
    m_Navigation.costs.clear();
    m_Player->progress.shootTimer = 0.0f;
    m_Level.spawnTimer = 2.0f;
    m_Player->progress.invulnerability = 2.0f;
    m_Navigation.timer = 0.0f;
    m_Herbs = 0;
    m_Coins = 20;
    m_Fragments = 0;
    m_Paused = false;
    m_Story.relationships = 0;
    m_Player->SetWorldPosition(0, 2.5);
    m_CameraX = 0;
    m_CameraY = 2.5;
    std::wostringstream notice;
    notice << L"새로운 삶이 시작되었습니다.\n제" << previousGeneration
           << L"대 삶의 전승자 위치 · X " << std::fixed << std::setprecision(1) << deathSite.x
           << L" / Y " << deathSite.y;
    Notify(notice.str());
    m_SaveRequested = true;
}

void World::PrepareCombat(float dt)
{

    m_Session.noticeTimer = (std::max)(0.0f, m_Session.noticeTimer - dt);
    m_Player->progress.invulnerability = (std::max)(0.0f, m_Player->progress.invulnerability - dt);
    m_Player->progress.shootTimer = (std::max)(0.0f, m_Player->progress.shootTimer - dt);
    m_Navigation.timer -= dt;
    if (m_Navigation.timer <= 0.0f)
    {
        BuildFlow();
        m_Navigation.timer = 0.35f;
    }

    SpawnEnemies(dt);
    if (m_Story.quest >= 31 && m_Story.quest <= 32 && m_Player->progress.shootTimer <= 0)
    {
        const double dx = LevelOne::ArcadionX - m_Player->X();
        const double dy = LevelOne::ArcadionY - m_Player->Y();
        const double distance = std::hypot(dx, dy);
        if (distance > 0.01 && distance <= m_Player->progress.AttackRange() &&
            ClearShot(m_Player->X(), m_Player->Y(), LevelOne::ArcadionX, LevelOne::ArcadionY))
        {
            auto& shot = m_Scene.Spawn<Projectile>(m_ProjectileRoot, *this);
            shot.SetWorldPosition(m_Player->X(), m_Player->Y());
            shot.dx = dx / distance;
            shot.dy = dy / distance;
            shot.damage = m_Player->progress.Damage();
            shot.remaining = m_Player->progress.AttackRange();
            m_Player->progress.shootTimer = m_Player->progress.Cooldown();
            ++m_Player->progress.life.shots;
        }
    }
    const bool safe = LevelOne::IsSafe(m_Player->X(), m_Player->Y());
    if (safe)
    {
        const float healing =
            (std::min)(m_Player->progress.MaxHealth() - m_Player->progress.health, dt * 6.0f);
        m_Player->progress.health += healing;
        m_Player->progress.life.healing += healing;
    }

    if (!safe && m_Player->progress.shootTimer <= 0.0f && !m_Level.cleared)
    {
        const Enemy* target = nullptr;
        double nearest = m_Player->progress.AttackRange();
        for (auto* actor : m_Scene.FindAll<Enemy>())
        {
            const auto& enemy = *actor;
            const double distance =
                std::hypot(enemy.X() - m_Player->X(), enemy.Y() - m_Player->Y());
            if (enemy.health > 0.0f && distance <= nearest &&
                ClearShot(m_Player->X(), m_Player->Y(), enemy.X(), enemy.Y()))
            {
                target = &enemy;
                nearest = distance;
            }
        }

        if (target && nearest > 0.001)
        {
            auto& shot = m_Scene.Spawn<Projectile>(m_ProjectileRoot, *this);
            shot.SetWorldPosition(m_Player->X(), m_Player->Y());
            shot.dx = (target->X() - m_Player->X()) / nearest;
            shot.dy = (target->Y() - m_Player->Y()) / nearest;
            shot.damage = m_Player->progress.Damage();
            shot.remaining = m_Player->progress.AttackRange();

            m_Player->progress.shootTimer = m_Player->progress.Cooldown();
            ++m_Player->progress.life.shots;
        }
    }
}

std::wstring World::TutorialGoal() const
{
    if (m_Level.cleared)
    {
        return L"레벨 1 완료 · 남은 아이템을 모으고 세계를 탐험하세요.";
    }
    if (m_Player->progress.life.pickups < 3)
    {
        return L"1. 아이템에 접근해 자동 습득 익히기 (" +
               std::to_wstring(m_Player->progress.life.pickups) + L"/3)";
    }
    if (m_Player->progress.level < 3)
    {
        return L"2. 마을 밖에서 자동 전투 · 영혼석을 모아 레벨 3 달성";
    }
    if (m_Player->progress.life.kills < BossKills || m_Player->progress.weaponRank < 1)
    {
        return L"3. 무기 강화 +1 · 적 처치 " + std::to_wstring(m_Player->progress.life.kills) +
               L"/12";
    }
    for (auto* actor : m_Scene.FindAll<Enemy>())
    {
        const auto& enemy = *actor;
        if (enemy.boss && enemy.health > 0.0f)
        {
            return L"4. 잿빛 수호자 처치 · " +
                   std::to_wstring(static_cast<int>(
                       std::hypot(enemy.X() - m_Player->X(), enemy.Y() - m_Player->Y()))) +
                   L"타일\nX " + std::to_wstring(static_cast<int>(enemy.X())) + L" / Y " +
                   std::to_wstring(static_cast<int>(enemy.Y()));
        }
    }
    return L"4. X 32 / Y 0 공터의 보스 처치";
}

void World::DrawCombatGround(Renderer& r)
{
    auto circle = [&](double x, double y, double radius, Color color)
    {
        const Point center = Project(x, y);
        const float margin = static_cast<float>(radius * 46 * m_Zoom);
        if (center.x < -margin || center.x > m_Width + margin || center.y < -margin ||
            center.y > m_Height + margin)
        {
            return;
        }
        for (int i = 0; i < 64; ++i)
        {
            const double a = i * 6.283185307 / 64;
            const double b = (i + 1) * 6.283185307 / 64;
            r.Line(Project(x + std::cos(a) * radius, y + std::sin(a) * radius),
                   Project(x + std::cos(b) * radius, y + std::sin(b) * radius),
                   1.5f * m_Zoom,
                   color);
        }
    };

    const auto& boundary = LevelOne::ErdinBoundary;
    auto previous = boundary[sizeof(boundary) / sizeof(boundary[0]) - 1];
    for (const auto vertex : boundary)
    {
        r.Line(Project(previous.x, previous.y),
               Project(vertex.x, vertex.y),
               1.5f * m_Zoom,
               {0.91f, 0.74f, 0.41f, 0.55f});
        previous = vertex;
    }
    circle(LevelOne::GardenX,
           LevelOne::GardenY,
           LevelOne::GardenClearRadius,
           {0.91f, 0.74f, 0.41f, 0.55f});
    circle(BossX,
           BossY,
           4.5,
           m_Level.cleared ? Color{0.57f, 0.82f, 0.62f, 0.6f} : Color{0.64f, 0.40f, 0.44f, 0.5f});
    if (m_Session.showRange && !m_Player->progress.dead)
    {
        circle(m_Player->X(),
               m_Player->Y(),
               m_Player->progress.AttackRange(),
               {0.58f, 0.84f, 0.78f, 0.28f});
    }

    for (auto* actor : m_Scene.FindAll<Enemy>())
    {
        const auto& enemy = *actor;
        if (enemy.boss && enemy.windup > 0.0f)
        {
            const Point p = Project(enemy.X(), enemy.Y());
            r.Ellipse(p,
                      2.6f * 45.25f * m_Zoom,
                      2.6f * 22.63f * m_Zoom,
                      {0.95f, 0.22f, 0.10f, 0.16f + (1.0f - enemy.windup) * 0.22f});
        }
    }
}

void World::DrawCombatHUD(Renderer& r)
{
    if (m_Dialog != 0 || !m_ObjectMessage.empty() ||
        (m_ShowVillageLedger && !m_Player->progress.dead))
    {
        return;
    }
    const Color ink = {0.91f, 0.88f, 0.78f};
    const Color gold = {0.94f, 0.76f, 0.42f};
    const std::wstring goal = m_Story.quest >= 39 ? TutorialGoal() : std::wstring{};
    const float footer = goal.empty() ? 338.0f : 358.0f + r.TextLines(goal, 272) * 24.0f;
    r.Rect(20, 170, 302, footer - 154, {0.08f, 0.14f, 0.14f, 0.94f});
    r.Text(34, 193, L"여정 · 성장과 전투", gold, true);
    const std::wstring hp = L"체력 " +
                            std::to_wstring(static_cast<int>(m_Player->progress.health)) + L" / " +
                            std::to_wstring(static_cast<int>(m_Player->progress.MaxHealth()));
    r.Text(34, 216, hp, ink);
    r.Rect(34, 223, 272, 7, {0.21f, 0.25f, 0.22f});
    r.Rect(34,
           223,
           272 * m_Player->progress.health / m_Player->progress.MaxHealth(),
           7,
           {0.69f, 0.32f, 0.31f});
    const std::wstring experience =
        m_Player->progress.level == 20
            ? L"MAX"
            : std::to_wstring(m_Player->progress.experience) + L"/" +
                  std::to_wstring(m_Player->progress.ExperienceRequired());
    r.Text(34,
           252,
           L"Lv." + std::to_wstring(m_Player->progress.level) + L" · 무기 +" +
               std::to_wstring(m_Player->progress.weaponRank) + L" · XP " + experience,
           ink);
    r.Rect(34, 259, 272, 5, {0.21f, 0.25f, 0.22f});
    const float progress = m_Player->progress.level == 20
                               ? 1.0f
                               : static_cast<float>(m_Player->progress.experience) /
                                     m_Player->progress.ExperienceRequired();
    r.Rect(34, 259, 272 * progress, 5, {0.37f, 0.67f, 0.77f});
    std::wostringstream stats;
    stats << std::fixed << std::setprecision(2) << L"공격 "
          << static_cast<int>(m_Player->progress.Damage()) << L" · 발사 간격 "
          << m_Player->progress.Cooldown() << L"초";
    r.Text(34, 286, stats.str(), ink);
    std::wostringstream ranges;
    ranges << std::fixed << std::setprecision(1) << L"사거리 " << m_Player->progress.AttackRange()
           << L" · 흡수 " << m_Player->progress.MagnetRange() << L" · V 표시";
    r.Text(34, 310, ranges.str(), ink);
    if (!goal.empty())
    {
        r.Text(34, 338, goal, gold, false, 272);
    }
    r.Text(34,
           footer,
           LevelOne::IsSafe(m_Player->X(), m_Player->Y()) ? L"안전 구역 · 회복 중 · 공격 중지"
                                                          : L"야외 · 자동 조준 / 자동 발사",
           ink);

    if (m_Level.bossSpawned && !m_Level.cleared && !m_Player->progress.dead && m_Width >= 1100)
    {
        for (auto* actor : m_Scene.FindAll<Enemy>())
        {
            const auto& enemy = *actor;
            if (enemy.boss)
            {
                const float x = m_Width * 0.5f - 210;
                r.Rect(x, 20, 420, 76, {0.15f, 0.10f, 0.13f, 0.96f});
                r.Text(x + 15,
                       44,
                       L"잿빛 수호자 · " + std::to_wstring(static_cast<int>(enemy.health)) +
                           L" / 380",
                       gold,
                       true);
                r.Rect(x + 15, 56, 390, 9, {0.25f, 0.21f, 0.23f});
                r.Rect(x + 15,
                       56,
                       390 * (std::max)(0.0f, enemy.health / enemy.maxHealth),
                       9,
                       {0.80f, 0.28f, 0.27f});
                r.Text(x + 15, 85, L"붉은 범위가 보이면 벗어나세요!", ink);
            }
        }
    }

    if (m_Level.cleared && m_Width >= 1100)
    {
        const float x = m_Width * 0.5f - 210;
        r.Rect(x, 20, 420, 88, {0.10f, 0.18f, 0.16f, 0.96f});
        r.Text(x + 15, 48, L"레벨 1 완료 · 들판에 돌아온 온기", gold, true);
        r.Text(x + 15, 77, L"당신이 지킨 길로 누군가의 내일이 이어집니다.", ink);
    }

    if (m_Session.noticeTimer > 0.0f && m_Dialog == 0 && m_ObjectMessage.empty() &&
        !m_Player->progress.dead)
    {
        const float width = (std::min)(650.0f, m_Width - 40);
        const int lines = r.TextLines(m_Session.notice, width - 28);
        const float height = lines * 24.0f + 18;
        const float x = (m_Width - width) * 0.5f;
        const float y = m_Height - 122 - height;
        r.Rect(x, y, width, height, {0.10f, 0.17f, 0.16f, 0.96f});
        r.Text(x + 14, y + 24, m_Session.notice, gold, false, width - 28);
    }

    if (m_Player->progress.dead)
    {
        r.Rect(0, 0, m_Width, m_Height, {0.03f, 0.06f, 0.08f, 0.78f});
        const float width = (std::min)(640.0f, m_Width - 40);
        const std::wstring body =
            L"당신이 쓰러진 자리에 새로운 생명이 태어났습니다.\n성격과 이동 습관, 파밍과 전투의 "
            L"기록을 이어받았습니다.\n\nEnter · 새 캐릭터로 시작\n세계와 전승 NPC는 남고, "
            L"레벨·무기·소지품은 초기화됩니다.";
        const float height = 80 + r.TextLines(body, width - 36) * 24.0f;
        const float x = (m_Width - width) * 0.5f;
        const float y = (m_Height - height) * 0.5f;
        r.Rect(x, y, width, height, {0.10f, 0.16f, 0.17f, 1.0f});
        r.Text(x + 18, y + 32, L"하나의 죽음, 하나의 생명", gold, true);
        r.Text(x + 18, y + 66, body, ink, false, width - 36);
    }
}
