#pragma once
#include <cmath>

// Level-specific encounter rules only. Actors and character growth live elsewhere.
struct LevelOne
{
    static constexpr double SafeRadius = 14.5;
    static constexpr double GardenX = 0.0;
    static constexpr double GardenY = 18.0;
    static constexpr double GardenClearRadius = 4.5;

    static bool IsSafe(double x, double y, double margin = 0.0)
    {
        return std::hypot(x, y) < SafeRadius + margin ||
               std::hypot(x - GardenX, y - GardenY) < GardenClearRadius + margin;
    }

    static constexpr double BossX = 32.0;
    static constexpr double BossY = 0.0;
    static constexpr int BossKills = 12;
    float spawnTimer = 1.0f;
    bool bossSpawned = false;
    bool cleared = false;
};