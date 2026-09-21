#pragma once
#include "WorldActor.h"

enum class DropKind
{
    Soul,
    Heal,
    Upgrade
};

class Loot : public WorldActor
{
public:

    Loot(World& world, double x, double y, DropKind kind, int amount);
    void Update(float dt) override;
    void Draw(Renderer& renderer) const override;
    DropKind kind;
    int amount;
    float age = 0.0f;
};
