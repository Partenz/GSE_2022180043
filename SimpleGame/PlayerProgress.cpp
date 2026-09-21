#include "stdafx.h"
#include "PlayerProgress.h"
#include <algorithm>
#include <cmath>

float PlayerProgress::MaxHealth() const
{
    return 100.0f + (level - 1) * 12.0f;
}

float PlayerProgress::Damage() const
{
    return 12.0f + (level - 1) * 2.0f + weaponRank * 4.0f;
}

float PlayerProgress::Cooldown() const
{
    return (std::max)(0.20f,
                      0.95f * std::pow(0.91f, static_cast<float>(level - 1)) *
                          std::pow(0.97f, static_cast<float>(weaponRank)));
}

float PlayerProgress::AttackRange() const
{
    return (std::min)(7.5f, 6.0f + (level - 1) * 0.08f);
}

float PlayerProgress::MagnetRange() const
{
    return (std::min)(5.0f, 3.0f + (level - 1) * 0.15f);
}

int PlayerProgress::ExperienceRequired() const
{
    return 20 + (level - 1) * 15;
}
