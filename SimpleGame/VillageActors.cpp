#include "stdafx.h"
#include "World.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <queue>

namespace
{
    const Position2D Sites[] = {{LevelOne::MarketX, LevelOne::MarketY},
                                {LevelOne::HuntingX, 0},
                                {LevelOne::GardenX, LevelOne::GardenY},
                                {LevelOne::ForestBoundaryX, LevelOne::ForestBoundaryY},
                                {-8, 4}};
    const wchar_t* SiteNames[] = {
        L"에르딘 시장", L"회색고개 사냥터", L"마을 텃밭", L"에델 숲 경계", L"에르딘 종탑"};
    const wchar_t* Names[] = {L"가렌 로우 / 사냥꾼",
                              L"마라 / 상인",
                              L"이보 / 재배자",
                              L"엘리안 / 기록 연구자",
                              L"네리 / 사냥꾼"};
    const wchar_t* Goals[] = {L"자산 모으기", L"건강한 삶", L"깨달음 얻기"};
    const wchar_t* Actions[] = {
        L"일터로 / 작업", L"시장으로 / 거래", L"광장에서 휴식", L"종탑에서 성찰"};
    const Color Coats[] = {{0.45f, 0.32f, 0.20f},
                           {0.65f, 0.39f, 0.23f},
                           {0.34f, 0.56f, 0.31f},
                           {0.45f, 0.43f, 0.65f},
                           {0.35f, 0.47f, 0.60f}};
} // namespace

CitizenActor::CitizenActor(World& world, int slot)
    : NPCActor(world, slot - 2.0, 1, Coats[slot], Names[slot], L"")
{
    state.slot = slot;
    state.profession = slot == 4 ? 0 : slot;
    state.goal = slot == 3 ? 2 : (slot == 2 || slot == 4 ? 1 : 0);
    state.x = X();
    state.y = Y();
    tickEnabled =
        false; // World ticks residents once, including while reading and after player death.
    RefreshDialogue();
}

void CitizenActor::RestoreState(const CitizenState& saved)
{
    state = saved;
    SetWorldPosition(saved.x, saved.y);
    m_Route.clear();
    m_Target = {999, 999};
    m_Repath = 0;
    RefreshDialogue();
}

void CitizenActor::TakeDamage(float amount)
{
    state.health = (std::max)(1.0f, state.health - amount);
    RefreshDialogue();
}

void CitizenActor::ChangeAction(CitizenAction action)
{
    if (state.action == static_cast<int>(action))
    {
        return;
    }
    RenderProfiler::Event(
        "citizen slot=" + std::to_string(state.slot) + " action=" + std::to_string(state.action) +
        "->" + std::to_string(static_cast<int>(action)) +
        " health=" + std::to_string(state.health) + " coins=" + std::to_string(state.coins) +
        " goods=" + std::to_string(state.goods) + " insight=" + std::to_string(state.insight));
    state.action = static_cast<int>(action);
    state.work = 0;
    m_Route.clear();
    m_Repath = 0;
}

bool CitizenActor::Travel(Position2D destination, float dt)
{
    if (std::hypot(X() - destination.x, Y() - destination.y) < 0.25)
    {
        return true;
    }
    m_Repath -= dt;
    if (m_Target.x != destination.x || m_Target.y != destination.y)
    {
        m_Target = destination;
        m_Route.clear();
        m_Repath = 0;
    }
    if (m_Route.empty() && m_Repath <= 0)
    {
        // Bounded cardinal BFS; shared terrain/colliders, never the player's flow field.
        using Cell = std::pair<int, int>;
        const Cell start{static_cast<int>(std::round(X())), static_cast<int>(std::round(Y()))};
        const Cell goal{static_cast<int>(std::round(destination.x)),
                        static_cast<int>(std::round(destination.y))};
        std::queue<Cell> open;
        std::map<Cell, Cell> previous;
        open.push(start);
        previous[start] = start;
        while (!open.empty() && previous.count(goal) == 0 &&
               previous.size() < LevelOne::CitizenNavigationCellLimit)
        {
            const Cell cell = open.front();
            open.pop();
            for (const Cell step : {Cell{1, 0}, Cell{-1, 0}, Cell{0, 1}, Cell{0, -1}})
            {
                const Cell next{cell.first + step.first, cell.second + step.second};
                if (std::abs(next.first) > LevelOne::CitizenNavigationExtent ||
                    std::abs(next.second) > LevelOne::CitizenNavigationExtent ||
                    previous.count(next) || !m_World.Walkable(next.first, next.second))
                {
                    continue;
                }
                previous[next] = cell;
                open.push(next);
            }
        }
        if (previous.count(goal))
        {
            // The grid endpoint is only a waypoint: retain the exact fractional destination.
            m_Route.push_back(destination);
            for (Cell cell = goal; cell != start; cell = previous[cell])
            {
                m_Route.push_back(
                    {static_cast<double>(cell.first), static_cast<double>(cell.second)});
            }
        }
        else
        {
            RenderProfiler::Event("citizen path_failed slot=" + std::to_string(state.slot));
        }
        m_Repath = 3;
        RenderProfiler::Event("citizen path slot=" + std::to_string(state.slot) +
                              " visited=" + std::to_string(previous.size()) +
                              " waypoints=" + std::to_string(m_Route.size()));
    }
    while (!m_Route.empty())
    {
        const auto next = m_Route.back();
        const double dx = next.x - X();
        const double dy = next.y - Y();
        const double distance = std::hypot(dx, dy);
        if (distance < 0.12)
        {
            m_Route.pop_back();
        }
        else
        {
            const double step = (std::min)(distance, dt * 1.5);
            const double oldX = X();
            const double oldY = Y();
            m_World.MoveUnit(*this, dx / distance * step, dy / distance * step);
            if (std::hypot(X() - oldX, Y() - oldY) < 0.00001 && m_Repath <= 0)
            {
                m_Route.clear();
            }
            break;
        }
    }
    return false;
}

void CitizenActor::Update(float dt)
{
    if (state.slot == 0 && m_World.m_Story.quest >= 12)
    {
        UpdateVisual(dt);
        return;
    }
    auto& village = m_World.m_Village;
    const auto job = static_cast<Profession>(state.profession);
    if (state.health < 35 && state.action != static_cast<int>(CitizenAction::Rest))
    {
        ChangeAction(CitizenAction::Rest);
    }
    const auto action = static_cast<CitizenAction>(state.action);
    Position2D destination = Sites[0];
    if (action == CitizenAction::Work)
    {
        destination = Sites[job == Profession::Hunter     ? 1
                            : job == Profession::Gardener ? 2
                            : job == Profession::Scholar  ? 3
                                                          : 0];
    }
    else if (action == CitizenAction::Rest)
    {
        destination = residenceId ? Position2D{residence.x, residence.y + 2.0} : Position2D{1, 2};
    }
    else if (action == CitizenAction::Reflect)
    {
        destination = Sites[4];
    }
    // Conversation holds only this resident's movement; needs and work of others continue.
    if (m_World.m_Dialog != Id() && Travel(destination, dt))
    {
        state.work += dt;
        if (action == CitizenAction::Rest)
        {
            state.health = (std::min)(state.maxHealth, state.health + dt * 4);
            if (state.health >= state.maxHealth)
            {
                if (state.goal == static_cast<int>(CitizenGoal::Vitality) && village.food > 0 &&
                    state.coins >= 2 && state.maxHealth < 200)
                {
                    --village.food;
                    state.coins -= 2;
                    village.treasury += 2;
                    state.maxHealth = (std::min)(200.0f, state.maxHealth + 2);
                    state.health = state.maxHealth;
                    ++village.trades;
                }
                ChangeAction(CitizenAction::Work);
            }
        }
        else if (action == CitizenAction::Reflect && state.work >= 7)
        {
            state.insight = (std::min)(100000, state.insight + 1);
            ChangeAction(CitizenAction::Rest);
        }
        else if (action == CitizenAction::Market && state.work >= 2)
        {
            const int price = job == Profession::Hunter ? 4 : 3;
            int& stock = job == Profession::Hunter ? village.food : village.herbs;
            const int amount = (std::min)({state.goods, village.treasury / price, 100 - stock});
            if (amount > 0)
            {
                state.goods -= amount;
                state.coins += amount * price;
                village.treasury -= amount * price;
                stock += amount;
                ++village.trades;
                RenderProfiler::Event("village trade seller=" + std::to_string(state.slot) +
                                      " units=" + std::to_string(amount) +
                                      " price=" + std::to_string(price));
            }
            ChangeAction(state.goal == static_cast<int>(CitizenGoal::Wisdom)
                             ? CitizenAction::Reflect
                             : CitizenAction::Rest);
        }
        else if (action == CitizenAction::Work && state.work >= 4)
        {
            state.work = 0;
            if (job == Profession::Hunter)
            {
                if (village.prey > 0 && state.goods < 4)
                {
                    village.preyHealth -= 14;
                    state.health = (std::max)(1.0f, state.health - 8);
                    if (village.preyHealth <= 0)
                    {
                        --village.prey;
                        village.preyHealth = 40;
                        ++state.goods;
                        RenderProfiler::Event("village hunt slot=" + std::to_string(state.slot) +
                                              " prey=" + std::to_string(village.prey));
                    }
                }
                if (state.goods >= 2 || village.prey == 0)
                {
                    ChangeAction(state.goods > 0 ? CitizenAction::Market : CitizenAction::Reflect);
                }
            }
            else if (job == Profession::Gardener)
            {
                if (state.goods < 4)
                {
                    ++state.goods;
                }
                state.health = (std::max)(1.0f, state.health - 3);
                if (state.goods >= 3)
                {
                    ChangeAction(CitizenAction::Market);
                }
            }
            else if (job == Profession::Scholar)
            {
                state.insight = (std::min)(100000, state.insight + 1);
                state.health = (std::max)(1.0f, state.health - 5);
                if (state.insight % 3 == 0)
                {
                    ChangeAction(CitizenAction::Reflect);
                }
            }
            else
            {
                // Local meals: finite stock and money transfer, not invented income.
                for (auto* buyer : m_World.m_Scene.FindAll<CitizenActor>())
                {
                    if (buyer != this && buyer->state.coins >= 2 && village.food > 0 &&
                        buyer->state.health < buyer->state.maxHealth &&
                        std::hypot(buyer->X() - X(), buyer->Y() - Y()) < 3.5)
                    {
                        buyer->state.coins -= 2;
                        ++state.coins;
                        ++village.treasury;
                        --village.food;
                        buyer->state.health =
                            (std::min)(buyer->state.maxHealth, buyer->state.health + 12);
                        ++village.trades;
                        RenderProfiler::Event(
                            "village meal buyer=" + std::to_string(buyer->state.slot) + " price=2");
                    }
                }
                state.health = (std::max)(1.0f, state.health - 2);
                if (state.health < 70)
                {
                    ChangeAction(CitizenAction::Rest);
                }
            }
        }
    }
    state.x = X();
    state.y = Y();
    UpdateVisual(dt);
    if (m_World.m_Dialog == Id())
    {
        RefreshDialogue();
    }
}

void CitizenActor::RefreshDialogue()
{
    const wchar_t* thoughts[] = {L"숲에 들어갈 때는 돌아올 길부터 살펴야 해.",
                                 L"누군가 가져온 한 끼가 다른 이의 내일이 되지요.",
                                 L"오늘 심은 것은 내일의 누군가가 거두겠지요.",
                                 L"전승은 같은 사람의 부활일까요? 기록은 그렇지 않다고 말합니다.",
                                 L"이전 삶의 흔적이 있어도, 오늘의 선택은 자신의 것이겠지요."};
    line = std::wstring(m_FirstMeeting ? L"처음 뵙겠습니다. " : L"다시 오셨군요. ") +
           thoughts[state.slot] + L"\n목표: " + Goals[state.goal] + L" · " + Actions[state.action] +
           L"\n체력 " + std::to_wstring(static_cast<int>(state.health)) + L"/" +
           std::to_wstring(static_cast<int>(state.maxHealth)) + L" · 자산 " +
           std::to_wstring(state.coins) + L" · 물품 " + std::to_wstring(state.goods) +
           L" · 깨달음 " + std::to_wstring(state.insight);
    if (state.profession == static_cast<int>(Profession::Merchant))
    {
        line += L"\n시장 안에서 1 회복(5닢) · 2 약초 판매(3닢) · 3 축제 기부(10닢)";
    }
}

void CitizenActor::Interact()
{
    m_FirstMeeting = (m_World.m_Story.relationships & (1 << state.slot)) == 0;
    m_World.m_Story.relationships |= 1 << state.slot;
    if (m_World.m_Story.quest == 0)
    {
        m_World.m_Story.festivalTalkMask |= 1 << state.slot;
    }
    RefreshDialogue();
    NPCActor::Interact();
}

std::wstring CitizenActor::InteractionLabel() const
{
    return L"E " + name;
}

void CitizenActor::Draw(Renderer& renderer) const
{
    NPCActor::Draw(renderer);
    const auto p = m_World.Project(X(), Y(), 58);
    renderer.Rect(p.x - 18, p.y, 36, 4, {0.12f, 0.15f, 0.12f});
    renderer.Rect(p.x - 18, p.y, 36 * state.health / state.maxHealth, 4, {0.4f, 0.8f, 0.5f});
    if (std::hypot(X() - m_World.m_Player->X(), Y() - m_World.m_Player->Y()) < 4)
    {
        renderer.Text(p.x - 40, p.y - 10, Actions[state.action], {0.9f, 0.85f, 0.65f});
    }
}

VillageSiteActor::VillageSiteActor(World& world, int value) : WorldActor(world), site(value)
{
    SetLocalPosition(Sites[site].x, Sites[site].y);
    drawOrder = 1;
    occludesPlayer = false;
}

void VillageSiteActor::Update(float)
{
}

std::wstring VillageSiteActor::InteractionLabel() const
{
    return L"E " + std::wstring(SiteNames[site]);
}

void VillageSiteActor::Interact()
{
    if (site == 4 && m_World.m_Story.quest >= 3)
    {
        m_World.m_ObjectTitle = L"에르딘 종탑의 남은 벽";
        m_World.m_ObjectMessage = L"무너진 부분은 돌아오지 않습니다. 남겨진 벽 아래, 마을은 "
                                  L"사람들의 이름과 그날의 일을 기록합니다.";
        return;
    }
    m_World.m_ObjectTitle = SiteNames[site];
    const wchar_t* descriptions[] = {
        L"등불 수확제를 준비하는 시장. 주민들이 사냥과 재배로 마련한 물품을 나눕니다.\n1 회복 35 "
        L"(5닢 / 약초 1) · 2 내 약초 판매 (3닢) · 3 축제 기부 (10닢, 1회)",
        L"가렌과 사냥꾼들이 먹거리를 구하는 회색고개. 사냥감은 시간이 지나면 돌아옵니다. "
        L"사냥꾼들은 다치면 에르딘으로 돌아가 쉽니다.",
        L"이보가 밭고랑과 수로를 따라 마을의 약초와 채소를 재배합니다. 들판의 약초를 E로 채집해 "
        L"시장에서 팔아보세요.",
        L"에델 숲 너머에는 아르카디온의 성역과 백은의 숲이 있다고 합니다. 루메아는 인간의 말로 "
        L"답하지 않습니다. 신의 행방과 드래곤의 마지막은 아직 알 수 없습니다.",
        L"에르딘의 종탑 아래, 사람들은 등불 수확제를 준비합니다. 하나의 죽음은 새 생명으로 "
        L"이어지지만, 그 생명은 이전 사람과 같지 않습니다. 오늘의 삶을 기억해 주세요."};
    m_World.m_ObjectMessage = descriptions[site];
}

void VillageSiteActor::Draw(Renderer& r) const
{
    const Point p = m_World.Project(X(), Y());
    const float z = m_World.m_Zoom;
    if (site == 0 || site == 2 || site == 4)
    {
        // Facility geometry is split across depth-sorted child pieces.
    }
    else
    {
        if (!m_World.DrawEnvironment(
                r, "ENV_ROAD_Signpost", X(), Y(), 1.2f, 0.18f, 1.3f, 3.14159265f, true))
        {
            r.Line({p.x, p.y}, {p.x, p.y - 30 * z}, 4 * z, {0.4f, 0.3f, 0.18f});
            r.Rect(p.x - 20 * z, p.y - 32 * z, 40 * z, 14 * z, {0.48f, 0.36f, 0.22f});
        }
        if (site == 1)
        {
            for (int i = 0; i < m_World.m_Village.prey; ++i)
            {
                const Point animal = m_World.Project(X() + 1 + i * 0.7, Y() + 0.8);
                r.Ellipse(animal, 10 * z, 6 * z, {0.42f, 0.28f, 0.18f});
                r.Line({animal.x - 6 * z, animal.y},
                       {animal.x - 6 * z, animal.y + 9 * z},
                       2 * z,
                       {0.3f, 0.2f, 0.13f});
                r.Line({animal.x + 6 * z, animal.y},
                       {animal.x + 6 * z, animal.y + 9 * z},
                       2 * z,
                       {0.3f, 0.2f, 0.13f});
            }
        }
    }
    r.Text(p.x - 55 * z, p.y + 20 * z, SiteNames[site], {0.86f, 0.8f, 0.6f});
}
