#pragma once
#include <algorithm>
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
    static constexpr double ErdinEastExitX = 23.0;
    static constexpr double FacilityScale = 23.0 / 14.5;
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
    static constexpr double ForestTracksY = -45.0;
    static constexpr double ForestEncounterY = -56.0;
    static constexpr double SilverwoodY = -66.0;
    static constexpr double SilverSpringY = -76.0;
    static constexpr double ForestSanctuaryY = -86.0;
    static constexpr double PrimalAltarX = 12.0;
    static constexpr double PrimalAltarCourtY = ForestSanctuaryY;
    static constexpr double PrimalAltarY = PrimalAltarCourtY - 5.25;
    static constexpr double PrimalAltarEntranceY = PrimalAltarCourtY + 8.0;
    static constexpr double DragonNestX = 28.0;
    static constexpr double DragonNestY = -111.0;
    static constexpr double DragonNestRadius = 9.0;
    static constexpr double DragonSpineX = 45.0;
    static constexpr double DragonSpineY = -119.0;
    static constexpr double FirstfireCraterX = 53.0;
    static constexpr double FirstfireCraterY = -146.0;
    static constexpr double FirstfireCraterRadius = 23.0;
    static constexpr double CraterEntranceX = 46.0;
    static constexpr double CraterEntranceY = -127.0;
    static constexpr double ArcadionBattleRadius = 12.0;
    static constexpr double BallistaX = FirstfireCraterX - 3.0;
    static constexpr double HuntingX = 30.0;
    static constexpr double CapitalWallExtent = 25.0;
    // Twenty seconds of normal walking from Erdin's edge to Valtern's west gate.
    static constexpr double CapitalX =
        ErdinEastExitX + WalkSpeed * TownTravelSeconds + CapitalWallExtent;
    static constexpr double CapitalY = 0.0;
    static constexpr double CapitalExtent = 27.5;
    static constexpr double CastleCourtX = CapitalX;
    static constexpr double CastleCourtY = CapitalY - 4.0;
    static constexpr double InvitationWaypointX =
        (ErdinEastExitX + CapitalX - CapitalWallExtent) / 2;

    struct MapPoint
    {
        double x;
        double y;
    };

    static constexpr MapPoint ArcadionTrail[] = {
        {PrimalAltarX, PrimalAltarEntranceY},
        {22.0, PrimalAltarEntranceY},
        {22.0, -100.0},
        {DragonNestX, DragonNestY},
        {DragonSpineX, DragonSpineY},
        {CraterEntranceX, CraterEntranceY},
        {FirstfireCraterX, FirstfireCraterY},
    };

    // Relative to the court center, in evidence ID order.
    static constexpr MapPoint PrimalAltarRecords[] = {
        {-5.1, -2.8}, {5.1, -2.8}, {-5.1, 2.8}, {5.1, 2.8}};

    static constexpr MapPoint ErdinBoundary[] = {
        {-29, -7}, {-25, -16}, {-20, -24}, {-8, -27}, {7, -25}, {21, -24},
        {25, -13}, {ErdinEastExitX, 0}, {24, 13}, {15, 18}, {3, 17},
        {-11, 19}, {-23, 16}, {-28, 10}, {-26, 2}};

    static double SegmentDistanceSquared(double x, double y, MapPoint start, MapPoint end)
    {
        const double dx = end.x - start.x;
        const double dy = end.y - start.y;
        const double t = std::clamp(((x - start.x) * dx + (y - start.y) * dy) /
                                        (dx * dx + dy * dy),
                                    0.0, 1.0);
        const double offsetX = x - (start.x + t * dx);
        const double offsetY = y - (start.y + t * dy);
        return offsetX * offsetX + offsetY * offsetY;
    }

    static bool InErdin(double x, double y, double margin = 0.0)
    {
        if (x < -29 - margin || x > 25 + margin || y < -27 - margin || y > 19 + margin)
        {
            return false;
        }
        bool inside = false;
        MapPoint start = ErdinBoundary[sizeof(ErdinBoundary) / sizeof(ErdinBoundary[0]) - 1];
        for (const MapPoint end : ErdinBoundary)
        {
            if (margin > 0 && SegmentDistanceSquared(x, y, start, end) < margin * margin)
            {
                return true;
            }
            if ((start.y > y) != (end.y > y) &&
                x < start.x + (y - start.y) * (end.x - start.x) / (end.y - start.y))
            {
                inside = !inside;
            }
            start = end;
        }
        return inside;
    }

    static bool InCapital(double x, double y, double margin = 0.0)
    {
        return std::abs(x - CapitalX) < CapitalExtent + margin &&
               std::abs(y - CapitalY) < CapitalExtent + margin;
    }

    static bool OnInvitationRoute(double x, double y)
    {
        return x >= ErdinEastExitX && x <= CapitalX - CapitalWallExtent &&
               std::abs(y - CapitalY) < 12.0;
    }

    static bool InForestQuestClearing(double x, double y)
    {
        if (std::hypot(x - DragonNestX, y - DragonNestY) < DragonNestRadius ||
            std::hypot(x - DragonSpineX, y - DragonSpineY) < 7.0)
        {
            return true;
        }
        if (std::abs(x - PrimalAltarX) <= 8.0 && std::abs(y - PrimalAltarCourtY) <= 8.5)
        {
            return true;
        }
        if (std::abs(x - ForestBoundaryX) >= 4.5)
        {
            return false;
        }
        constexpr double clearingCenters[] = {
            ForestTracksY, ForestEncounterY, SilverwoodY, SilverSpringY, ForestSanctuaryY};
        for (double centerY : clearingCenters)
        {
            if (std::hypot(x - ForestBoundaryX, y - centerY) < 4.5)
            {
                return true;
            }
        }
        return false;
    }

    static bool InFirstfireCrater(double x, double y)
    {
        const double dx = x - FirstfireCraterX;
        const double dy = y - FirstfireCraterY;
        return dx * dx + dy * dy < FirstfireCraterRadius * FirstfireCraterRadius;
    }

    static bool IsSafe(double x, double y, double margin = 0.0)
    {
        return InErdin(x, y, margin) ||
               std::hypot(x - GardenX, y - GardenY) < GardenClearRadius + margin ||
               InCapital(x, y, margin);
    }

    static constexpr double BossX = 32.0;
    static constexpr double BossY = 0.0;
    float spawnTimer = 1.0f;
    bool bossSpawned = false;
    bool cleared = false;
};
