#pragma once
#include "Actor.h"
class World;

class WorldActor : public Actor
{
public:

    explicit WorldActor(World& world) : m_World(world)
    {
        drawable = true;
    }

protected:

    World& m_World;
};
