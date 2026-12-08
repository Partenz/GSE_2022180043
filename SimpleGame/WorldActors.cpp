#include "stdafx.h"
#include "World.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <cmath>
#include <utility>

NPCActor::NPCActor(World& world,
                   double x,
                   double y,
                   Color actorCoat,
                   std::wstring actorName,
                   std::wstring dialogue,
                   int patrol)
    : WorldActor(world), coat(actorCoat), name(std::move(actorName)), line(std::move(dialogue))

{
    SetLocalPosition(x, y);
    drawOrder = 2;
    updateOrder = 10;
    tickEnabled = patrol >= 0;
}

void NPCActor::Update(float dt)
{
    life.Update(*this, m_World, dt);
    UpdateVisual(dt);
}

void NPCActor::Draw(Renderer& renderer) const
{
    ArtDrawRequest model;
    model.asset = appearanceId;
    model.origin = m_World.Project(X(), Y());
    model.zoom = m_World.m_Zoom;
    model.yaw = visualYaw;
    model.instance = Id();
    model.animation = visualAnimation;
    // Non-ticking shopkeepers still breathe, without changing state during either draw pass.
    if (!tickEnabled && !life.enabled)
    {
        model.animation.time = m_World.m_Time;
    }
    if (renderer.DrawArtAsset(model))
    {
        return;
    }
    m_World.DrawPerson(renderer, X(), Y(), coat, false);
}

void NPCActor::Interact()
{
    m_World.m_Dialog = Id();
    ++m_World.m_Player->progress.life.conversations;
}

void NPCActor::TakeDamage(float amount)
{
    life.state.health = (std::max)(m_Essential ? 1.0f : 0.0f, life.state.health - amount);
    if (life.state.health == 0.0f)
    {
        SetVisible(false);
        if (m_World.m_Dialog == Id())
        {
            m_World.m_Dialog = 0;
        }
        m_World.m_SaveRequested = true;
    }
}

void NPCActor::AssignResidence(HouseActor& house, const char* village, int number)
{
    residenceId = house.Id();
    residence = house.WorldPosition();
    villageId = village;
    homeNumber = number;
    const int recipeIndex = number - 1;
    appearanceId = villageId + "_" + (recipeIndex < 10 ? "0" : "") + std::to_string(recipeIndex);
    residenceName = std::wstring(villageId == "erdin" ? L"에르딘 " : L"발테른 ") +
                    std::to_wstring(number) + L"번 주택";
    house.residentId = Id();
    house.residentName = name;
    house.villageId = village;
    house.number = number;
    life.enabled = tickEnabled;
    if (life.enabled)
    {
        life.Configure(*this);
    }
    if (life.enabled)
    {
        tickEnabled = false;
    } // World::UpdateVillage ticks daily life exactly once.
}

void NPCActor::AssignCastleResidence(Actor& castle, int recipeIndex)
{
    m_Essential = true;
    residenceId = castle.Id();
    residence = castle.WorldPosition();
    villageId = "valtern";
    appearanceId =
        "valtern_" + std::string(recipeIndex < 10 ? "0" : "") + std::to_string(recipeIndex);
    homeNumber = 0;
    residenceName = L"발테른 성채";
    tickEnabled = true;
    life.enabled = true;
    life.Configure(*this);
    tickEnabled = false;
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

bool HouseActor::CanInteract() const
{
    return residentId != 0;
}

std::wstring HouseActor::InteractionLabel() const
{
    return L"E " + residentName + L"의 집";
}

void HouseActor::Interact()
{
    m_World.m_ObjectTitle = std::wstring(villageId == "erdin" ? L"에르딘 " : L"발테른 ") +
                            std::to_wstring(number) + L"번 주택";
    m_World.m_ObjectMessage = L"이 집에는 " + residentName + L" 님이 살고 있습니다.";
}

HearthActor::HearthActor(World& world) : WorldActor(world)
{
    SetLocalPosition(1, 3);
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
        const double half = prop == Prop::VolcanicRidge ? 0.8 : 0.5;
        SetCollisionBox(half, half);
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
