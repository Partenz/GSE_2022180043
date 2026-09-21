#include "stdafx.h"
#include "World.h"

LegacyNPC::LegacyNPC(World& world) : NPCActor(world, 0, 0, {0.38f, 0.55f, 0.65f}, L"", L"")
{
    drawOrder = 8;
}

void LegacyNPC::Draw(Renderer& renderer) const
{
    const bool collector = record.objectsUsed + record.pickups > record.kills * 2;
    m_World.DrawPerson(renderer,
                       X(),
                       Y(),
                       collector ? Color{0.38f, 0.55f, 0.65f} : Color{0.53f, 0.45f, 0.65f},
                       false);
    const Point mark = m_World.Project(X(), Y(), 54);
    const float z = m_World.m_Zoom;
    renderer.Polygon({{mark.x, mark.y - 6 * z},
                      {mark.x + 5 * z, mark.y},
                      {mark.x, mark.y + 6 * z},
                      {mark.x - 5 * z, mark.y}},
                     {0.58f, 0.83f, 1.0f, 1.0f, 2.0f});
}
