#pragma once
#include <cmath>

// Level-specific encounter rules only. Actors and character growth live elsewhere.
struct LevelOne
{
    static constexpr double SafeRadius = 14.5;
    static constexpr double GardenX = 0.0;
    static constexpr double GardenY = 18.0;
    static constexpr double GardenClearRadius = 4.5;
    static constexpr double ForestBoundaryX = 0.0;
    static constexpr double ForestBoundaryY = -20.0;
    static constexpr double CapitalX = 96.0;
    static constexpr double CapitalY = 0.0;
    static constexpr double CapitalExtent = 17.5;
    static constexpr double CastleCourtX = CapitalX;
    static constexpr double CastleCourtY = CapitalY - 4.0;
    static constexpr double InvitationWaypointX = 48.0;

    static bool InCapital(double x, double y, double margin = 0.0)
    {
        return std::abs(x - CapitalX) < CapitalExtent + margin &&
               std::abs(y - CapitalY) < CapitalExtent + margin;
    }

    static bool OnInvitationRoute(double x, double y)
    {
        return x >= 20.0 && x <= CapitalX - CapitalExtent && std::abs(y - CapitalY) < 12.0;
    }

    static bool IsSafe(double x, double y, double margin = 0.0)
    {
        return std::hypot(x, y) < SafeRadius + margin ||
               std::hypot(x - GardenX, y - GardenY) < GardenClearRadius + margin ||
               InCapital(x, y, margin);
    }

    static constexpr double BossX = 32.0;
    static constexpr double BossY = 0.0;
    static constexpr int BossKills = 12;
    float spawnTimer = 1.0f;
    bool bossSpawned = false;
    bool cleared = false;
};
