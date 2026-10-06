#include "stdafx.h"
#include "World.h"
#include <cmath>
#include <algorithm>

StoryActor::StoryActor(World& world, int index) : WorldActor(world), marker(index)
{
    drawOrder = index == 7 ? 6 : 3;
    SetVisible(false);
}

bool StoryActor::CanInteract() const
{
    if (!IsVisible() || marker == 7 || m_World.m_Story.failed)
    {
        return false;
    }
    if (m_World.m_Story.quest == 0)
    {
        return StoryBits(m_World.m_Story.festivalTalkMask) >= 3 &&
               m_World.m_Village.festivalSupported;
    }
    return true;
}

void StoryActor::Interact()
{
    m_World.StoryInteract(marker);
}

std::wstring StoryActor::InteractionLabel() const
{
    const int quest = m_World.m_Story.quest;
    if (marker > 0 && quest == 2)
    {
        const wchar_t* people[] = {L"수레에 갇힌 주민",
                                   L"불타는 주택의 주민",
                                   L"부상 노인",
                                   L"막힌 골목의 주민",
                                   L"시장 상인",
                                   L"습격당한 주민"};
        return L"E · " + std::wstring(people[marker - 1]);
    }
    if (quest == 3)
    {
        return L"E · 낯선 청년 구조";
    }
    if (quest == 10)
    {
        return L"E · 가렌의 진술";
    }
    if (quest == 14)
    {
        return L"E · 루메아";
    }
    if (quest == 30)
    {
        return L"E · 발리스타 사격";
    }
    if (quest == 32)
    {
        return L"E · 노출된 목";
    }
    return marker == 0 ? L"E · 이야기 목표" : L"E · 구조 / 조사";
}

void StoryActor::Draw(Renderer& r) const
{
    const Point p = m_World.Project(X(), Y());
    const float z = m_World.m_Zoom;
    const int quest = m_World.m_Story.quest;
    if (marker == 7)
    {
        const bool remains = quest >= 38;
        const bool dead = quest >= 33;
        const float heat = quest == 32 ? 3.0f : 0.6f;
        const Color scales = remains ? Color{0.77f, 0.74f, 0.64f} : Color{0.32f, 0.09f, 0.07f};
        const float wing =
            quest == 30 || quest < 4 ? 45.0f + 12.0f * std::sin(m_World.m_Time * 2) : 12.0f;
        r.Ellipse({p.x, p.y - 25 * z}, 65 * z, 26 * z, scales);
        r.Polygon({{p.x - 18 * z, p.y - 34 * z},
                   {p.x - 125 * z, p.y - (35 + wing) * z},
                   {p.x - 76 * z, p.y - 6 * z}},
                  scales);
        r.Polygon({{p.x + 18 * z, p.y - 34 * z},
                   {p.x + 125 * z, p.y - (35 + wing) * z},
                   {p.x + 76 * z, p.y - 6 * z}},
                  scales);
        r.Line({p.x - 52 * z, p.y - 19 * z}, {p.x - 96 * z, p.y + 18 * z}, 12 * z, scales);
        r.Ellipse({p.x + 53 * z, p.y - 43 * z}, 27 * z, 17 * z, scales);
        for (int i = 0; i < 4; ++i)
        {
            r.Polygon({{p.x + (38 + i * 11) * z, p.y - 51 * z},
                       {p.x + (43 + i * 11) * z, p.y - 76 * z},
                       {p.x + (48 + i * 11) * z, p.y - 51 * z}},
                      {0.64f, 0.53f, 0.37f});
        }
        if (!dead)
        {
            r.Ellipse({p.x + 65 * z, p.y - 46 * z}, 4 * z, 3 * z, {1, 0.6f, 0.1f, 1, heat});
            if (m_World.m_Story.WeakSpotOpen())
            {
                r.Line({p.x + 20 * z, p.y - 23 * z},
                       {p.x + 46 * z, p.y - 37 * z},
                       6 * z,
                       {1, 0.7f, 0.35f, 1, heat + 1});
            }
        }
        r.Text(p.x - 55 * z,
               p.y + 35 * z,
               remains ? L"아르카디온의 유해" : L"아르카디온",
               {0.95f, 0.77f, 0.5f});
        if (quest >= 30 && quest <= 32)
        {
            if (m_World.m_Story.attackClock < 4.5f)
            {
                m_World.Diamond(r,
                                m_World.m_Story.attackPattern == 1 ? LevelOne::BossX
                                                                   : m_World.m_Story.dangerX,
                                m_World.m_Story.attackPattern == 1 ? 0 : m_World.m_Story.dangerY,
                                m_World.m_Story.attackPattern == 1 ? 3.4f : 2.4f,
                                {1, 0.15f, 0.05f, 0.35f});
            }
            const float safe = (std::max)(2.2f, 6.0f - m_World.m_Story.elapsed * 0.025f);
            if (quest == 32)
            {
                m_World.Diamond(r, LevelOne::BossX, 0, safe, {0.9f, 0.55f, 0.1f, 0.12f});
            }
            // Representative formation, not 300 full-AI soldiers.
            for (int i = 0; i < 8; ++i)
            {
                m_World.DrawPerson(r,
                                   LevelOne::BossX - 4 + (i % 4),
                                   3 + (i / 4) * 0.6,
                                   {0.35f, 0.39f, 0.45f},
                                   false);
            }
        }
        return;
    }
    const Color light =
        marker == 0 ? Color{1, 0.78f, 0.32f, 1, 1.5f} : Color{0.48f, 0.83f, 0.95f, 1, 1.0f};
    m_World.Diamond(r, X(), Y(), 0.32f, light);
    r.Line(p, {p.x, p.y - 32 * z}, 2 * z, light);
    r.Ellipse({p.x, p.y - 36 * z}, 5 * z, 5 * z, light);
    if (marker > 0 && (quest == 2 || quest >= 37))
    {
        m_World.DrawPerson(r, X(), Y(), {0.65f, 0.47f, 0.28f}, false);
    }
    if (marker == 0 && (quest == 3 || quest == 5 || quest == 7 || quest == 10 || quest == 20 ||
                        quest == 24 || quest == 26 || quest == 34))
    {
        m_World.DrawPerson(r, X(), Y(), {0.36f, 0.39f, 0.62f}, false);
        if (quest == 5 || quest == 24 || quest == 34)
        {
            m_World.DrawPerson(r, X() + 0.6, Y(), {0.58f, 0.24f, 0.26f}, false);
        }
    }
    if (marker == 0 && (quest == 14 || quest == 35))
    {
        r.Ellipse({p.x + 28 * z, p.y - 13 * z}, 16 * z, 8 * z, {0.91f, 0.94f, 0.91f});
        r.Line({p.x + 36 * z, p.y - 14 * z},
               {p.x + 45 * z, p.y - 36 * z},
               4 * z,
               {0.91f, 0.94f, 0.91f});
        r.Line({p.x + 45 * z, p.y - 36 * z},
               {p.x + 39 * z, p.y - 49 * z},
               2 * z,
               {0.7f, 0.92f, 1, 1, 2});
    }
    if (std::hypot(X() - m_World.m_Player->X(), Y() - m_World.m_Player->Y()) < 6)
    {
        r.Text(p.x - 55 * z, p.y - 48 * z, InteractionLabel(), light);
    }
}
