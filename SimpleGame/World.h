#pragma once
#include "Renderer.h"
#include "LevelOne.h"
#include "SceneGraph.h"
#include "GameActors.h"
#include "WorldSession.h"
#include "NavigationField.h"
#include "VillageActors.h"
#include "Story.h"
#include "CityActors.h"
#include "MonitoringServer.h"
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <chrono>

// Expanding world with a Level 1 farming/combat tutorial and versioned save snapshots.
class World
{
public:

    World();
    void Update(float dt, float screenX, float screenY, bool running);
    void Draw(Renderer& renderer);
    void Zoom(int direction);
    void ReturnHome();
    void Interact();
    void TriggerTestDeath();
    void StartNextLife();
    void ToggleAttackRange();
    bool LoadGame(bool storyCheckpoint = false);
    bool SaveGame(const char* reason = "manual");
    void AutoSave();
    void UpdateMonitoring();
    void StopMonitoring();
    void StartNewWorld();
    void VillageCommand(int command);
    void StoryCommand(int choice);

    void ToggleStoryJournal()
    {
        m_ShowStory = !m_ShowStory;
    }

    void ToggleVillageLedger()
    {
        m_ShowVillageLedger = !m_ShowVillageLedger;
    }

    void ToggleChunks()
    {
        m_ShowChunks = !m_ShowChunks;
    }

    void TogglePause()
    {
        m_Paused = !m_Paused;
    }

private:

    using Coord = std::int64_t;
    static const int ChunkSize = TerrainChunkSize;
    using Chunk = TerrainChunkActor;
    MonitoringServer m_Monitor;
    bool m_MonitorAttempted = false;
    bool m_MonitorReady = false;
    std::uint64_t m_MonitorSequence = 0;
    std::chrono::steady_clock::time_point m_NextMonitorUpdate{};
    SceneGraph m_Scene;
    ActorId m_TerrainRoot = 0;
    ActorId m_VillageRoot = 0;
    ActorId m_CityRoot = 0;
    ActorId m_EnemyRoot = 0;
    ActorId m_ProjectileRoot = 0;
    ActorId m_LootRoot = 0;
    ActorId m_LegacyRoot = 0;
    PlayerActor* m_Player = nullptr;
    std::map<std::pair<Coord, Coord>, ActorId> m_Chunks;
    bool m_TopDownPass = false;
    Point m_TopDownCenter{};
    static constexpr double MiniMapHalfExtent = 15.0;
    static constexpr float MiniMapTop = 38.0f;
    static constexpr float MiniMapBottomPadding = 32.0f;
    WorldSession m_Session;
    bool m_ProfilingSceneLogged = false;
    bool m_SaveAllowed = false;
    bool m_PrimarySaveValid = false;
    bool m_SaveRequested = false;
    std::chrono::steady_clock::time_point m_LastSaveAttempt = std::chrono::steady_clock::now();
    NavigationField m_Navigation;
    double m_CameraX = 0.0;
    double m_CameraY = 2.5;
    float m_Zoom = 1.0f;
    float m_Time = 0.0f;
    float m_Walk = 0.0f;
    float m_Width = 1280.0f;
    float m_Height = 800.0f;
    bool m_ShowChunks = false;
    bool m_Paused = false;
    bool m_Moving = false;
    ActorId m_Dialog = 0;
    LevelOne m_Level;
    StoryState m_Story;
    bool m_ShowStory = false;
    bool m_StoryCheckpointRequested = true;
    int m_StorySyncedQuest = -1;
    int m_StorySyncedMask = -1;
    std::chrono::steady_clock::time_point m_StoryRetryAfter{};

    void UpdateStory(float dt);
    void SyncStoryActors();
    void StoryInteract(int marker);
    void AdvanceStory();
    void FailStory(const std::wstring& reason);
    void DrawStoryHUD(Renderer& r);
    void DrawQuestTracker(Renderer& r, const StoryQuest& quest) const;
    std::wstring StoryQuestProgress(const StoryQuest& quest) const;
    void DrawQuestDirection(Renderer& r);
    bool QuestNavigationTarget(Position2D& target, std::wstring& label);
    float MiniMapSize() const;
    void DrawMiniMap(Renderer& r, float size);
    bool HitStoryDragon(double x, double y, float damage);
    friend class StoryActor;
    VillageState m_Village;
    int m_CapitalTreasury = 120;
    friend class NpcLife;
    int m_Coins = 20;
    bool m_ShowVillageLedger = false;
    float m_VillageLogTimer = 0;
    double m_VillageCpuTotal = 0;
    double m_VillageCpuMax = 0;
    unsigned m_VillageUpdates = 0;
    void UpdateVillage(float dt);
    void DrawVillageHUD(Renderer& r);
    friend class CitizenActor;
    friend class VillageSiteActor;
    // Sparse changes persist across chunk eviction and application restarts.
    std::set<std::pair<Coord, Coord>> m_UsedObjects;
    std::uint64_t m_Herbs = 0;
    std::uint64_t m_Fragments = 0;
    std::uint64_t m_Records = 0;
    std::uint64_t m_Shrines = 0;
    std::wstring m_ObjectTitle;
    std::wstring m_ObjectMessage;

    std::uint64_t Hash(Coord x, Coord y) const;
    double Noise(double x, double y) const;
    double RoadDistance(double x, double y) const;
    static Coord ChunkAt(double position);
    Tile Generate(Coord x, Coord y) const;
    Tile GenerateTerrain(Coord x, Coord y) const;
    static bool IsInteractable(Prop prop);
    static bool IsSolid(Prop prop);
    static const wchar_t* ObjectName(Prop prop);
    bool ObjectUsed(Coord x, Coord y) const;
    ActorId FindInteraction();
    bool CanReach(double x, double y);
    void UseObject(Coord x, Coord y, Prop prop);
    const Tile& GetTile(Coord x, Coord y);
    static Color GroundColor(const Tile& tile);
    void PrepareGroundCorners(const TerrainChunkActor& chunk);
    void Stream();
    bool Walkable(double x, double y);
    Point Project(double x, double y, float height = 0.0f) const;
    void Diamond(Renderer& r, double x, double y, float radius, Color color);
    void DrawProp(Renderer& r, double x, double y, Prop prop, float tint);
    bool DrawEnvironment(Renderer& r,
                         const char* asset,
                         double x,
                         double y,
                         float width,
                         float depth,
                         float height = 0,
                         float yaw = 0,
                         bool stretch = false,
                         float elevation = 0);
    void DrawObject(Renderer& r, Coord tileX, Coord tileY, Prop prop, double x, double y);
    void DrawHouse(Renderer& r, const HouseActor& house);
    void DrawPerson(Renderer& r, double x, double y, Color coat, bool player);
    void DrawHearth(Renderer& r, const HearthActor& hearth);
    void DrawHUD(Renderer& r);
    void PrepareCombat(float dt);
    void BuildFlow();
    Point FlowDirection(double x, double y) const;
    void MoveUnit(Actor& actor, double dx, double dy);
    bool ClearShot(double x, double y, double targetX, double targetY);
    void SpawnEnemies(float dt);
    void GainExperience(int amount);
    void DamagePlayer(float amount);
    void Die();
    void Notify(const std::wstring& message);
    void DrawCombatGround(Renderer& r);

    void DrawCombatHUD(Renderer& r);
    std::wstring TutorialGoal() const;
    void InitializeScene();
    void InitializeCapital();
    void SpawnStarterLoot();
    void SpawnLoot(double x, double y, DropKind kind, int amount);
    bool HasNavigationPath(double x, double y) const;
    void DrawTerrain(Renderer& r, const TerrainChunkActor& chunk);
    void DrawWorldEffects(Renderer& r);
    friend class PlayerActor;
    friend class Enemy;
    friend class Projectile;
    friend class Loot;
    friend class NPCActor;
    friend class VillageFacilityActor;
    friend class LegacyNPC;
    friend class HouseActor;
    friend class CityStructureActor;
    friend class HearthActor;
    friend class PropActor;
    friend class TerrainChunkActor;
    friend class WorldEffectsActor;
    friend class HUDActor;
};
