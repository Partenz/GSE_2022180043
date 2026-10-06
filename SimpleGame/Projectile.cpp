#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>

Projectile::Projectile(World& world) : WorldActor(world)
{
    drawOrder = 7;
    updateOrder = 20;
    tickEnabled = true;
}

void Projectile::Update(float dt)
{
    if (m_World.m_Player->progress.dead)
    {
        return;
    }
    auto& shot = *this;
    double distance = (std::min)(static_cast<double>(shot.remaining), 13.0 * dt);
    while (distance > 0.0 && shot.remaining > 0.0f)
    {
        const double step = (std::min)(0.12, distance);
        shot.Translate(shot.dx * step, shot.dy * step);

        shot.remaining -= static_cast<float>(step);
        distance -= step;
        if (!m_World.Walkable(shot.X(), shot.Y()))
        {
            shot.remaining = 0.0f;
            break;
        }

        if (m_World.HitStoryDragon(shot.X(), shot.Y(), shot.damage))
        {
            shot.remaining = 0;
            break;
        }
        for (auto* actor : m_World.m_Scene.FindAll<Enemy>())
        {
            auto& enemy = *actor;
            if (enemy.health > 0.0f &&
                std::hypot(shot.X() - enemy.X(), shot.Y() - enemy.Y()) < (enemy.boss ? 0.85 : 0.48))
            {
                enemy.health -= shot.damage * (enemy.species == 5 ? 0.55f : 1.0f);
                enemy.hitFlash = 0.12f;
                shot.remaining = 0.0f;
                ++m_World.m_Player->progress.life.hits;
                break;
            }
        }
    }

    if (remaining <= 0.0f)
    {
        Destroy();
    }
}

void Projectile::Draw(Renderer& r) const
{
    const float z = m_World.m_Zoom;
    const Point tip = m_World.Project(X(), Y(), 15);
    r.Line(m_World.Project(X() - dx * 0.35, Y() - dy * 0.35, 15),
           tip,
           3 * z,
           {0.56f, 0.90f, 1.0f, 0.9f, 2.5f});
    r.Ellipse(tip, 4 * z, 3 * z, {0.90f, 0.98f, 1.0f, 1.0f, 3.5f});
}
