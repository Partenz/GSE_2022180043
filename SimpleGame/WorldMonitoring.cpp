#include "stdafx.h"
#include "World.h"
#include "RenderProfiler.h"
#include <Windows.h>
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>
#include <utility>

namespace
{
    std::string JsonText(const std::wstring& value)
    {
        const int size = WideCharToMultiByte(
            CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
        std::string utf8(size, '\0');
        if (size > 0)
        {
            WideCharToMultiByte(CP_UTF8,
                                0,
                                value.data(),
                                static_cast<int>(value.size()),
                                utf8.data(),
                                size,
                                nullptr,
                                nullptr);
        }
        std::string result = "\"";
        const char hex[] = "0123456789abcdef";
        for (unsigned char c : utf8)
        {
            if (c == '"' || c == '\\')
            {
                result += '\\';
                result += static_cast<char>(c);
            }
            else if (c < 32)
            {
                result += "\\u00";
                result += hex[c >> 4];
                result += hex[c & 15];
            }
            else
            {
                result += static_cast<char>(c);
            }
        }
        return result + "\"";
    }

    std::string Number(double value)
    {
        if (!std::isfinite(value))
        {
            return "null";
        }
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << std::fixed << std::setprecision(3) << value;
        return out.str();
    }
} // namespace

void World::StopMonitoring()
{
    m_Monitor.Stop();
    m_MonitorReady = false;
}

void World::UpdateMonitoring()
{
    const auto now = std::chrono::steady_clock::now();
    if (now < m_NextMonitorUpdate)
    {
        return;
    }
    m_NextMonitorUpdate = now + std::chrono::milliseconds(500);
    if (!m_MonitorAttempted)
    {
        m_MonitorAttempted = true;
        m_MonitorReady = m_Monitor.Start();
        RenderProfiler::Event(m_MonitorReady ? "monitor server=ready port=18765 interval_ms=500"
                                             : "monitor server=disabled reason=start_failed");
    }
    if (!m_MonitorReady)
    {
        return;
    }
    const auto started = std::chrono::steady_clock::now();
    const auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
                               std::chrono::system_clock::now().time_since_epoch())
                               .count();
    const auto npcs = m_Scene.FindAll<NPCActor>();
    const auto enemies = m_Scene.FindAll<Enemy>();
    size_t mobs = 0;
    size_t enemyBosses = 0;
    size_t visibleNpcs = 0;
    size_t villageNpcs = 0;
    size_t capitalNpcs = 0;
    size_t citizens = 0;
    size_t ambient = 0;
    size_t legacies = 0;
    size_t villageCitizenCount = 0;
    double health = 0;
    double maxHealth = 0;
    int wealth = 0;
    int insight = 0;
    for (const auto* enemy : enemies)
    {
        if (enemy->health > 0 && enemy->IsVisible())
        {
            ++mobs;
            enemyBosses += enemy->boss ? 1 : 0;
        }
    }
    bool storyDragon = false;
    for (const auto* actor : m_Scene.FindAll<StoryActor>())
    {
        if (actor->marker == 7 && actor->IsVisible() && m_Story.quest <= 32 &&
            m_Story.dragonHealth > 0)
        {
            storyDragon = true;
        }
    }
    mobs += storyDragon ? 1 : 0;
    std::ostringstream rows;
    rows.imbue(std::locale::classic());
    rows << std::boolalpha;
    bool first = true;
    for (const auto* npc : npcs)
    {
        const auto* citizen = dynamic_cast<const CitizenActor*>(npc);
        const auto* legacy = dynamic_cast<const LegacyNPC*>(npc);
        const bool capitalMember = LevelOne::InCapital(npc->X(), npc->Y());
        const bool member =
            !capitalMember && (citizen || (!legacy) || LevelOne::IsSafe(npc->X(), npc->Y()));
        villageNpcs += member ? 1 : 0;
        capitalNpcs += capitalMember ? 1 : 0;
        visibleNpcs += npc->IsVisible() ? 1 : 0;
        citizens += citizen ? 1 : 0;
        legacies += legacy ? 1 : 0;
        ambient += !citizen && !legacy ? 1 : 0;
        if (!first)
        {
            rows << ',';
        }
        first = false;
        rows << "{\"id\":\"" << npc->Id() << "\",\"name\":" << JsonText(npc->name)
             << ",\"villageId\":"
             << (capitalMember ? "\"valtern\""
                 : member      ? "\"erdin\""
                               : "null")
             << ",\"visible\":" << npc->IsVisible() << ",\"x\":" << Number(npc->X())
             << ",\"y\":" << Number(npc->Y());
        if (citizen)
        {
            const auto& state = citizen->state;
            const wchar_t* jobs[] = {L"사냥꾼", L"상인", L"재배자", L"기록 연구자"};
            const wchar_t* goals[] = {L"자산 모으기", L"건강한 삶", L"깨달음 얻기"};
            const wchar_t* actions[] = {L"작업", L"거래", L"휴식", L"성찰"};
            rows << ",\"type\":\"citizen\",\"profession\":" << JsonText(jobs[state.profession])
                 << ",\"goal\":" << JsonText(goals[state.goal])
                 << ",\"activity\":" << JsonText(actions[state.action])
                 << ",\"health\":" << Number(state.health)
                 << ",\"maxHealth\":" << Number(state.maxHealth) << ",\"coins\":" << state.coins
                 << ",\"goods\":" << state.goods << ",\"insight\":" << state.insight
                 << ",\"work\":" << Number(state.work);
            if (npc->IsVisible())
            {
                ++villageCitizenCount;
                health += state.health;
                maxHealth += state.maxHealth;
                wealth += state.coins;
                insight += state.insight;
            }
        }
        else if (legacy)
        {
            rows << ",\"type\":\"legacy\",\"profession\":\"전승 NPC\",\"activity\":\"새 삶의 기록\""
                 << ",\"goal\":"
                 << JsonText(legacy->record.kills > legacy->record.objectsUsed
                                 ? L"싸움이 남긴 흔적 이해하기"
                                 : L"내 삶의 의미 찾기")
                 << ",\"health\":null,\"maxHealth\":null,\"coins\":null,\"goods\":null"
                 << ",\"insight\":" << static_cast<int>(legacy->personalAge / 30)
                 << ",\"generation\":" << legacy->generation << ",\"level\":" << legacy->level
                 << ",\"ageSeconds\":" << Number(legacy->personalAge)
                 << ",\"personality\":" << JsonText(legacy->personality)
                 << ",\"pattern\":" << JsonText(legacy->pattern)
                 << ",\"emotion\":" << JsonText(legacy->emotion);
        }
        else
        {
            rows << ",\"type\":\"ambient\",\"profession\":\"주변 주민\""
                 << ",\"activity\":\"일터 주변 이동\",\"goal\":null,\"health\":null"
                 << ",\"maxHealth\":null,\"coins\":null,\"goods\":null,\"insight\":null";
        }
        rows << '}';
    }
    std::ostringstream json;
    json.imbue(std::locale::classic());
    json << std::boolalpha
         << "{\"type\":\"world.snapshot\",\"schemaVersion\":1,\"sequence\":" << ++m_MonitorSequence
         << ",\"timestampMs\":" << timestamp << ",\"worldId\":\"" << m_Session.seed
         << "\",\"simulationSeconds\":" << Number(m_Time) << ",\"paused\":" << m_Paused
         << ",\"storyFailed\":" << m_Story.failed << ",\"playerDead\":" << m_Player->progress.dead
         << ",\"dialogueOpen\":" << (m_Dialog != 0 || !m_ObjectMessage.empty())
         << ",\"counts\":{\"mobs\":" << mobs << ",\"enemyActors\":" << enemies.size()
         << ",\"bosses\":" << enemyBosses + (storyDragon ? 1 : 0) << ",\"npcs\":" << npcs.size()
         << ",\"visibleNpcs\":" << visibleNpcs << ",\"citizens\":" << citizens
         << ",\"ambient\":" << ambient << ",\"legacies\":" << legacies
         << ",\"loadedChunks\":" << m_Chunks.size() << '}'
         << ",\"villages\":[{\"id\":\"erdin\",\"name\":\"에르딘\",\"x\":0,\"y\":0"
         << ",\"npcs\":" << villageNpcs << ",\"treasury\":" << m_Village.treasury
         << ",\"food\":" << m_Village.food << ",\"herbs\":" << m_Village.herbs
         << ",\"prey\":" << m_Village.prey << ",\"trades\":" << m_Village.trades
         << ",\"festivalSupported\":" << m_Village.festivalSupported << ",\"citizenHealthPercent\":"
         << (maxHealth > 0 ? Number(health / maxHealth * 100) : "null")
         << ",\"healthSampleCount\":" << villageCitizenCount << ",\"citizenCoins\":" << wealth
         << ",\"citizenInsight\":" << insight << ",\"quest\":" << m_Story.quest
         << ",\"questName\":" << JsonText(MainQuest(m_Story.quest).name)
         << ",\"restoration\":" << m_Story.restoration << ",\"economySimulated\":true},"
         << "{\"id\":\"valtern\",\"name\":\"발테른 성도\",\"economySimulated\":false,\"x\":"
         << Number(LevelOne::CapitalX) << ",\"y\":" << Number(LevelOne::CapitalY)
         << ",\"npcs\":" << capitalNpcs
         << ",\"treasury\":null,\"food\":null,\"herbs\":null,\"prey\":null,\"trades\":null"
         << ",\"festivalSupported\":null,\"citizenHealthPercent\":null,\"healthSampleCount\":0"
         << ",\"citizenCoins\":null,\"citizenInsight\":null,\"restoration\":null,\"quest\":"
         << m_Story.quest << ",\"questName\":" << JsonText(MainQuest(m_Story.quest).name)
         << "}],\"npcs\":[" << rows.str() << "]}";
    std::string payload = json.str();
    const size_t bytes = payload.size();
    m_Monitor.Publish(std::move(payload));
    if (m_MonitorSequence % 20 == 1)
    {
        const double milliseconds =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started)
                .count();
        RenderProfiler::Event(
            "monitor snapshot=" + std::to_string(m_MonitorSequence) +
            " bytes=" + std::to_string(bytes) + " cpu_ms=" + std::to_string(milliseconds) +
            " npcs=" + std::to_string(npcs.size()) + " mobs=" + std::to_string(mobs));
    }
}
