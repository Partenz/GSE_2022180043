#pragma once
#include <vector>

enum class Profession
{
    Hunter,
    Merchant,
    Gardener,
    Scholar
};
enum class CitizenGoal
{
    Wealth,
    Vitality,
    Wisdom
};
enum class CitizenAction
{
    Work,
    Market,
    Rest,
    Reflect
};

struct CitizenState
{
    int slot = 0;
    int profession = 0;
    int goal = 0;
    int action = 0;
    double x = 0;
    double y = 0;
    float health = 100;
    float maxHealth = 100;
    float work = 0;
    int coins = 12;
    int goods = 0;
    int insight = 0;

    template <class A> void Serialize(A& a)
    {
        a(slot, profession, goal, action, x, y, health, maxHealth, work, coins, goods, insight);
    }
};

// A finite shared market and renewable hunting population, independent of camera chunks.
struct VillageState
{
    int treasury = 120;
    int food = 12;
    int herbs = 8;
    int prey = 3;
    float preyHealth = 40;
    float regrowth = 0;
    float elapsed = 0;
    int trades = 0;
    bool festivalSupported = false;
    std::vector<CitizenState> citizens;

    template <class A> void Serialize(A& a)
    {
        a(treasury,
          food,
          herbs,
          prey,
          preyHealth,
          regrowth,
          elapsed,
          trades,
          festivalSupported,
          citizens);
    }
};
