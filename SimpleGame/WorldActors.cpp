#include "stdafx.h"
#include "World.h"
#include <cmath>
#include <utility>

NPCActor::NPCActor(World& world,
                   double x,
                   double y,
                   Color actorCoat,
                   std::wstring actorName,
                   std::wstring dialogue,
                   int patrol)
    : WorldActor(world), coat(actorCoat), name(std::move(actorName)), line(std::move(dialogue)),
      m_Home{x, y}, m_Patrol(patrol)
{
    SetLocalPosition(x, y);
    drawOrder = 2;
    updateOrder = 10;
    tickEnabled = patrol >= 0;
}

void NPCActor::Update(float dt)
{
    // Patrol offsets are local: moving the village parent moves its NPCs too.
    if (m_World.m_Dialog == Id())
    {
        return;
    }
    if (m_Patrol == 0)
    {
        SetLocalPosition(m_Home.x, m_Home.y + std::sin(m_World.m_Time * 0.28) * 0.65);
    }
    if (m_Patrol == 1)
    {
        SetLocalPosition(m_Home.x + std::sin(m_World.m_Time * 0.22) * 0.7, m_Home.y);
    }
    if (m_Patrol == 2)
    {
        SetLocalPosition(m_Home.x, m_Home.y + std::sin(m_World.m_Time * 0.18) * 0.7);
    }
}

void NPCActor::Draw(Renderer& renderer) const
{
    m_World.DrawPerson(renderer, X(), Y(), coat, false);
}

void NPCActor::Interact()
{
    m_World.m_Dialog = Id();
    ++m_World.m_Player->progress.life.conversations;
}

HouseActor::HouseActor(World& world, double x, double y, Color actorRoof)
    : WorldActor(world), roof(actorRoof)
{
    SetLocalPosition(x, y);
    drawOrder = 1;
    depthOffset = 1.8;
    drawHalfSize = {1.15, 0.95};
    SetCollisionBox(1.35, 1.15);
    occludesPlayer = true;
}

void HouseActor::Draw(Renderer& renderer) const
{
    m_World.DrawHouse(renderer, *this);
}

HearthActor::HearthActor(World& world) : WorldActor(world)
{
    SetLocalPosition(3, 3);
    SetCollisionCircle(0.65);
    drawOrder = 3;
    occludesPlayer = true;
}

void HearthActor::Draw(Renderer& renderer) const
{
    m_World.DrawHearth(renderer, *this);
}

PropActor::PropActor(World& world, std::int64_t x, std::int64_t y, Prop type, float shade)
    : WorldActor(world), tileX(x), tileY(y), prop(type), tint(shade)
{
    if (World::IsSolid(prop))
    {
        SetCollisionBox(0.5, 0.5);
    }
    occludesPlayer = true;
}

void PropActor::Draw(Renderer& renderer) const
{
    if (CanInteract())
    {
        m_World.DrawObject(renderer, tileX, tileY, prop, X(), Y());
    }
    else
    {
        m_World.DrawProp(renderer, X(), Y(), prop, tint);
    }
}

bool PropActor::CanInteract() const
{
    return World::IsInteractable(prop);
}

void PropActor::Interact()
{
    m_World.UseObject(tileX, tileY, prop);
}

std::wstring PropActor::InteractionLabel() const
{
    return std::wstring(L"E / ") + World::ObjectName(prop) +
           (m_World.ObjectUsed(tileX, tileY) ? L" (확인)" : L"");
}

TerrainChunkActor::TerrainChunkActor(World& world, std::int64_t chunkX, std::int64_t chunkY)
    : WorldActor(world), cx(chunkX), cy(chunkY)
{
    SetLocalPosition(static_cast<double>(cx * TerrainChunkSize),
                     static_cast<double>(cy * TerrainChunkSize));
    layer = RenderLayer::Terrain;
}

void TerrainChunkActor::Draw(Renderer& renderer) const
{
    m_World.DrawTerrain(renderer, *this);
}

WorldEffectsActor::WorldEffectsActor(World& world) : WorldActor(world)
{
    layer = RenderLayer::GroundEffects;
}

void WorldEffectsActor::Draw(Renderer& renderer) const
{
    m_World.DrawWorldEffects(renderer);
}

HUDActor::HUDActor(World& world) : WorldActor(world)
{
    layer = RenderLayer::UI;
}

void HUDActor::Draw(Renderer& renderer) const
{
    m_World.DrawHUD(renderer);
    m_World.DrawCombatHUD(renderer);
    m_World.DrawStoryHUD(renderer);
}
