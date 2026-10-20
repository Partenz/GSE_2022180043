#include "stdafx.h"
#include "World.h"
#include <cmath>

PlayerActor::PlayerActor(World& world) : WorldActor(world)
{
    drawOrder = 4;
    updateOrder = 0;
    tickEnabled = true;
    SetLocalPosition(0.0, 2.5);
}

void PlayerActor::Update(float dt)
{
    if (progress.dead)
    {
        return;
    }
    progress.life.seconds += dt;
    if (progress.health <= progress.MaxHealth() * 0.3f)
    {
        progress.life.lowHealthSeconds += dt;
    }
    const Position2D before = WorldPosition();
    double dx = m_InputX + m_InputY;
    double dy = m_InputY - m_InputX;
    const double length = std::hypot(dx, dy);
    m_World.m_Moving = length > 0.0;
    if (m_World.m_Moving)
    {
        const double step = (m_Running ? LevelOne::RunSpeed : LevelOne::WalkSpeed) *
                            (m_World.m_Story.slowSeconds > 0 ? 0.5 : 1.0) * dt / length;
        m_World.MoveUnit(*this, dx * step, dy * step);
        m_World.m_Walk += dt * (m_Running ? 15.0f : 10.0f);
    }
    const double traveled = std::hypot(X() - before.x, Y() - before.y);
    progress.life.distance += traveled;
    if (m_Running && traveled > 0.001)
    {
        progress.life.runningSeconds += dt;
    }
    const double follow = 1.0 - std::exp(-8.0 * dt);
    m_World.m_CameraX += (X() - m_World.m_CameraX) * follow;
    m_World.m_CameraY += (Y() - m_World.m_CameraY) * follow;
    m_World.PrepareCombat(dt);
    UpdateVisual(dt);
}

void PlayerActor::Draw(Renderer& renderer) const
{
    ArtDrawRequest model;
    model.asset = "Hero_Adventurer";
    model.origin = m_World.Project(X(), Y());
    model.zoom = m_World.m_Zoom;
    model.yaw = visualYaw;
    model.instance = Id();
    model.animation = visualAnimation;
    model.opacity = progress.invulnerability > 0 && static_cast<int>(m_World.m_Time * 12) % 2 == 0
                        ? 0.45f
                        : 1.0f;
    if (renderer.DrawArtAsset(model))
    {
        return;
    }
    m_World.DrawPerson(renderer,
                       X(),
                       Y(),
                       progress.invulnerability > 0.0f &&
                               static_cast<int>(m_World.m_Time * 12) % 2 == 0
                           ? Color{0.92f, 0.73f, 0.62f}
                           : Color{0.31f, 0.53f, 0.51f},
                       true);
}
