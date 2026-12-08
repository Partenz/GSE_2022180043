#include "stdafx.h"
#include "World.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
    int EvidenceCount(int quest)
    {
        return quest == 8 ? 5 : quest == 9 ? 6 : 4;
    }

    int EvidenceOffset(int quest)
    {
        return quest == 8 ? 0 : quest == 9 ? 5 : quest == 13 ? 11 : 15;
    }

    int RequiredEvidence(int quest)
    {
        return quest == 15 ? 4 : 3;
    }

    int RequiredBallistaHits(const StoryState& story)
    {
        return story.support == 1 ? 2 : 3;
    }

    const wchar_t* EvidenceName(int quest, int index)
    {
        static const wchar_t* clues[] = {L"북서쪽을 향한 지붕의 그을음",
                                         L"날개가 남긴 바람의 흔적",
                                         L"목격자의 기록",
                                         L"회색고개 방향 발톱 자국",
                                         L"불길의 진행 방향",
                                         L"인간 발자국",
                                         L"도주 흔적",
                                         L"사냥용 보호대",
                                         L"끊어진 화살통 끈",
                                         L"드래곤 착지 흔적",
                                         L"순백색 털",
                                         L"순백색 털",
                                         L"특이한 발자국",
                                         L"빛나는 뿔 흔적",
                                         L"피 흔적",
                                         L"인간보다 오래된 드래곤",
                                         L"신이 최초로 만든 생명",
                                         L"인간에게 전승을 알린 존재",
                                         L"전승에서 제외된 드래곤"};
        return clues[EvidenceOffset(quest) + index];
    }
} // namespace

void World::SyncStoryActors()
{
    if (m_StorySyncedQuest == m_Story.quest && m_StorySyncedMask == m_Story.objectiveMask)
    {
        return;
    }
    m_StorySyncedQuest = m_Story.quest;
    m_StorySyncedMask = m_Story.objectiveMask;
    const auto& q = MainQuest(m_Story.quest);
    const Position2D rescue[] = {{-4, 0}, {-2, 2}, {0, 4}, {2, 0}, {4, 0}, {0, -4}};
    const Position2D offsets[] = {{2, 0}, {-2, 0}, {0, 2}, {0, -2}, {3, 0}, {-3, 0}};
    auto storyActors = m_Scene.FindAll<StoryActor>();
    std::sort(storyActors.begin(),
              storyActors.end(),
              [](const StoryActor* a, const StoryActor* b)
              {
                  return a->marker < b->marker;
              });
    std::vector<Position2D> occupiedMarkers;
    for (auto* actor : storyActors)
    {
        bool visible = actor->marker == 0;
        Position2D pos{q.x, q.y};
        if (actor->marker == 7)
        {
            visible = m_Story.quest == 1 || m_Story.quest == 2 || m_Story.quest == 3 ||
                      m_Story.quest >= 16;
            if (m_Story.quest >= 29)
            {
                pos = {LevelOne::FirstfireCraterX, LevelOne::FirstfireCraterY};
            }
            else
            {
                pos = m_Story.quest <= 3 ? Position2D{0, 0}
                                         : Position2D{LevelOne::DragonNestX, LevelOne::DragonNestY};
            }
        }
        else if (actor->marker == StoryActor::Lumea)
        {
            visible = m_Story.quest == 14 || m_Story.quest == 35;
            if (visible)
            {
                const auto& objective = occupiedMarkers.front();
                pos = {objective.x + 2.5, objective.y - 0.5};
            }
        }
        else if (actor->marker >= StoryActor::FirstExpeditionMember)
        {
            const int member = actor->marker - StoryActor::FirstExpeditionMember;
            actor->SetWorldPosition(LevelOne::FirstfireCraterX - 4.5 + (member % 4) * 1.3,
                                    LevelOne::FirstfireCraterY + 4.0 + (member / 4) * 1.4);
            actor->SetVisible(m_Story.quest >= 29 && m_Story.quest <= 32);
            continue;
        }
        else if (actor->marker > 0)
        {
            const int bit = actor->marker - 1;
            const int count = q.task == StoryTask::Rescue     ? 6
                              : q.task == StoryTask::Retreat  ? 3
                              : q.task == StoryTask::Evidence ? EvidenceCount(m_Story.quest)
                              : m_Story.quest == 6            ? 1
                                                              : 0;
            visible = bit < count && (m_Story.objectiveMask & (1 << bit)) == 0;
            if (q.task == StoryTask::Rescue)
            {
                pos = rescue[bit];
            }
            else if (m_Story.quest == 6)
            {
                pos = {LevelOne::InvitationWaypointX, LevelOne::CapitalY};
            }
            else if (m_Story.quest == 15 && bit < RequiredEvidence(15))
            {
                const auto& record = LevelOne::PrimalAltarRecords[bit];
                pos = {q.x + record.x - std::copysign(1.5, record.x), q.y + record.y};
            }
            else
            {
                pos = {q.x + offsets[bit].x, q.y + offsets[bit].y};
            }
        }
        if (actor->marker > 0 && actor->marker < 7 && m_Story.quest >= 37)
        {
            visible = (m_Story.rescuedMask & (1 << (actor->marker - 1))) != 0;
            pos = rescue[actor->marker - 1];
        }
        // Reserve the main objective first. Relocated secondary markers must not
        // cover its geometry or another marker, even when their authored tiles are open.
        if (visible && actor->marker != 7)
        {
            auto available = [&](Position2D candidate)
            {
                for (const auto& occupied : occupiedMarkers)
                {
                    if (std::hypot(candidate.x - occupied.x, candidate.y - occupied.y) < 1.5)
                    {
                        return false;
                    }
                    const Point candidateScreen = Project(candidate.x, candidate.y);
                    const Point occupiedScreen = Project(occupied.x, occupied.y);
                    if (std::abs(candidateScreen.x - occupiedScreen.x) < 44 * m_Zoom &&
                        std::abs(candidateScreen.y - occupiedScreen.y) < 56 * m_Zoom)
                    {
                        return false;
                    }
                }
                return Walkable(candidate.x, candidate.y);
            };
            if (!available(pos))
            {
                const Position2D authored = pos;
                bool found = false;
                for (int radius = 1; radius <= 8 && !found; ++radius)
                {
                    for (int dy = -radius; dy <= radius && !found; ++dy)
                    {
                        for (int dx = -radius; dx <= radius; ++dx)
                        {
                            if (std::abs(dx) != radius && std::abs(dy) != radius)
                            {
                                continue;
                            }
                            const Position2D candidate{authored.x + dx, authored.y + dy};
                            if (available(candidate))
                            {
                                pos = candidate;
                                found = true;
                                break;
                            }
                        }
                    }
                }
                RenderProfiler::Event(
                    "story marker_placement quest=" + std::to_string(m_Story.quest) + " marker=" +
                    std::to_string(actor->marker) + " resolved=" + std::to_string(found) +
                    " x=" + std::to_string(pos.x) + " y=" + std::to_string(pos.y));
            }
            occupiedMarkers.push_back(pos);
        }
        actor->SetWorldPosition(pos.x, pos.y);
        actor->SetVisible(visible);
    }
    for (auto* citizen : m_Scene.FindAll<CitizenActor>())
    {
        citizen->SetVisible(citizen->state.slot != 0 || m_Story.quest < 12);
    }
}

void World::AdvanceStory()
{
    if (m_Story.quest >= 39 || m_Story.failed)
    {
        return;
    }
    const int completed = m_Story.quest;
    std::wstring text = MainQuest(completed).outcome;
    if (completed == 2)
    {
        m_Story.rescuedMask = m_Story.objectiveMask;
        m_Story.civiliansRescued = StoryBits(m_Story.rescuedMask);
    }
    if (completed == 10)
    {
        text += m_Story.humaneReputation > 0
                    ? L"\n주민들은 그의 잘못과 두려움을 함께 이야기합니다."
                    : L"\n주민들은 공동체가 입은 피해에 책임을 요구합니다.";
    }
    if (completed == 17)
    {
        text += m_Story.lumeaTreated && !m_Story.spiritAttacked
                    ? L"\n“그 아이의 상처를 돌본 손은 기억한다.”"
                    : L"\n고룡은 당신의 말을 경계하며 듣습니다.";
    }
    if (completed == 24)
    {
        text += m_Story.edwinKnowsEarly ? L"\n에드윈은 아버지의 숨은 목적을 경계합니다."
                                        : L"\n에드윈은 영지를 지키기 위한 작전으로 받아들입니다.";
    }
    if (completed < 26 && completed % 4 == 0)
    {
        ++m_Herbs;
    }
    if (completed == 26)
    {
        m_Player->progress.health = m_Player->progress.MaxHealth();
        m_Player->progress.weaponRank = (std::max)(3, m_Player->progress.weaponRank);
    }
    if (completed == 34)
    {
        text += m_Story.edwinKnowsEarly
                    ? L"\n에드윈은 미리 배치한 병력으로 시신 접근을 막습니다."
                    : L"\n현장에서 진실을 안 에드윈이 짧은 충돌 끝에 접근을 막습니다.";
    }
    if (completed == 35)
    {
        text += m_Story.lumeaTreated ? L"\n루메아는 당신을 피하지 않습니다."
                                     : L"\n루메아는 당신과 거리를 유지합니다.";
    }
    if (completed == 36)
    {
        const int alive = static_cast<int>(m_Story.armySize * m_Story.armySurvivalRate / 100);
        text += L"\n참가 " + std::to_wstring(m_Story.armySize) + L" / 귀환 " +
                std::to_wstring(alive) + L" / 사망·실종 " +
                std::to_wstring(m_Story.armySize - alive) + L"\n" +
                (m_Story.armySurvivalRate >= 70   ? L"승리"
                 : m_Story.armySurvivalRate >= 40 ? L"값비싼 승리"
                                                  : L"피로 얻은 승리");
    }
    if (completed == 37)
    {
        text += L"\n구조한 주민 " + std::to_wstring(m_Story.civiliansRescued) +
                L"명의 이름이 귀환 명단에 남았습니다.";
    }
    ++m_Story.quest;
    m_Story.objectiveMask = 0;
    m_Story.elapsed = 0;
    m_Story.combatKills = 0;
    m_Story.attackClock = 0;
    m_Story.dangerX = LevelOne::FirstfireCraterX;
    m_Story.dangerY = LevelOne::FirstfireCraterY;
    m_Story.ballistaCooldown = 0;
    m_Story.dragonHealth = 100;
    m_Story.informed = false;
    m_Coins += 5;
    ++m_Story.reputation;
    m_Dialog = 0;
    m_ObjectTitle = L"MAIN_" + std::wstring(completed < 10 ? L"0" : L"") +
                    std::to_wstring(completed) + L" · " + MainQuest(completed).name;
    m_ObjectMessage = text + L"\n보상: 5닢 · 명성 +1\n다음: " + MainQuest(m_Story.quest).objective;
    m_Scene.ClearChildren(m_EnemyRoot);
    m_Scene.ClearChildren(m_ProjectileRoot);
    m_Level = LevelOne{};
    m_StoryCheckpointRequested = true;
    m_SaveRequested = true;
    SyncStoryActors();
    RenderProfiler::Event("story complete=" + std::to_string(completed) +
                          " next=" + std::to_string(m_Story.quest));
}

void World::FailStory(const std::wstring& reason)
{
    if (m_Story.failed)
    {
        return;
    }
    m_Story.failed = true;
    m_Scene.ClearChildren(m_EnemyRoot);
    m_Scene.ClearChildren(m_ProjectileRoot);
    m_Dialog = 0;
    m_ObjectTitle = L"필수 목표 실패 · GAME OVER";
    m_ObjectMessage = reason + L"\nEnter로 퀘스트 시작 체크포인트에서 다시 진행하세요.";
    m_SaveRequested = true;
    RenderProfiler::Event("story failed quest=" + std::to_string(m_Story.quest));
}

void World::StoryInteract(int marker)
{
    if (m_Story.failed || m_Player->progress.dead || m_Paused)
    {
        return;
    }
    const auto& q = MainQuest(m_Story.quest);
    if (m_Story.quest == 39 && marker == 0)
    {
        m_ObjectTitle = L"아르카디온의 유해";
        m_ObjectMessage = L"분화구에 거대한 백골이 남았습니다. 사람들은 그의 삶을 기억합니다.";
        return;
    }
    if (marker > 0 && marker < 7 && m_Story.quest >= 37)
    {
        m_ObjectTitle = L"돌아온 주민";
        m_ObjectMessage = L"그날 열린 피난로 덕분에 살아남았습니다. 누가 길을 열었는지, 마을은 "
                          L"기록하고 있습니다.";
        return;
    }
    if (marker > 0 && marker < 7)
    {
        const int bit = marker - 1;
        if (m_Story.objectiveMask & (1 << bit))
        {
            return;
        }
        m_Story.objectiveMask |= 1 << bit;
        if (q.task == StoryTask::Evidence)
        {
            const int evidence = EvidenceOffset(m_Story.quest) + bit;
            m_Story.evidence |= 1ULL << evidence;
            const int need = RequiredEvidence(m_Story.quest);
            m_ObjectTitle = EvidenceName(m_Story.quest, bit);
            m_ObjectMessage = L"조사 기록 +10점 · " +
                              std::to_wstring(StoryBits(m_Story.objectiveMask) * 10) + L"/" +
                              std::to_wstring(need * 10) + L"점";
            if (StoryBits(m_Story.objectiveMask) >= need)
            {
                m_Story.informed = true;
                m_ObjectMessage += L"\n자동 추론: " + std::wstring(q.outcome) +
                                   L"\n금빛 집결 표식에서 E로 다음 목표를 시작하세요. 추가 증거도 "
                                   L"조사할 수 있습니다.";
            }
            if (StoryBits(m_Story.objectiveMask) == EvidenceCount(m_Story.quest))
            {
                m_Story.reputation += 2;
            }
            RenderProfiler::Event("story evidence_id=" + std::to_string(evidence));
        }
        else
        {
            Notify(q.task == StoryTask::Rescue ? L"주민을 피난로로 안내했습니다."
                                               : L"경유 지점을 확보했습니다.");
        }
        m_SaveRequested = true;
        SyncStoryActors();
        return;
    }
    bool ready = true;
    if (q.task == StoryTask::Festival)
    {
        ready = StoryBits(m_Story.festivalTalkMask) >= 3 && m_Village.festivalSupported;
    }
    else if (q.task == StoryTask::Rescue)
    {
        ready = StoryBits(m_Story.objectiveMask) >= 4;
    }
    else if (q.task == StoryTask::Evidence)
    {
        ready = m_Story.informed;
    }
    else if (q.task == StoryTask::Retreat)
    {
        ready = StoryBits(m_Story.objectiveMask) == 3;
    }
    else if (q.task == StoryTask::Combat)
    {
        ready = m_Story.combatKills >= RequiredCombatKills(m_Story.quest) &&
                (m_Story.quest != 6 || ((m_Story.objectiveMask & 1) &&
                                        std::hypot(m_Player->X() - LevelOne::CastleCourtX,
                                                   m_Player->Y() - LevelOne::CastleCourtY) < 4.0));
    }
    else if (q.task == StoryTask::Choice)
    {
        m_ObjectTitle = q.name;
        m_ObjectMessage = q.objective;
        return;
    }
    else if (q.task == StoryTask::Dragon)
    {
        if (m_Story.quest == 30)
        {
            if (m_Story.ballistaCooldown > 0)
            {
                Notify(L"발리스타 재장전 중입니다.");
                return;
            }
            m_Story.ballistaCooldown = 4;
            ++m_Story.combatKills;
            Notify(L"발리스타가 날개 관절에 명중했습니다.");
            if (m_Story.combatKills >= RequiredBallistaHits(m_Story))
            {
                AdvanceStory();
            }
            return;
        }
        ready = m_Story.quest == 32 && m_Story.dragonHealth <= 0;
    }
    if (!ready)
    {
        m_ObjectTitle = std::wstring(q.name) + L" · 목표 미달성";
        m_ObjectMessage = L"아직 퀘스트 목표를 달성하지 못했습니다.\n" + std::wstring(q.objective);
        if (q.task == StoryTask::Festival)
        {
            const int conversations = StoryBits(m_Story.festivalTalkMask);
            m_ObjectMessage += L"\n\n주요 주민 대화: " + std::to_wstring(conversations) +
                               L"/3명\n축제 기부: " +
                               (m_Village.festivalSupported ? L"완료" : L"미완료");
            if (conversations < 3)
            {
                m_ObjectMessage += L"\n가렌·마라·이보·엘리안·네리 중 서로 다른 3명과 "
                                   L"대화하세요. 주변 주민은 집계되지 않습니다.";
            }
            if (!m_Village.festivalSupported)
            {
                m_ObjectMessage += L"\n동쪽 시장에서 3키로 10닢을 기부하세요.";
            }
        }
        if (m_Story.quest == 6)
        {
            m_ObjectMessage += L"\n\n성도 길의 적 처치: " + std::to_wstring(m_Story.combatKills) +
                               L"/2체\n레벤하임 경유: " +
                               ((m_Story.objectiveMask & 1) ? L"완료" : L"미완료") +
                               L"\n발테른 성도 안 성채 광장에서 도착을 알려 주세요.";
        }
        m_ObjectMessage += L"\n\nE로 안내를 닫고, 조건을 달성한 뒤 다시 찾아오세요.";
        Notify(L"아직 퀘스트 목표를 달성하지 못했습니다.");
        RenderProfiler::Event(
            "story blocked quest=" + std::to_string(m_Story.quest) +
            " objective_mask=" + std::to_string(m_Story.objectiveMask) +
            " festival_talks=" + std::to_string(StoryBits(m_Story.festivalTalkMask)) +
            " festival_supported=" + std::to_string(m_Village.festivalSupported));
        return;
    }
    AdvanceStory();
}

void World::StoryCommand(int choice)
{
    if (m_Story.failed || m_Paused || m_Player->progress.dead || choice < 1 || choice > 3)
    {
        return;
    }
    const auto& q = MainQuest(m_Story.quest);
    Position2D target{q.x, q.y};
    for (const auto* actor : m_Scene.FindAll<StoryActor>())
    {
        if (actor->marker == 0)
        {
            target = actor->WorldPosition();
        }
    }
    if (q.task != StoryTask::Choice ||
        std::hypot(m_Player->X() - target.x, m_Player->Y() - target.y) > 2.6 ||
        !CanReach(target.x, target.y))
    {
        Notify(L"현재 퀘스트의 선택 지점 가까이에서 4·5·6을 누르세요.");
        return;
    }
    if ((m_Story.quest == 20 || m_Story.quest == 21 || m_Story.quest == 27) && choice == 3)
    {
        return;
    }
    switch (m_Story.quest)
    {
    case 4:
        m_Story.restoration = choice;
        break;
    case 10:
        if (choice == 1)
        {
            ++m_Story.orderReputation;
        }
        if (choice == 3)
        {
            ++m_Story.humaneReputation;
        }
        break;
    case 14:
        if (choice == 1)
        {
            if (m_Herbs == 0)
            {
                Notify(L"루메아 치료에는 채집한 약초 1개가 필요합니다.");
                return;
            }
            --m_Herbs;
            m_Story.lumeaTreated = true;
            m_Story.sanctuaryRespect += 10;
        }
        if (choice == 3)
        {
            m_Story.spiritAttacked = true;
            m_Story.sanctuaryRespect -= 10;
        }
        break;
    case 20:
        m_Story.edwinKnowsEarly = choice == 1;
        break;
    case 21:
        m_Story.peacefulScouting = choice == 1;
        break;
    case 25:
        m_Story.support = choice;
        m_Story.inheritanceParticipants = 0;
        for (const auto* npc : m_Scene.FindAll<LegacyNPC>())
        {
            // Existing personality and own lived experience decide consent; no automatic army ownership.
            if (npc->personalAge >= 60 && npc->record.conversations > 0 && npc->record.kills > 0)
            {
                ++m_Story.inheritanceParticipants;
            }
        }
        m_Story.armySize = 300 + m_Story.reputation + m_Story.civiliansRescued * 2 +
                           static_cast<int>(m_Story.scoutSurvivalRate / 10) +
                           m_Story.inheritanceParticipants;
        break;
    case 27:
        m_Story.safeRoute = choice == 1;
        break;
    default:
        return;
    }
    RenderProfiler::Event("story choice quest=" + std::to_string(m_Story.quest) +
                          " option=" + std::to_string(choice));
    AdvanceStory();
}

bool World::HitStoryDragon(double x, double y, float damage)
{
    if (m_Story.quest < 30 || m_Story.quest > 32 ||
        std::hypot(x - LevelOne::FirstfireCraterX, y - LevelOne::FirstfireCraterY) > 1.4)
    {
        return false;
    }
    if (m_Story.quest > 30 && m_Story.WeakSpotOpen())
    {
        m_Story.dragonHealth = (std::max)(0.0f, m_Story.dragonHealth - damage * 0.12f);
        ++m_Player->progress.life.hits;
        m_Story.weakSpotHits = (std::min)(100000, m_Story.weakSpotHits + 1);
    }
    return true;
}

void World::UpdateStory(float dt)
{
    SyncStoryActors();
    m_Story.slowSeconds = (std::max)(0.0f, m_Story.slowSeconds - dt);
    if (m_Player->progress.dead || m_Story.failed || m_Story.quest == 39 || m_Dialog != 0 ||
        !m_ObjectMessage.empty())
    {
        return;
    }
    const bool arcadionBattle = m_Story.quest >= 30 && m_Story.quest <= 32;
    const double arcadionDistance = std::hypot(m_Player->X() - LevelOne::FirstfireCraterX,
                                               m_Player->Y() - LevelOne::FirstfireCraterY);
    // Start spending the battle timer when the player reaches the crater floor.
    if (arcadionBattle && arcadionDistance > LevelOne::ArcadionBattleRadius)
    {
        return;
    }
    if (m_Story.quest == 28 && !InStoryHuntingArea(m_Story.quest, m_Player->X(), m_Player->Y()))
    {
        return;
    }
    m_Story.elapsed += dt;
    m_Story.ballistaCooldown = (std::max)(0.0f, m_Story.ballistaCooldown - dt);
    const auto& q = MainQuest(m_Story.quest);
    if (q.limit > 0 && m_Story.elapsed >= q.limit)
    {
        if (m_Story.quest == 2 && StoryBits(m_Story.objectiveMask) >= 4)
        {
            AdvanceStory();
        }
        else
        {
            FailStory(L"제한 시간 안에 필수 목표를 달성하지 못했습니다.");
        }
        return;
    }
    if (m_Story.quest == 22)
    {
        m_Story.scoutSurvivalRate =
            (std::max)(0.0f,
                       m_Story.scoutSurvivalRate - dt * (m_Story.peacefulScouting ? 0.18f : 0.45f));
    }
    if (m_Story.quest == 28)
    {
        m_Story.armySurvivalRate =
            (std::max)(0.0f, m_Story.armySurvivalRate - dt * (m_Story.safeRoute ? 0.06f : 0.18f));
    }
    if (!arcadionBattle)
    {
        return;
    }
    m_Story.attackClock += dt;
    if (m_Story.attackClock >= 6)
    {
        m_Story.attackClock = 0;
        m_Story.attackPattern = arcadionDistance < 3 ? 1 : (m_Story.quest == 30 ? 2 : 0);
        m_Story.dangerX = m_Player->X();
        m_Story.dangerY = m_Player->Y();
    }
    if (m_Story.attackClock >= 4.5f && m_Story.attackClock - dt < 4.5f)
    {
        if (m_Story.attackPattern == 1 ? arcadionDistance < 3.4
                                       : std::hypot(m_Player->X() - m_Story.dangerX,
                                                    m_Player->Y() - m_Story.dangerY) < 2.4)
        {
            DamagePlayer(m_Story.support == 3 ? 12.0f : 24.0f);
        }
        const float losses = (m_Story.support == 2 ? 0.7f : 1.5f) * 300.0f / m_Story.armySize *
                             (m_Story.restoration == 1 ? 0.9f : 1.0f);
        m_Story.armySurvivalRate = (std::max)(0.0f, m_Story.armySurvivalRate - losses);
    }
    if (m_Story.quest == 32 && arcadionDistance > (std::max)(2.2f, 6.0f - m_Story.elapsed * 0.025f))
    {
        DamagePlayer(8);
    }
    if (m_Player->progress.dead)
    {
        return;
    }
    if (m_Story.armySurvivalRate <= 0)
    {
        FailStory(L"토벌대의 작전 수행 능력이 소진되었습니다.");
        return;
    }
    if (m_Story.quest == 31 && m_Story.dragonHealth <= 0)
    {
        AdvanceStory();
    }
}

std::wstring World::StoryQuestProgress(const StoryQuest& quest) const
{
    auto count = [](const wchar_t* label, int current, int required)
    {
        return std::wstring(label) + L" " + std::to_wstring((std::min)(current, required)) + L"/" +
               std::to_wstring(required);
    };
    const int stage = m_Story.quest;
    const int objectives = StoryBits(m_Story.objectiveMask);
    std::wstring progress;
    switch (quest.task)
    {
    case StoryTask::Festival:
        progress = count(L"주민 대화", StoryBits(m_Story.festivalTalkMask), 3) + L" · 축제 기부 " +
                   (m_Village.festivalSupported ? L"완료" : L"미완료");
        break;
    case StoryTask::Rescue:
        progress = count(L"필수 구조", objectives, 4);
        break;
    case StoryTask::Evidence:
        progress = count(L"필수 조사", objectives, RequiredEvidence(stage));
        break;
    case StoryTask::Retreat:
        progress = count(L"철수 신호", objectives, 3);
        break;
    case StoryTask::Combat:
        progress = count(L"적 처치", m_Story.combatKills, RequiredCombatKills(stage));
        if (stage == 6)
        {
            progress += L" · 레벤하임 경유 ";
            progress += (m_Story.objectiveMask & 1) ? L"완료" : L"미완료";
        }
        break;
    case StoryTask::Dragon:
        if (stage == 30)
        {
            progress = count(L"발리스타 명중", m_Story.combatKills, RequiredBallistaHits(m_Story));
        }
        else
        {
            progress = L"아르카디온 체력 " +
                       std::to_wstring(static_cast<int>(std::ceil(m_Story.dragonHealth))) + L"/100";
        }
        break;
    case StoryTask::Visit:
    case StoryTask::Choice:
        break;
    }
    if (quest.limit > 0)
    {
        if (!progress.empty())
        {
            progress += L"\n";
        }
        const float seconds = (std::max)(0.0f, quest.limit - m_Story.elapsed);
        progress += L"남은 시간 " + std::to_wstring(static_cast<int>(std::ceil(seconds))) + L"초";
    }
    return progress;
}

void World::DrawQuestTracker(Renderer& r, const StoryQuest& quest) const
{
    const float miniMapSize = MiniMapSize();
    const float y = miniMapSize > 0 ? MiniMapTop + miniMapSize + MiniMapBottomPadding + 12 : 14;
    const float width = (std::min)(320.0f, m_Width * 0.46f);
    const float x = m_Width - width - 20;
    const float textWidth = (std::max)(1.0f, width - 28);
    const std::wstring title = L"퀘스트 · " + std::wstring(quest.name);
    std::wstring text = quest.objective;
    const std::wstring progress = StoryQuestProgress(quest);
    if (!progress.empty())
    {
        text += L"\n" + progress;
    }
    const float bodyY = y + 25 + r.TextLines(title, textWidth) * 24.0f;
    const float height = bodyY - y + (r.TextLines(text, textWidth) - 1) * 24.0f + 14;
    const Color gold{0.94f, 0.8f, 0.45f};
    r.Rect(x, y, width, height, {0.07f, 0.11f, 0.14f, 0.94f});
    r.Rect(x, y, 3, height, gold);
    r.Text(x + 14, y + 23, title, gold, false, textWidth);
    r.Text(x + 14, bodyY, text, {0.9f, 0.88f, 0.8f}, false, textWidth);
}

void World::DrawStoryHUD(Renderer& r)
{
    if (!m_Story.failed && (m_Dialog != 0 || !m_ObjectMessage.empty() || m_Player->progress.dead))
    {
        return;
    }
    const Color gold{0.94f, 0.8f, 0.45f};
    const auto& q = MainQuest(m_Story.quest);
    if (!m_ShowStory && !m_Story.failed)
    {
        if (m_Story.quest < 39 && !m_ShowVillageLedger)
        {
            DrawQuestTracker(r, q);
        }
        return;
    }
    std::wstring text = q.objective + std::wstring(L"\n목표 좌표 X ") +
                        std::to_wstring(static_cast<int>(q.x)) + L" / Y " +
                        std::to_wstring(static_cast<int>(q.y));
    const std::wstring progress = StoryQuestProgress(q);
    if (!progress.empty())
    {
        text += L"\n" + progress;
    }
    text += L"\n명성 " + std::to_wstring(m_Story.reputation) + L" · 질서 " +
            std::to_wstring(m_Story.orderReputation) + L" · 인간적 " +
            std::to_wstring(m_Story.humaneReputation);
    text += L"\n구조 " + std::to_wstring(m_Story.civiliansRescued) + L"/6 · 정찰대 " +
            std::to_wstring(static_cast<int>(m_Story.scoutSurvivalRate)) + L"% · 토벌대 " +
            std::to_wstring(static_cast<int>(m_Story.armySurvivalRate)) + L"%";
    if (m_Story.quest >= 31 && m_Story.quest <= 32)
    {
        text += L"\n주황색 노출 시 자동 공격";
    }
    text += L"\nE 조사·작전 수행 / 4·5·6 선택 / J 닫기";
    if (m_Story.quest >= 27)
    {
        text += L"\n토벌 보급: 방화 망토 (받는 피해 20% 감소) · 조사 허가증";
    }
    if (m_Story.failed)
    {
        text = L"필수 목표 실패 · GAME OVER\nEnter: 퀘스트 시작 체크포인트 복원\n플레이어의 "
               L"사망과는 다른 실패입니다.";
        if (m_ObjectTitle == L"체크포인트 복원 실패")
        {
            text += L"\n" + m_ObjectMessage;
        }
    }
    const float width = (std::min)(660.0f, m_Width - 40);
    const float height = 66 + r.TextLines(text, width - 32) * 24.0f;
    const float x = (m_Width - width) * 0.5f;
    r.Rect(x, 165, width, height, {0.07f, 0.11f, 0.14f, 0.98f});
    r.Text(x + 16, 195, L"MAIN_" + std::to_wstring(m_Story.quest) + L" · " + q.name, gold);
    r.Text(x + 16, 225, text, {0.9f, 0.88f, 0.8f}, false, width - 32);
}
