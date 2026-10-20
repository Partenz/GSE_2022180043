#pragma once
#include <cmath>

// Level-specific encounter rules only. Actors and character growth live elsewhere.
struct LevelOne
{
    static constexpr int ResidentsPerTown = 30;
    static constexpr int CitizenNavigationExtent = 40;
    static constexpr int CitizenNavigationCellLimit =
        (CitizenNavigationExtent * 2 + 1) * (CitizenNavigationExtent * 2 + 1);
    static constexpr double WalkSpeed = 3.5;
    static constexpr double RunSpeed = 6.0;
    static constexpr double TownTravelSeconds = 20.0;
    static constexpr double SafeRadius = 23.0;
    static constexpr double FacilityScale = SafeRadius / 14.5;
    static constexpr double GardenWidth = 4.8 * FacilityScale;
    static constexpr double GardenDepth = 5.0 * FacilityScale;
    static constexpr double MarketX = 8.0;
    static constexpr double MarketY = 2.0;
    static constexpr double MarketWidth = 7.0 * FacilityScale;
    static constexpr double MarketDepth = 6.5 * FacilityScale;
    static constexpr int GardenRows = 8;
    static constexpr int GardenPlantsPerBed = 10;
    static constexpr int MarketSideStallRows = 3;
    static constexpr int MarketStallCount = MarketSideStallRows * 2 + 4;
    static constexpr double MarketStallOffsetX = MarketWidth / 2 - 1.55;
    static constexpr double MarketStallPitch = 3.7;
    static constexpr double MarketEndOffsetX = 1.5;
    static constexpr double MarketEndOffsetY = MarketDepth / 2 - 1.05;
    static constexpr double GardenX = 0.0;
    static constexpr double GardenY = 30.0;
    static constexpr double GardenClearRadius = 4.5 * FacilityScale;
    static constexpr double ForestBoundaryX = 0.0;
    static constexpr double ForestBoundaryY = -32.0;
    static constexpr double HuntingX = 30.0;
    static constexpr double CapitalWallExtent = 25.0;
    // Twenty seconds of normal walking from Erdin's edge to Valtern's west gate.
    static constexpr double CapitalX =
        SafeRadius + WalkSpeed * TownTravelSeconds + CapitalWallExtent;
    static constexpr double CapitalY = 0.0;
    static constexpr double CapitalExtent = 27.5;
    static constexpr double CastleCourtX = CapitalX;
    static constexpr double CastleCourtY = CapitalY - 4.0;
    static constexpr double InvitationWaypointX = (SafeRadius + CapitalX - CapitalWallExtent) / 2;

    static bool InCapital(double x, double y, double margin = 0.0)
    {
        return std::abs(x - CapitalX) < CapitalExtent + margin &&
               std::abs(y - CapitalY) < CapitalExtent + margin;
    }

    static bool OnInvitationRoute(double x, double y)
    {
        return x >= SafeRadius && x <= CapitalX - CapitalWallExtent &&
               std::abs(y - CapitalY) < 12.0;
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
