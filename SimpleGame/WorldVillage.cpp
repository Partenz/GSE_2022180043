#include "stdafx.h"
#include "World.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <cmath>

void World::UpdateVillage(float dt)
{
    const auto start = std::chrono::steady_clock::now();
    m_Village.elapsed += dt;
    m_Village.regrowth += dt;
    if (m_Village.regrowth >= 20)
    {
        m_Village.regrowth -= 20;
        m_Village.prey = (std::min)(3, m_Village.prey + 1);
    }
    for (auto* citizen : m_Scene.FindAll<CitizenActor>())
    {
        citizen->Update(dt);
    }
    for (auto* npc : m_Scene.FindAll<NPCActor>())
    {
        if (npc->life.enabled)
        {
            npc->Update(dt);
        }
    }
    m_VillageLogTimer += dt;
    for (auto* legacy : m_Scene.FindAll<LegacyNPC>())
    {
        legacy->Update(dt);
    }
    const double ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    m_VillageCpuTotal += ms;
    m_VillageCpuMax = (std::max)(m_VillageCpuMax, ms);
    ++m_VillageUpdates;
    if (m_VillageLogTimer >= 10)
    {
        m_VillageLogTimer = 0;
        RenderProfiler::Event(
            "village sim_seconds=" + std::to_string(m_Village.elapsed) +
            " update_avg_ms=" + std::to_string(m_VillageCpuTotal / m_VillageUpdates) +
            " update_max_ms=" + std::to_string(m_VillageCpuMax) +
            " updates=" + std::to_string(m_VillageUpdates) +
            " citizens=" + std::to_string(m_Scene.Count<CitizenActor>()) + " treasury=" +
            std::to_string(m_Village.treasury) + " food=" + std::to_string(m_Village.food) +
            " herbs=" + std::to_string(m_Village.herbs) +
            " trades=" + std::to_string(m_Village.trades));
        for (const auto* citizen : m_Scene.FindAll<CitizenActor>())
        {
            const auto& s = citizen->state;
            RenderProfiler::Event(
                "citizen snapshot slot=" + std::to_string(s.slot) + " x=" + std::to_string(s.x) +
                " y=" + std::to_string(s.y) + " action=" + std::to_string(s.action) +
                " health=" + std::to_string(s.health) +
                " max_health=" + std::to_string(s.maxHealth) + " coins=" + std::to_string(s.coins) +
                " goods=" + std::to_string(s.goods) + " insight=" + std::to_string(s.insight));
        }
        m_VillageCpuTotal = 0;
        for (const auto* npc : m_Scene.FindAll<NPCActor>())
        {
            if (!npc->life.enabled)
            {
                continue;
            }
            const auto& state = npc->life.state;
            RenderProfiler::Event(
                "npc_snapshot key=" + state.key + " phase=" + std::to_string(state.activity) +
                " x=" + std::to_string(npc->X()) + " y=" + std::to_string(npc->Y()) +
                " energy=" + std::to_string(state.energy) +
                " coins=" + std::to_string(state.coins) + " goods=" + std::to_string(state.goods) +
                " materials=" + std::to_string(state.materials) + " health=" +
                std::to_string(state.health) + " insight=" + std::to_string(state.insight) +
                " cycles=" + std::to_string(state.cycles) +
                " trades=" + std::to_string(state.trades));
        }
        m_VillageCpuMax = 0;
        m_VillageUpdates = 0;
    }
}

void World::VillageCommand(int command)
{
    if (m_Paused || m_Player->progress.dead || m_Story.failed)
    {
        return;
    }
    if (std::abs(m_Player->X() - LevelOne::MarketX) > LevelOne::MarketWidth / 2 ||
        std::abs(m_Player->Y() - LevelOne::MarketY) > LevelOne::MarketDepth / 2 ||
        !Walkable(m_Player->X(), m_Player->Y()))
    {
        Notify(L"에르딘 시장 가까이에서 거래할 수 있습니다. N으로 주민 현황을 확인하세요.");
        return;
    }
    auto& p = m_Player->progress;
    auto feedback = [&](const std::wstring& message)
    {
        Notify(message);
        m_Dialog = 0;
        m_ObjectTitle = L"에르딘 시장";
        m_ObjectMessage = message + L"\n소지금 " + std::to_wstring(m_Coins) + L"닢 · 내 약초 " +
                          std::to_wstring(m_Herbs) + L" · 시장 약초 " +
                          std::to_wstring(m_Village.herbs) +
                          L"\n1 회복(5닢) · 2 약초 판매(3닢) · 3 축제 기부(10닢)";
    };
    if (command == 1)
    {
        if (m_Coins < 5 || m_Village.herbs == 0 || p.health >= p.MaxHealth())
        {
            feedback(
                L"회복에는 5닢과 시장 약초 1개가 필요하며, 체력이 가득하면 구매하지 않습니다.");
            return;
        }
        m_Coins -= 5;
        m_Village.treasury += 5;
        --m_Village.herbs;
        const float heal = (std::min)(35.0f, p.MaxHealth() - p.health);
        p.health += heal;
        p.life.healing += heal;
        feedback(L"약초로 상처를 돌보았습니다. 주민들의 수확이 당신의 여정을 돕습니다.");
    }
    else if (command == 2)
    {
        if (m_Herbs == 0 || m_Village.treasury < 3 || m_Village.herbs >= 100)
        {
            feedback(L"판매할 약초가 없거나 시장 자금·창고가 부족합니다.");
            return;
        }
        --m_Herbs;
        ++m_Village.herbs;
        m_Coins += 3;
        m_Village.treasury -= 3;
        feedback(L"약초 1개를 3닢에 팔았습니다.");
    }
    else if (command == 3)
    {
        if (m_Village.festivalSupported || m_Coins < 10)
        {
            feedback(m_Village.festivalSupported ? L"당신이 보탠 등불은 종탑 아래 계속 빛납니다."
                                                 : L"등불 수확제를 도우려면 10닢이 필요합니다.");
            return;
        }
        m_Coins -= 10;
        m_Village.treasury += 10;
        m_Village.festivalSupported = true;
        GainExperience(15);
        m_Dialog = 0;
        m_ObjectTitle = L"에르딘 · 누군가의 내일을 밝히는 불";
        m_ObjectMessage =
            L"한 사람이 내놓은 작은 등불 옆에, 또 하나의 불빛이 켜집니다.\n사냥꾼은 돌아올 길을 "
            L"보고, 상인은 내일 열 가게를 봅니다.\n누군가는 떠나겠지만, 오늘 건넨 온기는 이곳에 "
            L"남을 것입니다.\n종탑 아래 등불이 켜졌습니다. 시장 자금 +10, 경험치 +15.";
    }
    else
    {
        return;
    }
    ++m_Village.trades;
    m_SaveRequested = true;
    RenderProfiler::Event("village player_transaction command=" + std::to_string(command) +
                          " wallet=" + std::to_string(m_Coins) +
                          " treasury=" + std::to_string(m_Village.treasury));
}

void World::DrawVillageHUD(Renderer& r)
{
    const Color ink{0.88f, 0.87f, 0.75f};

    if (!m_ShowVillageLedger || m_Dialog != 0 || !m_ObjectMessage.empty() ||
        m_Player->progress.dead)
    {
        return;
    }
    const float width = (std::min)(740.0f, m_Width - 40);
    const float x = (m_Width - width) * 0.5f;
    const float top = 170;
    std::vector<std::wstring> rows;
    rows.push_back(L"에르딘 생활 현황 · N 닫기 / P 전체 일시정지");
    rows.push_back(L"시장: 자금 " + std::to_wstring(m_Village.treasury) + L" · 식량 " +
                   std::to_wstring(m_Village.food) + L" · 약초 " +
                   std::to_wstring(m_Village.herbs) + L" · 거래 " +
                   std::to_wstring(m_Village.trades));
    for (const auto* citizen : m_Scene.FindAll<CitizenActor>())
    {
        const auto& s = citizen->state;
        const wchar_t* actions[] = {L"작업", L"거래", L"휴식", L"성찰"};
        rows.push_back(citizen->name + L" · " + actions[s.action] + L" · 체력 " +
                       std::to_wstring(static_cast<int>(s.health)) + L"/" +
                       std::to_wstring(static_cast<int>(s.maxHealth)) + L" · 돈 " +
                       std::to_wstring(s.coins) + L" · 물품 " + std::to_wstring(s.goods) +
                       L" · 깨달음 " + std::to_wstring(s.insight));
    }
    rows.push_back(L"시장 근처: 1 회복(5닢) / 2 약초 판매 / 3 축제 기부");
    float height = 16;
    for (const auto& row : rows)
    {
        height += r.TextLines(row, width - 24) * 24.0f + 4;
    }
    r.Rect(x, top, width, height, {0.07f, 0.12f, 0.13f, 0.97f});
    float y = top + 24;
    for (const auto& row : rows)
    {
        r.Text(x + 12, y, row, ink, false, width - 24);
        y += r.TextLines(row, width - 24) * 24.0f + 4;
    }
}
