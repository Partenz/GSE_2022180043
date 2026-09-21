#pragma once
#include "LifeRecord.h"

// Growth belongs to a character, independent of which level it inhabits.
struct PlayerProgress
{
    int level = 1;
    int experience = 0;
    int weaponRank = 0;
    float health = 100.0f;
    float shootTimer = 0.0f;
    float invulnerability = 0.0f;
    bool dead = false;
    LifeRecord life;
    float MaxHealth() const;
    float Damage() const;
    float Cooldown() const;
    float AttackRange() const;
    float MagnetRange() const;
    int ExperienceRequired() const;
};
