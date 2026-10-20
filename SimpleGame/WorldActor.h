#pragma once
#include "Actor.h"
#include "ArtAsset.h"
#include <cmath>
class World;

class WorldActor : public Actor
{
public:

    explicit WorldActor(World& world) : m_World(world)
    {
        drawable = true;
    }

    // Called by the simulation, never by Draw: the minimap shares the same pose.
    void UpdateVisual(float dt)
    {
        const auto position = WorldPosition();
        if (m_VisualInitialized && dt > 0)
        {
            const double dx = position.x - m_VisualPosition.x;
            const double dy = position.y - m_VisualPosition.y;
            const double speed = std::hypot(dx, dy) / dt;
            visualAnimation.Play(speed > 4 ? "Run" : speed > 0.02 ? "Walk" : "Idle");
            if (speed > 0.02)
            {
                visualYaw = static_cast<float>(std::atan2(dy, dx) + 1.5707963267948966);
            }
        }
        m_VisualInitialized = true;
        m_VisualPosition = position;
        visualAnimation.Update(dt);
    }

    Art::AnimationPlayer visualAnimation;
    float visualYaw = 0;

protected:

    World& m_World;

private:

    Position2D m_VisualPosition;
    bool m_VisualInitialized = false;
};
