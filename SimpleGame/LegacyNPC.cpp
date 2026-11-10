#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>

LegacyNPC::LegacyNPC(World& world) : NPCActor(world, 0, 0, {0.38f, 0.55f, 0.65f}, L"", L"")
{
    drawOrder = 8;
}

void LegacyNPC::Update(float dt)
{
    personalAge = (std::min)(500000.0f, personalAge + dt);
}

std::wstring LegacyNPC::Dialogue() const
{
    return line + L"\n새 삶의 목표: " +
           (record.kills > record.objectsUsed ? L"싸움이 남긴 흔적 이해하기"
                                              : L"내 삶의 의미 찾기") +
           L" · 깨달음 " + std::to_wstring(static_cast<int>(personalAge / 30)) +
           L"\n이전 사람의 흔적을 받았지만, 나는 나의 시간을 살아갑니다.";
}

void LegacyNPC::Draw(Renderer& renderer) const
{
    const float z = m_World.m_Zoom;
    ArtDrawRequest model;
    model.asset = "file:LowPolyWorld/NPC/LegacySpirit/LegacySpirit";
    model.origin = m_World.Project(X(), Y());
    model.zoom = z;
    model.yaw = 2.0f;
    model.opacity = 0.89f;
    model.heightOffset = 9.0f + 2.5f * std::sin(m_World.m_Time * 1.8f + generation * 0.61f);
    float markerHeight = model.heightOffset + 69.0f;
    if (!renderer.DrawArtAsset(model))
    {
        const bool collector = record.objectsUsed + record.pickups > record.kills * 2;
        m_World.DrawPerson(renderer,
                           X(),
                           Y(),
                           collector ? Color{0.38f, 0.55f, 0.65f} : Color{0.53f, 0.45f, 0.65f},
                           false);
        markerHeight = 54.0f;
    }
    const Point mark = m_World.Project(X(), Y(), markerHeight);
    renderer.Polygon({{mark.x, mark.y - 6 * z},
                      {mark.x + 5 * z, mark.y},
                      {mark.x, mark.y + 6 * z},
                      {mark.x - 5 * z, mark.y}},
                     {0.58f, 0.83f, 1.0f, 1.0f, 2.0f});
}
