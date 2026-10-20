#pragma once
#include "Actor.h"
#include <string>
#include <vector>

class NPCActor;
class World;

enum class NpcJob
{
    Artisan,
    Merchant,
    FoodWorker,
    Farmer,
    Woodworker,
    Miner,
    Scholar,
    Guard,
    Healer,
    Courier,
    Bellkeeper,
    Noble,
    Hunter
};

enum class NpcActivity
{
    Supply,
    Work,
    Market,
    Social,
    Home
};

// Saved using the stable appearance/settlement recipe ID, never a SceneGraph actor ID.
struct NpcLifeState
{
    std::string key;
    double x = 0;
    double y = 0;
    int activity = 0;
    float progress = 0;
    float health = 100;
    float energy = 100;
    int coins = 12;
    int goods = 0;
    int insight = 0;
    int cycles = 0;
    int trades = 0;
    int materials = 0;

    template <class A> void Serialize(A& a)
    {
        a(key,
          x,
          y,
          activity,
          progress,
          health,
          energy,
          coins,
          goods,
          insight,
          cycles,
          trades,
          materials);
    }
};

class NpcLife
{
public:

    bool enabled = false;
    NpcJob job = NpcJob::Artisan;
    NpcLifeState state;
    std::wstring profession;
    std::wstring activity;
    std::wstring destinationName;
    Position2D destination;
    bool traveling = false;

    void Configure(NPCActor& actor);
    void Update(NPCActor& actor, World& world, float dt);
    void Restore(NPCActor& actor, const NpcLifeState& saved);

private:

    std::vector<Position2D> m_Route;
    float m_Retry = 0;
    float m_Stuck = 0;
    float m_TradeTimer = 0;
    bool m_HasDestination = false;
    bool m_HasArrival = false;
    Position2D m_Arrival;
    void SelectDestination(NPCActor& actor, World& world);
    bool Travel(NPCActor& actor, World& world, float dt);
    bool Trade(NPCActor& actor, World& world);
    void Complete(NPCActor& actor, World& world);
};
