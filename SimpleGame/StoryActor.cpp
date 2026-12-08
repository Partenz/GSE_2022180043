#include "stdafx.h"
#include "World.h"
#include "DragonVisual.h"
#include <cmath>
#include <algorithm>

StoryActor::StoryActor(World& world, int index) : WorldActor(world), marker(index)
{
    drawOrder = index == 7 ? 6 : 3;
    occludesPlayer = index == 7;
    SetVisible(false);
}

bool StoryActor::CanInteract() const
{
    if (!IsVisible() || marker >= 7 || m_World.m_Story.failed)
    {
        return false;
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
    if (quest == 15 && marker > 0 && marker <= 4)
    {
        return L"E · 고대 석비 조사";
    }
    if (quest == 35)
    {
        return L"E · 루메아의 이별";
    }
    if (quest == 36)
    {
        return L"E · 귀환 명단 확인";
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
    auto drawHuman = [&](const char* asset, double x, double y, float yaw, Color coat)
    {
        ArtDrawRequest model;
        model.asset = asset;
        model.origin = m_World.Project(x, y);
        model.zoom = z;
        model.yaw = yaw;
        model.instance = Id();
        model.animation.time = m_World.m_Time + static_cast<float>(marker) * 0.37f;
        if (!r.DrawArtAsset(model))
        {
            m_World.DrawPerson(r, x, y, coat, false);
        }
    };
    const float faceCraterCenter = static_cast<float>(
        std::atan2(LevelOne::FirstfireCraterX - X(), Y() - LevelOne::FirstfireCraterY));
    if (marker >= FirstExpeditionMember)
    {
        const int member = marker - FirstExpeditionMember;
        drawHuman(member % 3 == 0 ? "valtern_09" : "valtern_00",
                  X(),
                  Y(),
                  faceCraterCenter,
                  {0.35f, 0.39f, 0.45f});
        return;
    }
    if (marker == Lumea)
    {
        ArtDrawRequest model;
        model.asset = "CrystalStag";
        model.origin = p;
        model.zoom = z;
        model.scale = 1.15f;
        model.yaw = quest == 35 ? faceCraterCenter : 2.1f;
        model.instance = Id();
        model.animation.time = m_World.m_Time;
        r.DrawArtAsset(model);
        return;
    }
    if (marker == 7)
    {
        const bool remains = quest >= 38;
        DragonVisual::Draw(r,
                           p,
                           z,
                           m_World.m_Time,
                           quest,
                           m_World.m_Story.WeakSpotOpen(),
                           m_World.Project(m_World.m_Player->X(), m_World.m_Player->Y()),
                           m_World.m_Player->X() + m_World.m_Player->Y() <= X() + Y());
        r.Text(p.x - 55 * z,
               p.y + 35 * z,
               remains ? L"아르카디온의 유해" : L"아르카디온",
               {0.95f, 0.77f, 0.5f});
        if (quest >= 30 && quest <= 32)
        {
            if (m_World.m_Story.attackClock < 4.5f)
            {
                m_World.Diamond(r,
                                m_World.m_Story.attackPattern == 1 ? X() : m_World.m_Story.dangerX,
                                m_World.m_Story.attackPattern == 1 ? Y() : m_World.m_Story.dangerY,
                                m_World.m_Story.attackPattern == 1 ? 3.4f : 2.4f,
                                {1, 0.15f, 0.05f, 0.35f});
            }
            const float safe = (std::max)(2.2f, 6.0f - m_World.m_Story.elapsed * 0.025f);
            if (quest == 32)
            {
                m_World.Diamond(r, X(), Y(), safe, {0.9f, 0.55f, 0.1f, 0.12f});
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
        const char* residents[] = {
            "erdin_24", "erdin_08", "erdin_22", "erdin_11", "erdin_01", "erdin_25"};
        drawHuman(residents[marker - 1], X(), Y(), 2.1f, {0.65f, 0.47f, 0.28f});
    }
    if (marker == 0)
    {
        const Color blueCoat{0.36f, 0.39f, 0.62f};
        const Color redCoat{0.58f, 0.24f, 0.26f};
        switch (quest)
        {
        case 34:
            drawHuman("valtern_09", X() - 1.0, Y() + 0.5, faceCraterCenter, redCoat);
            drawHuman("valtern_05", X(), Y(), faceCraterCenter, blueCoat);
            break;
        case 5:
        case 24:
            drawHuman("valtern_04", X() + 0.9, Y(), 2.1f, redCoat);
            [[fallthrough]];
        case 3:
        case 26:
            drawHuman("valtern_05", X(), Y(), 2.1f, blueCoat);
            break;
        case 7:
        case 20:
            drawHuman("valtern_04", X(), Y(), 2.1f, redCoat);
            break;
        case 10:
            drawHuman("erdin_00", X(), Y(), 2.1f, blueCoat);
            break;
        }
    }
    if (std::hypot(X() - m_World.m_Player->X(), Y() - m_World.m_Player->Y()) < 6)
    {
        r.Text(p.x - 55 * z, p.y - 48 * z, InteractionLabel(), light);
    }
}
