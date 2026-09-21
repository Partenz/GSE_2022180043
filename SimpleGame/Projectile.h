#pragma once
#include "WorldActor.h"

class Projectile : public WorldActor
{
public:

    explicit Projectile(World& world);
    void Update(float dt) override;
    void Draw(Renderer& renderer) const override;
    double dx = 0.0;
    double dy = 0.0;
    float remaining = 0.0f;
    float damage = 0.0f;
};
