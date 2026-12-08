#include "stdafx.h"
#include "World.h"
#include "SaveGame.h"
#include "RenderProfiler.h"
#include <Windows.h>
#include <locale>
#include <sstream>

bool World::SaveGame(const char* reason)
{
    m_LastSaveAttempt = std::chrono::steady_clock::now();
    m_SaveRequested = false;
    if (!m_SaveAllowed)
    {
        RenderProfiler::Event("save skipped=1 reason=unreadable_existing_save_or_not_initialized");
        if (std::string(reason) == "manual")
        {
            Notify(L"기존 저장 파일을 불러오지 못해 덮어쓰기를 막았습니다. Saves 폴더를 확인해 "
                   L"주세요.");
        }
        return false;
    }
    try
    {
        SaveGameData data;
        data.seed = m_Session.seed;
        std::ostringstream random;
        random.imbue(std::locale::classic());
        random << m_Session.random;
        data.randomState = random.str();
        data.generation = m_Session.generation;
        data.player = m_Player->progress;
        data.level = m_Level;
        data.x = m_Player->X();
        data.y = m_Player->Y();
        data.cameraX = m_CameraX;
        data.cameraY = m_CameraY;
        data.zoom = m_Zoom;
        data.time = m_Time;
        data.walk = m_Walk;
        data.paused = m_Paused;
        data.showRange = m_Session.showRange;
        data.showChunks = m_ShowChunks;
        data.herbs = m_Herbs;
        data.fragments = m_Fragments;
        data.records = m_Records;
        data.shrines = m_Shrines;
        data.usedObjects.assign(m_UsedObjects.begin(), m_UsedObjects.end());
        data.story = m_Story;
        data.village = m_Village;
        data.village.citizens.clear();
        data.coins = m_Coins;
        data.capitalTreasury = m_CapitalTreasury;
        for (const auto* npc : m_Scene.FindAll<NPCActor>())
        {
            if (npc->life.enabled)
            {
                auto saved = npc->life.state;
                saved.x = npc->X();
                saved.y = npc->Y();
                data.residentLives.push_back(std::move(saved));
            }
        }
        for (const auto* citizen : m_Scene.FindAll<CitizenActor>())
        {
            data.village.citizens.push_back(citizen->state);
        }
        for (const auto* e : m_Scene.FindAll<Enemy>())
        {
            data.enemies.push_back({e->X(),
                                    e->Y(),
                                    e->health,
                                    e->maxHealth,
                                    e->attackTimer,
                                    e->windup,
                                    e->hitFlash,
                                    e->boss,
                                    e->fast,
                                    e->species});
        }
        for (const auto* item : m_Scene.FindAll<Loot>())
        {
            data.loot.push_back(
                {item->X(), item->Y(), static_cast<int>(item->kind), item->amount, item->age});
        }
        for (const auto* shot : m_Scene.FindAll<Projectile>())
        {
            data.projectiles.push_back(
                {shot->X(), shot->Y(), shot->dx, shot->dy, shot->remaining, shot->damage});
        }
        for (const auto* npc : m_Scene.FindAll<LegacyNPC>())
        {
            data.legacies.push_back({npc->X(),
                                     npc->Y(),
                                     npc->generation,
                                     npc->level,
                                     npc->weaponRank,
                                     npc->record,
                                     npc->name,
                                     npc->line,
                                     npc->personality,
                                     npc->pattern,
                                     npc->emotion,
                                     npc->personalAge});
        }
        std::string error;
        const bool storyCheckpoint = std::string(reason) == "story_checkpoint";
        // Manual save and exit can happen before the next timer callback.
        if (!storyCheckpoint && m_StoryCheckpointRequested && !m_Story.failed)
        {
            if (!::SaveGame::Write(data, false, error, true))
            {
                RenderProfiler::Event("story checkpoint_failed=" + error);
                Notify(L"퀘스트 체크포인트를 저장하지 못했습니다. 기존 저장은 유지합니다.");
                return false;
            }
            m_StoryCheckpointRequested = false;
        }
        if (!::SaveGame::Write(
                data, storyCheckpoint ? false : m_PrimarySaveValid, error, storyCheckpoint))
        {
            RenderProfiler::Event("save failed=" + error + " trigger=" + reason);
            Notify(error.find("invalid") == 0
                       ? L"저장 데이터 검증에 실패했습니다. 콘솔의 save failed 로그를 확인해 "
                         L"주세요. 기존 저장은 유지합니다."
                       : L"저장하지 못했습니다. 저장 폴더와 여유 공간을 확인해 주세요.");
            return false;
        }
        if (!storyCheckpoint)
        {
            m_PrimarySaveValid = true;
        }
        const double milliseconds = std::chrono::duration<double, std::milli>(
                                        std::chrono::steady_clock::now() - m_LastSaveAttempt)
                                        .count();
        RenderProfiler::Event("save success=1 trigger=" + std::string(reason) +
                              " cpu_ms=" + std::to_string(milliseconds) +
                              " enemies=" + std::to_string(data.enemies.size()) +
                              " loot=" + std::to_string(data.loot.size()) +
                              " legacies=" + std::to_string(data.legacies.size()));
        if (std::string(reason) == "manual")
        {
            Notify(L"현재 진행 상황을 저장했습니다.");
        }
        return true;
    }
    catch (const std::exception& error)
    {
        RenderProfiler::Event("save exception=" + std::string(error.what()));
        Notify(L"저장 중 오류가 발생했습니다. 콘솔의 저장 로그를 확인해 주세요.");
        return false;
    }
}

bool World::LoadGame(bool storyCheckpoint)
try
{
    const bool primaryWasValid = m_PrimarySaveValid;
    if (storyCheckpoint)
    {
        SaveGameData checkpoint;
        std::string checkpointError;
        if (!::SaveGame::Read(::SaveGame::Path().parent_path() / L"story_checkpoint.gse",
                              checkpoint,
                              checkpointError) ||
            checkpoint.seed != m_Session.seed || checkpoint.story.quest != m_Story.quest ||
            checkpoint.story.failed)
        {
            m_ObjectTitle = L"체크포인트 복원 실패";
            m_ObjectMessage =
                L"현재 세계와 퀘스트의 정상 체크포인트를 찾지 못했습니다. 기존 저장은 유지합니다.";
            RenderProfiler::Event("story restore_failed=" + checkpointError);
            return false;
        }
    }
    m_SaveAllowed = false;
    m_PrimarySaveValid = false;
    m_LastSaveAttempt = std::chrono::steady_clock::now();
    const auto path = storyCheckpoint ? ::SaveGame::Path().parent_path() / L"story_checkpoint.gse"
                                      : ::SaveGame::Path();
    RenderProfiler::Event("save path=" + path.u8string());
    const auto backup = std::filesystem::path(path.wstring() + L".bak");
    std::error_code ec;
    const bool primaryExists = std::filesystem::exists(path, ec);
    if (ec)
    {
        RenderProfiler::Event("save primary_access_failed=" + std::to_string(ec.value()) +
                              " writes_disabled=1");
        Notify(L"저장 파일에 접근할 수 없습니다. 자동 저장을 중단합니다.");
        return false;
    }
    const bool backupExists = std::filesystem::exists(backup, ec);
    if (ec)
    {
        RenderProfiler::Event("save backup_access_failed=" + std::to_string(ec.value()) +
                              " writes_disabled=1");
        Notify(L"저장 백업에 접근할 수 없습니다. 자동 저장을 중단합니다.");
        return false;
    }
    if (!primaryExists && !backupExists)
    {
        m_SaveAllowed = true;
        m_SaveRequested = true;
        RenderProfiler::Event("save load=new_game");
        return false;
    }
    SaveGameData data;
    std::string error;
    m_PrimarySaveValid = ::SaveGame::Read(path, data, error);
    if (!m_PrimarySaveValid)
    {
        RenderProfiler::Event("save primary_failed=" + error);
        if (error == "unsupported_version")
        {
            RenderProfiler::Event("save unsupported_version=1 writes_disabled=1");
            Notify(L"다른 버전의 저장 파일입니다. 파일 보호를 위해 불러오기와 저장을 중단합니다.");
            return false;
        }
        if (!::SaveGame::Read(backup, data, error))
        {
            RenderProfiler::Event("save backup_failed=" + error + " writes_disabled=1");
            Notify(L"저장 파일과 백업을 불러오지 못했습니다. 기존 파일 보호를 위해 저장을 "
                   L"중단합니다.");
            m_SaveAllowed = false;
            return false;
        }
    }
    if (storyCheckpoint &&
        (data.seed != m_Session.seed || data.story.failed || data.story.quest != m_Story.quest))
    {
        m_SaveAllowed = true;
        Notify(L"이 세계와 퀘스트에 맞는 체크포인트가 아닙니다. 복원을 중단합니다.");
        return false;
    }
    // Parsing/checks complete before replacing any live state. Rebuild actors through SceneGraph.
    for (ActorId root : {m_TerrainRoot, m_EnemyRoot, m_ProjectileRoot, m_LootRoot, m_LegacyRoot})
    {
        m_Scene.ClearChildren(root);
    }
    m_Scene.CollectDestroyed();
    m_Chunks.clear();
    m_Session.seed = data.seed;
    std::istringstream random(data.randomState);
    random.imbue(std::locale::classic());
    random >> m_Session.random;
    m_Session.generation = data.generation;
    m_Session.showRange = data.showRange;
    m_Player->progress = data.player;
    m_Player->SetWorldPosition(data.x, data.y);
    m_Player->SetVisible(!data.player.dead);
    m_Player->SetInput(0, 0, false);
    m_Level = data.level;
    // The roaming guardian is no longer spawned. Keep older save files readable.
    if (!m_Level.cleared)
    {
        m_Level.bossSpawned = false;
    }
    // Existing saves can land inside a newly placed structure or outcrop.
    if (!data.player.dead && !Walkable(m_Player->X(), m_Player->Y()))
    {
        if (LevelOne::InFirstfireCrater(m_Player->X(), m_Player->Y()))
        {
            m_Player->SetWorldPosition(LevelOne::CraterEntranceX, LevelOne::CraterEntranceY);
            RenderProfiler::Event("crater load_relocation=player reason=blocked_layout");
        }
        else
        {
            m_Player->SetWorldPosition(0, 2.5);
            RenderProfiler::Event("village load_relocation=player reason=blocked_layout");
        }
    }
    m_CameraX = data.cameraX;
    m_CameraY = data.cameraY;
    m_Zoom = data.zoom;
    m_Time = data.time;
    m_Walk = data.walk;
    m_Paused = data.paused;
    m_ShowChunks = data.showChunks;
    m_Herbs = data.herbs;
    m_Fragments = data.fragments;
    m_Records = data.records;
    m_Shrines = data.shrines;
    m_Story = data.story;
    if (m_Story.quest >= 30 && m_Story.quest <= 32 &&
        !LevelOne::InFirstfireCrater(m_Story.dangerX, m_Story.dangerY))
    {
        m_Story.dangerX = LevelOne::FirstfireCraterX;
        m_Story.dangerY = LevelOne::FirstfireCraterY;
    }
    m_StorySyncedQuest = -1;
    m_StorySyncedMask = -1;
    m_StoryRetryAfter = {};
    m_StoryCheckpointRequested = data.formatVersion < 3;
    m_Village = data.village;
    m_Coins = data.coins;
    m_CapitalTreasury = data.capitalTreasury;
    for (auto* npc : m_Scene.FindAll<NPCActor>())
    {
        if (!npc->life.enabled)
        {
            continue;
        }
        npc->life.Configure(*npc);
        for (const auto& saved : data.residentLives)
        {
            if (saved.key != npc->appearanceId)
            {
                continue;
            }
            auto restored = saved;
            if (!Walkable(restored.x, restored.y))
            {
                restored.x = npc->homeNumber ? npc->residence.x + 0.5 : LevelOne::CapitalX;
                restored.y = npc->homeNumber ? npc->residence.y + 1.8 : LevelOne::CapitalY - 4;
                RenderProfiler::Event("npc load_relocation key=" + restored.key);
            }
            npc->life.Restore(*npc, restored);
            break;
        }
    }
    m_VillageLogTimer = 0;
    m_VillageCpuTotal = 0;
    m_VillageCpuMax = 0;
    m_VillageUpdates = 0;
    for (auto* citizen : m_Scene.FindAll<CitizenActor>())
    {
        for (const auto& saved : data.village.citizens)
        {
            if (saved.slot == citizen->state.slot)
            {
                auto restored = saved;
                if (!Walkable(restored.x, restored.y))
                {
                    restored.x = restored.slot - 2.0;
                    restored.y = 1;
                    RenderProfiler::Event("village load_relocation=citizen slot=" +
                                          std::to_string(restored.slot));
                }
                citizen->RestoreState(restored);
            }
        }
    }
    RenderProfiler::Event(data.village.citizens.empty() ? "village save_migration=v1_defaults"
                                                        : "village save_restored=1");
    m_UsedObjects.clear();
    m_UsedObjects.insert(data.usedObjects.begin(), data.usedObjects.end());
    int remainingEnemies = RequiredCombatKills(m_Story.quest) - m_Story.combatKills;
    const bool restoreHunt =
        !m_Story.failed && InStoryHuntingArea(m_Story.quest, m_Player->X(), m_Player->Y());
    for (const auto& e : data.enemies)
    {
        if (!restoreHunt || remainingEnemies <= 0)
        {
            break;
        }
        if (e.boss || !InStoryHuntingArea(m_Story.quest, e.x, e.y) || !Walkable(e.x, e.y))
        {
            continue;
        }
        auto& actor = m_Scene.Spawn<Enemy>(m_EnemyRoot, *this);
        actor.SetWorldPosition(e.x, e.y);
        actor.health = e.health;
        actor.maxHealth = e.maxHealth;
        actor.attackTimer = e.attackTimer;
        actor.windup = e.windup;
        actor.hitFlash = e.hitFlash;
        actor.fast = e.fast;
        actor.species = e.species;
        --remainingEnemies;
    }
    for (const auto& item : data.loot)
    {
        auto& actor = m_Scene.Spawn<Loot>(
            m_LootRoot, *this, 0.0, 0.0, static_cast<DropKind>(item.kind), item.amount);
        actor.SetWorldPosition(item.x, item.y);
        actor.age = item.age;
    }
    for (const auto& shot : data.projectiles)
    {
        auto& actor = m_Scene.Spawn<Projectile>(m_ProjectileRoot, *this);
        actor.SetWorldPosition(shot.x, shot.y);
        actor.dx = shot.dx;
        actor.dy = shot.dy;
        actor.remaining = shot.remaining;
        actor.damage = shot.damage;
    }
    for (const auto& npc : data.legacies)
    {
        auto& actor = m_Scene.Spawn<LegacyNPC>(m_LegacyRoot, *this);
        actor.SetWorldPosition(npc.x, npc.y);
        actor.generation = npc.generation;
        actor.level = npc.level;
        actor.weaponRank = npc.weaponRank;
        actor.record = npc.record;
        actor.name = npc.name;
        actor.line = npc.line;
        actor.personality = npc.personality;
        actor.pattern = npc.pattern;
        actor.emotion = npc.emotion;
        actor.personalAge = npc.personalAge;
    }
    m_Dialog = 0;
    m_ObjectTitle.clear();
    m_ObjectMessage.clear();
    m_Moving = false;
    m_Navigation.costs.clear();
    m_Navigation.timer = 0;
    m_ProfilingSceneLogged = false;
    m_SaveAllowed = true;
    m_SaveRequested = false;
    for (auto* npc : m_Scene.FindAll<NPCActor>())
    {
        if (!dynamic_cast<CitizenActor*>(npc))
        {
            npc->Update(0);
        }
    }
    SyncStoryActors();
    if (storyCheckpoint)
    {
        m_SaveRequested = true;
        m_PrimarySaveValid = primaryWasValid;
    }
    Notify(data.player.dead ? L"이전 삶의 마지막 순간을 불러왔습니다. Enter로 다음 삶을 시작하세요."
           : m_PrimarySaveValid ? L"이전 실행의 진행 상황을 불러왔습니다."
                                : L"이전 백업에서 진행 상황을 복구했습니다.");
    RenderProfiler::Event(m_PrimarySaveValid ? "save load=primary" : "save load=backup");
    return true;
}
catch (const std::exception& error)
{
    m_SaveAllowed = false;
    RenderProfiler::Event("save load_exception=" + std::string(error.what()) +
                          " writes_disabled=1");
    Notify(L"불러오기 중 오류가 발생했습니다. 기존 파일 보호를 위해 저장을 중단합니다.");
    return false;
}

void World::AutoSave()
{
    if (!m_SaveAllowed)
    {
        return;
    }
    if (m_StoryCheckpointRequested && !m_Story.failed)
    {
        if (std::chrono::steady_clock::now() < m_StoryRetryAfter)
        {
            return;
        }
        if (!SaveGame("story_checkpoint"))
        {
            m_StoryRetryAfter = std::chrono::steady_clock::now() + std::chrono::seconds(5);
            return;
        }
        m_StoryCheckpointRequested = false;
        m_SaveRequested = true;
    }
    if (m_SaveRequested ||
        std::chrono::steady_clock::now() - m_LastSaveAttempt >= std::chrono::seconds(30))
    {
        SaveGame(m_SaveRequested ? "checkpoint" : "periodic");
    }
}

void World::StartNewWorld()
{
    // Preserve both current progress and existing recovery files before resetting the scene.
    if (m_SaveAllowed && !SaveGame("before_new_world"))
    {
        return;
    }
    const auto primary = ::SaveGame::Path();
    const auto archive =
        primary.parent_path() / L"Archives" /
        (std::to_wstring(std::chrono::system_clock::now().time_since_epoch().count()) + L"_" +
         std::to_wstring(GetCurrentProcessId()));
    std::error_code error;
    std::filesystem::create_directories(archive, error);
    if (error)
    {
        Notify(L"이전 세계를 보관할 폴더를 만들지 못해 새 세계 시작을 중단했습니다.");
        RenderProfiler::Event("new_world archive_failed=create_directory");
        return;
    }
    for (const auto& file : {primary,
                             std::filesystem::path(primary.wstring() + L".bak"),
                             primary.parent_path() / L"story_checkpoint.gse"})
    {
        const bool exists = std::filesystem::exists(file, error);
        if (error ||
            (exists && !CopyFileW(file.c_str(), (archive / file.filename()).c_str(), TRUE)))
        {
            Notify(L"이전 저장 파일을 보관하지 못해 새 세계 시작을 중단했습니다.");
            RenderProfiler::Event("new_world archive_failed=copy");
            return;
        }
    }
    RenderProfiler::Event("new_world archive=" + archive.u8string());
    const auto previousSeed = m_Session.seed;
    m_Scene.ClearChildren(m_Scene.Root());
    m_Scene.CollectDestroyed();
    m_Chunks.clear();
    m_Player = nullptr;
    m_Session = WorldSession{};
    const auto clock = static_cast<std::uint64_t>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count());
    m_Session.seed = static_cast<std::uint32_t>(clock ^ (clock >> 32));
    if (m_Session.seed == previousSeed)
    {
        ++m_Session.seed;
    }
    m_Session.random.seed(m_Session.seed);
    m_Level = LevelOne{};
    m_Story = StoryState{};
    m_StoryCheckpointRequested = true;
    m_ShowStory = false;
    m_Village = VillageState{};
    m_Coins = 20;
    m_ShowVillageLedger = false;
    m_VillageLogTimer = 0;
    m_VillageCpuTotal = 0;
    m_VillageCpuMax = 0;
    m_VillageUpdates = 0;
    m_Navigation = NavigationField{};
    m_CameraX = 0;
    m_CameraY = 2.5;
    m_Zoom = 1;
    m_Time = 0;
    m_Walk = 0;
    m_Paused = false;
    m_Moving = false;
    m_ShowChunks = false;
    m_Dialog = 0;
    m_ObjectTitle.clear();
    m_ObjectMessage.clear();
    m_UsedObjects.clear();
    m_Herbs = 0;
    m_Fragments = 0;
    m_Records = 0;
    m_Shrines = 0;
    m_ProfilingSceneLogged = false;
    InitializeScene();
    SpawnStarterLoot();
    m_SaveAllowed = true;
    m_PrimarySaveValid = false;
    if (SaveGame("new_world"))
    {
        // Make the recovery slot belong to the new world as well; old worlds live in Archives.
        if (!CopyFileW(primary.c_str(), (primary.wstring() + L".bak").c_str(), FALSE))
        {
            RenderProfiler::Event("new_world backup_refresh_failed=1");
            Notify(L"새 세계를 저장했지만 복구용 백업 갱신에 실패했습니다.");
            return;
        }
        Notify(L"새로운 세계에서 첫 번째 삶을 시작합니다. 이전 저장은 Archives에 보관했습니다.");
    }
}
