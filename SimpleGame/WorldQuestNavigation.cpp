#include "stdafx.h"
#include "World.h"
#include <cmath>
#include <limits>

bool World::QuestNavigationTarget(Position2D& target, std::wstring& label)
{
    if (m_Player->progress.dead || m_Story.failed || m_Story.quest >= 39 || m_Dialog != 0 ||
        !m_ObjectMessage.empty())
    {
        return false;
    }
    const auto& quest = MainQuest(m_Story.quest);
    target = {quest.x, quest.y};
    label = L"E 이야기 진행";
    for (const auto* actor : m_Scene.FindAll<StoryActor>())
    {
        if (actor->marker == 0 && actor->IsVisible())
        {
            target = actor->WorldPosition();
            break;
        }
    }
    double nearest = std::numeric_limits<double>::max();
    auto select = [&](const Actor& actor)
    {
        const double distance = std::hypot(actor.X() - m_Player->X(), actor.Y() - m_Player->Y());
        if (actor.IsVisible() && distance < nearest)
        {
            nearest = distance;
            target = actor.WorldPosition();
        }
    };
    if (quest.task == StoryTask::Festival)
    {
        if (StoryBits(m_Story.festivalTalkMask) < 3)
        {
            label = L"E 주요 주민 대화";
            for (const auto* citizen : m_Scene.FindAll<CitizenActor>())
            {
                if ((m_Story.festivalTalkMask & (1 << citizen->state.slot)) == 0)
                {
                    select(*citizen);
                }
            }
        }
        else if (!m_Village.festivalSupported)
        {
            label = L"시장 · 3 축제 기부";
            for (const auto* site : m_Scene.FindAll<VillageSiteActor>())
            {
                if (site->site == 0)
                {
                    select(*site);
                }
            }
        }
    }
    else if ((quest.task == StoryTask::Rescue && StoryBits(m_Story.objectiveMask) < 4) ||
             (quest.task == StoryTask::Evidence && !m_Story.informed) ||
             (quest.task == StoryTask::Retreat && StoryBits(m_Story.objectiveMask) < 3) ||
             (m_Story.quest == 6 && (m_Story.objectiveMask & 1) == 0))
    {
        label = quest.task == StoryTask::Rescue     ? L"E 주민 구조"
                : quest.task == StoryTask::Evidence ? L"E 증거 조사"
                                                    : L"E 경유 지점";
        for (const auto* actor : m_Scene.FindAll<StoryActor>())
        {
            if (actor->marker > 0 && actor->marker < 7 &&
                (m_Story.objectiveMask & (1 << (actor->marker - 1))) == 0)
            {
                select(*actor);
            }
        }
    }
    else if (quest.task == StoryTask::Combat && m_Story.combatKills < (m_Story.quest == 28 ? 3 : 2))
    {
        label = L"전투 목표 · 적 처치";
        if (m_Story.quest == 6)
        {
            target = {LevelOne::InvitationWaypointX, LevelOne::CapitalY};
            label = L"성도로 가는 길 · 적 처치";
        }
        for (const auto* enemy : m_Scene.FindAll<Enemy>())
        {
            if (enemy->health > 0 &&
                (m_Story.quest == 6 ? LevelOne::OnInvitationRoute(enemy->X(), enemy->Y())
                                    : std::hypot(enemy->X() - quest.x, enemy->Y() - quest.y) < 12))
            {
                select(*enemy);
            }
        }
    }
    else if (quest.task == StoryTask::Choice)
    {
        label = L"4·5·6 이야기 선택";
    }
    else if (quest.task == StoryTask::Dragon)
    {
        label = m_Story.quest == 30        ? L"E 발리스타 사격"
                : m_Story.dragonHealth > 0 ? L"드래곤 · 접근 후 자동 공격"
                                           : L"E 노출된 목";
        if (m_Story.quest != 30 && m_Story.dragonHealth > 0)
        {
            for (const auto* actor : m_Scene.FindAll<StoryActor>())
            {
                if (actor->marker == 7)
                {
                    select(*actor);
                }
            }
        }
    }
    return true;
}

void World::DrawQuestDirection(Renderer& r)
{
    Position2D target;
    std::wstring label;
    if (!QuestNavigationTarget(target, label))
    {
        return;
    }
    const double distance = std::hypot(target.x - m_Player->X(), target.y - m_Player->Y());
    const Point feet = Project(m_Player->X(), m_Player->Y());
    const Point destination = Project(target.x, target.y);
    const float zoom = m_Zoom;
    const Point center{feet.x, feet.y + 25 * zoom};
    const float dx = destination.x - feet.x;
    const float dy = destination.y - feet.y;
    const float length = std::hypot(dx, dy);
    const Color gold{1.0f, 0.79f, 0.35f, 1, 0};
    const Color dark{0.06f, 0.08f, 0.09f, 0.95f, 0};
    if (length > 0.1f)
    {
        const Point direction{dx / length, dy / length};
        const Point sideways{-direction.y, direction.x};
        auto arrow = [&](float size, Color color)
        {
            auto point = [&](float forward, float side)
            {
                return Point{center.x + (direction.x * forward + sideways.x * side) * size * zoom,
                             center.y + (direction.y * forward + sideways.y * side) * size * zoom};
            };
            r.Polygon({point(15, 0), point(-9, 9), point(-3, 0), point(-9, -9)}, color);
        };
        arrow(1.2f, dark);
        arrow(1.0f, distance < 1.8 ? Color{0.53f, 0.93f, 0.73f, 1, 0} : gold);
    }
    else
    {
        r.Ellipse(center, 6 * zoom, 6 * zoom, gold);
        r.Ellipse(center, 3 * zoom, 3 * zoom, dark);
    }
    const std::wstring text =
        label + L" · " + std::to_wstring(static_cast<int>(std::ceil(distance))) + L"타일";
    r.Text(feet.x - 88 * zoom, feet.y + 52 * zoom, text, gold);
}
