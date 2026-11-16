#pragma once
#include "WorldActor.h"

class NPCActor;

class Enemy : public WorldActor
{
public:

    explicit Enemy(World& world);
    void Update(float dt) override;
    void Draw(Renderer& renderer) const override;
    float health = 30.0f;
    float maxHealth = 30.0f;
    float attackTimer = 1.0f;
    float windup = 0.0f;
    float hitFlash = 0.0f;
    bool boss = false;
    bool fast = false;
    int species = 0; // wolf, boar, spine wolf, spider, wyvern, lizard, fire eater

private:

    NPCActor* FindNpcTarget(double searchRadius) const;
    ActorId m_TargetId = 0;
};
