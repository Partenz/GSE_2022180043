#pragma once

// Level-specific encounter rules only. Actors and character growth live elsewhere.
struct LevelOne
{
    static constexpr double SafeRadius = 6.5;
    static constexpr double BossX = 18.0;
    static constexpr double BossY = 0.0;
    static constexpr int BossKills = 12;
    float spawnTimer = 1.0f;
    bool bossSpawned = false;
    bool cleared = false;
};