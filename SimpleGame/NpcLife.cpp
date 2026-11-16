#include "stdafx.h"
#include "World.h"
#include "NpcLife.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <queue>

namespace
{
    bool Contains(const std::wstring& text, const wchar_t* word)
    {
        return text.find(word) != std::wstring::npos;
    }

    bool ProducesGoods(NpcJob job)
    {
        return job == NpcJob::Artisan || job == NpcJob::FoodWorker || job == NpcJob::Farmer ||
               job == NpcJob::Woodworker || job == NpcJob::Miner || job == NpcJob::Hunter;
    }

    const wchar_t* WorkLabel(NpcJob job)
    {
        switch (job)
        {
        case NpcJob::Merchant:
            return L"물품 검수와 판매";
        case NpcJob::FoodWorker:
            return L"제분·조리·식품 생산";
        case NpcJob::Farmer:
            return L"밭과 가축 돌보기";
        case NpcJob::Woodworker:
            return L"목재 가공과 제작";
        case NpcJob::Miner:
            return L"석재·광물 채취와 손질";
        case NpcJob::Scholar:
            return L"기록 정리와 연구";
        case NpcJob::Guard:
            return L"성문과 마을 순찰";
        case NpcJob::Healer:
            return L"약초 준비와 주민 진료";
        case NpcJob::Courier:
            return L"주택에 문서 배달";
        case NpcJob::Bellkeeper:
            return L"종과 등불 관리";
        case NpcJob::Noble:
            return L"성도 업무와 주민 접견";
        case NpcJob::Hunter:
            return L"사냥과 사냥감 손질";
        default:
            return L"공방에서 직업 물품 제작";
        }
    }
} // namespace

void NpcLife::Configure(NPCActor& actor)
{
    const auto split = actor.name.find(L" / ");
    profession = split == std::wstring::npos ? actor.name : actor.name.substr(split + 3);
    const auto has = [&](const wchar_t* word)
    {
        return Contains(profession, word);
    };
    if (has(L"백작") || has(L"에드윈"))
    {
        job = NpcJob::Noble;
    }
    else if (has(L"배달"))
    {
        job = NpcJob::Courier;
    }
    else if (has(L"경비") || has(L"순찰") || has(L"시종"))
    {
        job = NpcJob::Guard;
    }
    else if (has(L"상인") || has(L"상단") || has(L"잡화") || has(L"보석상") || has(L"식료품상"))
    {
        job = NpcJob::Merchant;
    }
    else if (has(L"치유") || has(L"약제") || has(L"약초"))
    {
        job = NpcJob::Healer;
    }
    else if (has(L"종지기"))
    {
        job = NpcJob::Bellkeeper;
    }
    else if (has(L"연구") || has(L"기록") || has(L"사서") || has(L"필경"))
    {
        job = NpcJob::Scholar;
    }
    else if (has(L"사냥"))
    {
        job = NpcJob::Hunter;
    }
    else if (has(L"농부") || has(L"재배") || has(L"양봉") || has(L"양치기") || has(L"조경"))
    {
        job = NpcJob::Farmer;
    }
    else if (has(L"나무꾼") || has(L"목수") || has(L"목공") || has(L"바구니") || has(L"수레"))
    {
        job = NpcJob::Woodworker;
    }
    else if (has(L"광부") || has(L"석공"))
    {
        job = NpcJob::Miner;
    }
    else if (has(L"제빵") || has(L"빵집") || has(L"제분") || has(L"양조") || has(L"식당") ||
             has(L"여관"))
    {
        job = NpcJob::FoodWorker;
    }
    else
    {
        job = NpcJob::Artisan;
    }
    state = {};
    state.key = actor.appearanceId;
    state.x = actor.X();
    state.y = actor.Y();
    state.activity = actor.homeNumber % 5;
    state.coins = job == NpcJob::Merchant ? 36 : 12;
    state.goods = job == NpcJob::Merchant ? 6 : 0;
    m_Route.clear();
    m_Retry = static_cast<float>(actor.Id() % 24) * 0.12f;
    m_HasDestination = false;
    activity = L"새 하루 준비";
}

void NpcLife::SelectDestination(NPCActor& actor, World& world)
{
    const bool capital = actor.villageId == "valtern";
    const double cx = capital ? LevelOne::CapitalX : 0;
    const double cy = capital ? LevelOne::CapitalY : 0;
    const Position2D home =
        actor.homeNumber
            ? Position2D{actor.residence.x + 0.5, actor.residence.y + 1.8}
            : Position2D{cx + (actor.appearanceId == "valtern_04" ? 1.4 : -1.4), cy - 6};
    // Offsets spread visitors across walkable public space instead of stacking everyone at one dot.
    const double offset = (actor.homeNumber % 3 - 1) * 0.65;
    const Position2D market{capital ? cx + offset : LevelOne::MarketX + offset,
                            capital ? cy + 0.5 : LevelOne::MarketY + (actor.homeNumber % 2) * 0.6};
    destination = home;
    const auto phase = static_cast<NpcActivity>(state.activity);
    if (phase == NpcActivity::Home)
    {
        destinationName = actor.residenceName;
        activity = L"집에서 휴식";
    }
    else if (phase == NpcActivity::Market)
    {
        destination = market;
        destinationName = capital ? L"발테른 교역 광장" : L"에르딘 시장";
        activity = L"생산품 판매·생활 물품 구매";
    }
    else if (phase == NpcActivity::Social)
    {
        destination = capital ? Position2D{cx, cy + 6} : Position2D{0, 5};
        destinationName = L"마을 광장";
        activity = L"이웃과 교류하며 쉬기";
    }
    else if (phase == NpcActivity::Supply)
    {
        destination = market;
        destinationName = capital ? L"발테른 교역 광장" : L"에르딘 시장";
        activity = L"직업 재료와 물품 조달";
        if (job == NpcJob::Woodworker || job == NpcJob::Hunter || job == NpcJob::Healer)
        {
            destination = capital ? Position2D{cx - 22, cy} : Position2D{0, -20};
            destinationName = capital ? L"서문 물자 집결지" : L"숲길 자원 집결지";
        }
        else if (job == NpcJob::Miner)
        {
            destination = capital ? Position2D{cx + 22, cy} : Position2D{-20, 0};
            destinationName = L"석재 집결지";
        }
    }
    else
    {
        activity = profession + L" · " + WorkLabel(job);
        destinationName = profession + L" 일터";
        switch (job)
        {
        case NpcJob::Merchant:
            destination = market;
            break;
        case NpcJob::Farmer:
            destination = capital ? Position2D{cx + offset, cy + 16}
                                  : Position2D{LevelOne::GardenX + offset, LevelOne::GardenY};
            break;
        case NpcJob::Hunter:
            destination = {LevelOne::HuntingX, 0};
            break;
        case NpcJob::Miner:
            destination = capital ? Position2D{cx + 21, cy - 17} : Position2D{-20, -1};
            break;
        case NpcJob::Scholar:
            destination = capital ? Position2D{cx - 6, cy + 6} : Position2D{-3, 4};
            break;
        case NpcJob::Guard:
        {
            const double radius = capital ? 22 : 20;
            const Position2D posts[] = {
                {cx - radius, cy}, {cx, cy + radius}, {cx + radius, cy}, {cx, cy - radius}};
            destination = posts[state.cycles % 4];
            destinationName = L"성문·마을 경계 순찰 지점";
            break;
        }
        case NpcJob::Courier:
        {
            std::vector<const NPCActor*> recipients;
            for (const auto* other : world.m_Scene.FindAll<NPCActor>())
            {
                if (other != &actor && other->IsVisible() && other->residenceId &&
                    other->villageId == actor.villageId &&
                    other->homeNumber)
                {
                    recipients.push_back(other);
                }
            }
            if (!recipients.empty())
            {
                const auto* recipient = recipients[state.cycles % recipients.size()];
                destination = {recipient->residence.x + 0.5, recipient->residence.y + 1.8};
                destinationName = recipient->residenceName + L" 문서 배달";
            }
            break;
        }
        case NpcJob::Bellkeeper:
            destination = capital ? Position2D{cx - 7, cy + 16} : Position2D{-8, 4};
            break;
        case NpcJob::Noble:
            destination = {cx + offset, cy - 4};
            break;
        default:
            break; // The resident's home frontage is also their local workshop/service counter.
        }
    }
    m_HasDestination = true;
    m_HasArrival = false;
    m_Route.clear();
    m_Stuck = 0;
    RenderProfiler::Event(
        "npc_schedule key=" + state.key + " phase=" + std::to_string(state.activity) +
        " goal_x=" + std::to_string(destination.x) + " goal_y=" + std::to_string(destination.y));
}

bool NpcLife::Travel(NPCActor& actor, World& world, float dt)
{
    if (std::hypot(actor.X() - destination.x, actor.Y() - destination.y) <= 0.2)
    {
        m_Route.clear();
        m_Arrival = destination;
        m_HasArrival = true;
        return true;
    }
    if (m_HasArrival && m_Route.empty() &&
        std::hypot(actor.X() - m_Arrival.x, actor.Y() - m_Arrival.y) <= 0.2)
    {
        return true;
    }
    m_Retry -= dt;
    if (m_Route.empty() && m_Retry <= 0)
    {
        const auto started = std::chrono::steady_clock::now();
        using Cell = std::pair<int, int>;
        const int centerX = actor.villageId == "valtern" ? static_cast<int>(LevelOne::CapitalX) : 0;
        const int centerY = actor.villageId == "valtern" ? static_cast<int>(LevelOne::CapitalY) : 0;
        const int extent = actor.villageId == "valtern" ? 24 : LevelOne::CitizenNavigationExtent;
        const auto inside = [&](Cell cell)
        {
            return std::abs(cell.first - centerX) <= extent &&
                   std::abs(cell.second - centerY) <= extent;
        };
        const auto clear = [&](Position2D a, Position2D b)
        {
            const int steps =
                (std::max)(1, static_cast<int>(std::ceil(std::hypot(b.x - a.x, b.y - a.y) / 0.15)));
            for (int i = 1; i <= steps; ++i)
            {
                const double t = static_cast<double>(i) / steps;
                if (!world.Walkable(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t))
                {
                    return false;
                }
            }
            return true;
        };
        const Cell rounded{static_cast<int>(std::round(actor.X())),
                           static_cast<int>(std::round(actor.Y()))};
        Cell start = rounded;
        bool foundStart = false;
        double closest = (std::numeric_limits<double>::max)();
        for (int x = -2; x <= 2; ++x)
        {
            for (int y = -2; y <= 2; ++y)
            {
                const Cell cell{rounded.first + x, rounded.second + y};
                const double distance = std::hypot(cell.first - actor.X(), cell.second - actor.Y());
                if (inside(cell) && distance < closest && world.Walkable(cell.first, cell.second) &&
                    clear(actor.WorldPosition(),
                          {static_cast<double>(cell.first), static_cast<double>(cell.second)}))
                {
                    start = cell;
                    closest = distance;
                    foundStart = true;
                }
            }
        }
        const int side = extent * 2 + 1;
        const auto index = [&](Cell cell)
        {
            return (cell.second - centerY + extent) * side + cell.first - centerX + extent;
        };
        const Cell unvisited{centerX - extent - 1, centerY};
        std::vector<Cell> previous(side * side, unvisited);
        // Cache cell-center collision checks for this search. Midpoints still check each edge.
        std::vector<signed char> walkable(side * side, -1);
        std::queue<Cell> open;
        size_t visited = 0;
        if (foundStart)
        {
            open.push(start);
            previous[index(start)] = start;
            ++visited;
        }
        Cell goal = start;
        double best = (std::numeric_limits<double>::max)();
        while (!open.empty())
        {
            const Cell cell = open.front();
            open.pop();
            const double distance =
                std::hypot(cell.first - destination.x, cell.second - destination.y);
            if (distance < best)
            {
                best = distance;
                goal = cell;
            }
            if (best < 0.55)
            {
                break;
            }
            for (const Cell step : {Cell{1, 0}, Cell{-1, 0}, Cell{0, 1}, Cell{0, -1}})
            {
                const Cell next{cell.first + step.first, cell.second + step.second};
                if (!inside(next))
                {
                    continue;
                }
                const int nextIndex = index(next);
                if (previous[nextIndex] != unvisited)
                {
                    continue;
                }
                auto& isWalkable = walkable[nextIndex];
                if (isWalkable < 0)
                {
                    isWalkable = world.Walkable(next.first, next.second);
                }
                if (!isWalkable || !world.Walkable((cell.first + next.first) * 0.5,
                                                   (cell.second + next.second) * 0.5))
                {
                    continue;
                }
                previous[nextIndex] = cell;
                ++visited;
                open.push(next);
            }
        }
        if (foundStart && best <= 2.0)
        {
            m_HasArrival = true;
            m_Arrival = {static_cast<double>(goal.first), static_cast<double>(goal.second)};
            if (world.Walkable(destination.x, destination.y) && clear(m_Arrival, destination))
            {
                m_Arrival = destination;
            }
            m_Route.push_back(m_Arrival);
            for (Cell cell = goal; cell != start; cell = previous[index(cell)])
            {
                m_Route.push_back(
                    {static_cast<double>(cell.first), static_cast<double>(cell.second)});
            }
            m_Route.push_back(
                {static_cast<double>(start.first), static_cast<double>(start.second)});
        }
        m_Retry = 5;
        const double ms =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started)
                .count();
        RenderProfiler::Event(
            "npc_path key=" + state.key + " visited=" + std::to_string(visited) +
            " waypoints=" + std::to_string(m_Route.size()) + " cpu_ms=" + std::to_string(ms));
    }
    while (!m_Route.empty())
    {
        const Position2D next = m_Route.back();
        const double distance = std::hypot(next.x - actor.X(), next.y - actor.Y());
        if (distance <= 0.06)
        {
            m_Route.pop_back();
            continue;
        }
        const auto before = actor.WorldPosition();
        const double step = (std::min)(distance, dt * 1.5);
        world.MoveUnit(
            actor, (next.x - before.x) / distance * step, (next.y - before.y) / distance * step);
        if (std::hypot(actor.X() - before.x, actor.Y() - before.y) < step * 0.1)
        {
            m_Stuck += dt;
        }
        else
        {
            m_Stuck = 0;
        }
        if (m_Stuck > 0.75f)
        {
            m_Route.clear();
            m_HasArrival = false;
            m_Retry = 0.5f;
            m_Stuck = 0;
        }
        return false;
    }
    return m_HasArrival &&
           (std::hypot(actor.X() - destination.x, actor.Y() - destination.y) <= 0.2 ||
            (std::hypot(actor.X() - m_Arrival.x, actor.Y() - m_Arrival.y) <= 0.2 &&
             std::hypot(m_Arrival.x - destination.x, m_Arrival.y - destination.y) <= 2.0));
}

bool NpcLife::Trade(NPCActor& actor, World& world)
{
    const bool supplies = state.activity == static_cast<int>(NpcActivity::Supply);
    int& treasury =
        actor.villageId == "valtern" ? world.m_CapitalTreasury : world.m_Village.treasury;
    for (auto* other : world.m_Scene.FindAll<NPCActor>())
    {
        auto& vendor = other->life;
        if (other == &actor || !other->IsVisible() || other->villageId != actor.villageId ||
            !vendor.enabled || vendor.job != NpcJob::Merchant || vendor.traveling ||
            std::hypot(actor.X() - other->X(), actor.Y() - other->Y()) > 2.5)
        {
            continue;
        }
        bool sold = false;
        if (supplies && ProducesGoods(job) && state.materials < 2 && state.coins >= 3 &&
            vendor.state.goods > 0 && vendor.state.coins <= 999998 && treasury < 100000000)
        {
            state.coins -= 3;
            vendor.state.coins += 2;
            ++treasury;
            --vendor.state.goods;
            state.materials = (std::min)(8, state.materials + 2);
        }
        else if (!supplies && state.goods > 0 && vendor.state.goods < 24 &&
                 vendor.state.coins >= 2 && state.coins <= 999998)
        {
            --state.goods;
            ++vendor.state.goods;
            state.coins += 2;
            vendor.state.coins -= 2;
            sold = true;
        }
        else if (!supplies && state.goods == 0 && (state.energy < 85 || state.health < 95) &&
                 state.coins >= 3 && vendor.state.goods > 0 && vendor.state.coins <= 999998 &&
                 treasury < 100000000)
        {
            state.coins -= 3;
            vendor.state.coins += 2;
            ++treasury;
            --vendor.state.goods;
            state.energy = (std::min)(100.0f, state.energy + 12);
            state.health = (std::min)(100.0f, state.health + 4);
        }
        else
        {
            continue;
        }
        state.trades = (std::min)(1000000, state.trades + 1);
        vendor.state.trades = (std::min)(1000000, vendor.state.trades + 1);
        if (actor.villageId == "erdin")
        {
            ++world.m_Village.trades;
        }
        RenderProfiler::Event("npc_trade customer=" + state.key + " merchant=" + vendor.state.key +
                              " sold=" + std::to_string(sold) +
                              " units=1 treasury=" + std::to_string(treasury));
        return true;
    }
    return false;
}

void NpcLife::Complete(NPCActor& actor, World& world)
{
    const auto phase = static_cast<NpcActivity>(state.activity);
    if (phase == NpcActivity::Supply && (job == NpcJob::Woodworker || job == NpcJob::Miner))
    {
        state.materials = (std::min)(8, state.materials + 2);
    }
    if (phase == NpcActivity::Work)
    {
        if (ProducesGoods(job))
        {
            bool resource = state.materials > 0 && state.goods < 12;
            if (job == NpcJob::Hunter)
            {
                resource = world.m_Village.prey > 0 && state.goods < 12;
                if (resource)
                {
                    --world.m_Village.prey;
                }
            }
            if (resource)
            {
                if (job != NpcJob::Hunter)
                {
                    --state.materials;
                }
                state.goods = (std::min)(12, state.goods + 2);
            }
        }
        else
        {
            int& treasury =
                actor.villageId == "valtern" ? world.m_CapitalTreasury : world.m_Village.treasury;
            if (treasury >= 2 && state.coins <= 999998)
            {
                treasury -= 2;
                state.coins += 2;
            }
            state.insight = (std::min)(1000000, state.insight + 1);
            if (job == NpcJob::Healer)
            {
                for (auto* patient : world.m_Scene.FindAll<NPCActor>())
                {
                    if (patient != &actor && patient->IsVisible() && patient->life.enabled &&
                        patient->villageId == actor.villageId &&
                        std::hypot(patient->X() - actor.X(), patient->Y() - actor.Y()) < 4)
                    {
                        patient->life.state.health =
                            (std::min)(100.0f, patient->life.state.health + 8);
                    }
                }
            }
        }
        state.energy = (std::max)(0.0f, state.energy - 10);
        state.health = (std::max)(1.0f, state.health - 1);
        RenderProfiler::Event(
            "npc_work key=" + state.key + " job=" + std::to_string(static_cast<int>(job)) +
            " goods=" + std::to_string(state.goods) + " coins=" + std::to_string(state.coins));
    }
    else if (phase == NpcActivity::Social)
    {
        state.insight = (std::min)(1000000, state.insight + 1);
    }
    if (phase == NpcActivity::Home)
    {
        state.cycles = (std::min)(1000000, state.cycles + 1);
    }
    state.activity = (state.activity + 1) % 5;
    state.progress = 0;
    m_HasDestination = false;
    m_HasArrival = false;
    m_TradeTimer = 0;
    m_Retry = 0;
}

void NpcLife::Update(NPCActor& actor, World& world, float dt)
{
    if (!enabled || state.health <= 0 || dt <= 0)
    {
        return;
    }
    if (state.energy < 20 && state.activity != static_cast<int>(NpcActivity::Home))
    {
        state.activity = static_cast<int>(NpcActivity::Home);
        state.progress = 0;
        m_HasDestination = m_HasArrival = false;
        m_Retry = 0;
    }
    if (!m_HasDestination)
    {
        SelectDestination(actor, world);
    }
    if (world.m_Dialog == actor.Id())
    {
        traveling = false;
        return;
    }
    const auto before = actor.WorldPosition();
    const bool arrived = Travel(actor, world, dt);
    traveling = std::hypot(actor.X() - before.x, actor.Y() - before.y) > 0.00001;
    if (traveling)
    {
        state.energy = (std::max)(0.0f, state.energy - dt * 0.07f);
    }
    if (arrived)
    {
        state.progress += dt;
        const auto phase = static_cast<NpcActivity>(state.activity);
        if (phase == NpcActivity::Home)
        {
            state.energy = (std::min)(100.0f, state.energy + dt * 4);
            state.health = (std::min)(100.0f, state.health + dt * 2);
        }
        else if (phase == NpcActivity::Market || phase == NpcActivity::Supply ||
                 (phase == NpcActivity::Work && job == NpcJob::Merchant))
        {
            m_TradeTimer -= dt;
            if (m_TradeTimer <= 0 && job != NpcJob::Merchant)
            {
                Trade(actor, world);
                m_TradeTimer = 2;
            }
        }
        const float durations[] = {6, 18, 18, 8, 15};
        const float duration = durations[state.activity] + static_cast<float>(actor.homeNumber % 5);
        if (state.progress >= duration)
        {
            Complete(actor, world);
        }
    }
    state.x = actor.X();
    state.y = actor.Y();
}

void NpcLife::Restore(NPCActor& actor, const NpcLifeState& saved)
{
    state = saved;
    actor.SetVisible(state.health > 0);
    actor.SetWorldPosition(state.x, state.y);
    actor.visualAnimation.Play("Idle");
    m_Route.clear();
    m_HasDestination = false;
    m_HasArrival = false;
    m_Retry = static_cast<float>(actor.Id() % 24) * 0.12f;
    m_Stuck = m_TradeTimer = 0;
}
