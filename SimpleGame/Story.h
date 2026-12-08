#pragma once
#include "WorldActor.h"
#include "LevelOne.h"
#include <cstdint>
#include <string>

// Save-stable quest index: MAIN_00..MAIN_38, 39 = free exploration.
struct StoryState
{
    int quest = 0;
    int objectiveMask = 0;
    int festivalTalkMask = 0;
    int relationships = 0;
    int combatKills = 0;
    int reputation = 0;
    int orderReputation = 0;
    int humaneReputation = 0;
    int sanctuaryRespect = 0;
    int civiliansRescued = 0;
    int rescuedMask = 0;
    int support = 0;
    int restoration = 0;
    int inheritanceParticipants = 0;
    int armySize = 300;
    float scoutSurvivalRate = 100;
    float armySurvivalRate = 100;
    float elapsed = 0;
    float dragonHealth = 100;
    float attackClock = 0;
    float ballistaCooldown = 0;
    float slowSeconds = 0;
    int weakSpotHits = 0;
    int attackPattern = 0;
    double dangerX = LevelOne::FirstfireCraterX;
    double dangerY = LevelOne::FirstfireCraterY;
    std::uint64_t evidence = 0;
    bool failed = false;
    bool lumeaTreated = false;
    bool edwinKnowsEarly = false;
    bool peacefulScouting = true;
    bool safeRoute = false;
    bool spiritAttacked = false;
    bool informed = false;
    bool Valid() const;

    bool WeakSpotOpen() const
    {
        return attackClock >= 2 && attackClock < (weakSpotHits >= 6 ? 3.5f : 4.5f);
    }

    template <class A> void Serialize(A& a)
    {
        a(quest,
          objectiveMask,
          festivalTalkMask,
          relationships,
          combatKills,
          reputation,
          orderReputation,
          humaneReputation,
          sanctuaryRespect,
          civiliansRescued,
          support,
          restoration,
          inheritanceParticipants,
          armySize,
          scoutSurvivalRate,
          armySurvivalRate,
          rescuedMask,
          elapsed,
          dragonHealth,
          attackClock,
          ballistaCooldown,
          slowSeconds,
          weakSpotHits,
          attackPattern,
          dangerX,
          dangerY,
          evidence,
          failed,
          lumeaTreated,
          edwinKnowsEarly,
          peacefulScouting,
          safeRoute,
          spiritAttacked,
          informed);
    }
};

enum class StoryTask
{
    Visit,
    Festival,
    Rescue,
    Evidence,
    Choice,
    Combat,
    Retreat,
    Dragon
};

struct StoryQuest
{
    const wchar_t* name;
    const wchar_t* objective;
    const wchar_t* outcome;
    double x;
    double y;
    StoryTask task;
    float limit;
};

const StoryQuest& MainQuest(int index);
bool InStoryHuntingArea(int index, double x, double y);
int RequiredCombatKills(int index);
int StoryBits(int mask);

class StoryActor : public WorldActor
{
public:

    static constexpr int Lumea = 8;
    static constexpr int FirstExpeditionMember = 9;
    static constexpr int ExpeditionSize = 8;
    StoryActor(World& world, int marker);
    void Draw(Renderer& r) const override;
    bool CanInteract() const override;
    void Interact() override;
    std::wstring InteractionLabel() const override;
    int marker;
};
