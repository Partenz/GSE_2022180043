#pragma once
#include "PlayerProgress.h"
#include "LevelOne.h"
#include "VillageState.h"
#include "Story.h"
#include "NpcLife.h"
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

// Save plain data, never Actor pointers, GL resources or SceneGraph IDs.
struct SavedEnemy
{
    double x = 0;
    double y = 0;
    float health = 0;
    float maxHealth = 0;
    float attackTimer = 0;
    float windup = 0;
    float hitFlash = 0;
    bool boss = false;
    bool fast = false;
    int species = 0; // v3 extension; original enemy payload remains unchanged.

    template <class A> void Serialize(A& a)
    {
        a(x, y, health, maxHealth, attackTimer, windup, hitFlash, boss, fast);
    }
};

struct SavedLoot
{
    double x = 0;
    double y = 0;
    int kind = 0;
    int amount = 0;
    float age = 0;

    template <class A> void Serialize(A& a)
    {
        a(x, y, kind, amount, age);
    }
};

struct SavedProjectile
{
    double x = 0;
    double y = 0;
    double dx = 0;
    double dy = 0;
    float remaining = 0;
    float damage = 0;

    template <class A> void Serialize(A& a)
    {
        a(x, y, dx, dy, remaining, damage);
    }
};

struct SavedLegacy
{
    double x = 0;
    double y = 0;
    int generation = 1;
    int level = 1;
    int weaponRank = 0;
    LifeRecord record;
    std::wstring name;
    std::wstring line;
    std::wstring personality;
    std::wstring pattern;
    std::wstring emotion;
    float personalAge = 0; // v2 extension, deliberately excluded from the v1 prefix.

    template <class A> void Serialize(A& a)
    {
        a(x, y, generation, level, weaponRank, record, name, line, personality, pattern, emotion);
    }
};

struct SaveGameData
{
    std::uint32_t seed = 0;
    std::string randomState;
    int generation = 1;
    PlayerProgress player;
    LevelOne level;
    double x = 0;
    double y = 0;
    double cameraX = 0;
    double cameraY = 0;
    float zoom = 1;
    float time = 0;
    float walk = 0;
    bool paused = false;
    bool showRange = true;
    bool showChunks = false;
    std::uint64_t herbs = 0;
    std::uint64_t fragments = 0;
    std::uint64_t records = 0;
    std::uint64_t shrines = 0;
    std::vector<std::pair<std::int64_t, std::int64_t>> usedObjects;
    std::vector<SavedEnemy> enemies;
    std::vector<SavedLoot> loot;
    std::vector<SavedProjectile> projectiles;
    std::vector<SavedLegacy> legacies;
    VillageState village;
    StoryState story;
    std::uint32_t formatVersion = 4; // Read metadata, not serialized in the payload.
    std::vector<NpcLifeState> residentLives;
    int capitalTreasury = 120;
    int coins = 20;

    template <class A> void Serialize(A& a)
    {
        a(seed,
          randomState,
          generation,
          player,
          level.spawnTimer,
          level.bossSpawned,
          level.cleared,
          x,
          y,
          cameraX,
          cameraY,
          zoom,
          time,
          walk,
          paused,
          showRange,
          showChunks,
          herbs,
          fragments,
          records,
          shrines,
          usedObjects,
          enemies,
          loot,
          projectiles,
          legacies);
    }
};

namespace SaveGame
{
    std::filesystem::path Path();
    bool Read(const std::filesystem::path& path, SaveGameData& data, std::string& error);
    bool Write(SaveGameData& data,
               bool backupPrimary,
               std::string& error,
               bool storyCheckpoint = false);
} // namespace SaveGame
