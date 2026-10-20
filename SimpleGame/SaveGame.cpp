#include "stdafx.h"
#include "SaveGame.h"
#include "RuntimePaths.h"
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <locale>
#include <random>
#include <sstream>
#include <set>
#include <type_traits>

namespace
{
    constexpr std::uint32_t Magic = 0x31565347;
    static_assert(sizeof(int) == 4 && sizeof(float) == 4 && sizeof(double) == 8 &&
                      sizeof(wchar_t) == 2,
                  "Save format v1 targets Windows scalar widths");
    constexpr std::uint32_t Version = 4; // v1-v3 payload prefixes retained for migration.
    constexpr size_t MaxBytes = 64 * 1024 * 1024;
    constexpr std::uint32_t MaxItems = 100000;

    class Archive
    {
    public:

        Archive(std::vector<char>& bytes, bool reading) : m_Bytes(bytes), m_Reading(reading)
        {
        }

        template <class... T> void operator()(T&... values)
        {
            (One(values), ...);
        }

        bool Good() const
        {
            return m_Good && (!m_Reading || m_Position == m_Bytes.size());
        }

    private:

        template <class T> void One(T& value)
        {
            if (!m_Good)
            {
                return;
            }
            if constexpr (std::is_same_v<T, bool>)
            {
                std::uint8_t raw = value ? 1 : 0;
                One(raw);
                if (raw > 1)
                {
                    m_Good = false;
                }
                else
                {
                    value = raw != 0;
                }
            }
            else if constexpr (std::is_arithmetic_v<T>)
            {
                if (m_Reading)
                {
                    if (sizeof(T) > m_Bytes.size() - m_Position)
                    {
                        m_Good = false;
                        return;
                    }
                    std::memcpy(&value, m_Bytes.data() + m_Position, sizeof(T));
                    m_Position += sizeof(T);
                }
                else
                {
                    if (m_Bytes.size() + sizeof(T) > MaxBytes)
                    {
                        m_Good = false;
                        return;
                    }
                    const auto* first = reinterpret_cast<const char*>(&value);
                    m_Bytes.insert(m_Bytes.end(), first, first + sizeof(T));
                }
                if constexpr (std::is_floating_point_v<T>)
                {
                    if (!std::isfinite(value))
                    {
                        m_Good = false;
                    }
                }
            }
            else
            {
                value.Serialize(*this);
            }
        }

        template <class T> void One(std::vector<T>& values)
        {
            if (!m_Good)
            {
                return;
            }
            if (!m_Reading && values.size() > MaxItems)
            {
                m_Good = false;
                return;
            }
            std::uint32_t count = static_cast<std::uint32_t>(values.size());
            One(count);
            if (!m_Good || count > MaxItems || (m_Reading && count > m_Bytes.size() - m_Position))
            {
                m_Good = false;
                return;
            }
            if (m_Reading)
            {
                values.resize(count);
            }
            for (auto& value : values)
            {
                One(value);
            }
        }

        template <class T, class U> void One(std::pair<T, U>& value)
        {
            (*this)(value.first, value.second);
        }

        void One(std::string& value)
        {
            std::vector<char> bytes(value.begin(), value.end());
            One(bytes);
            if (m_Reading && m_Good)
            {
                value.assign(bytes.begin(), bytes.end());
            }
        }

        void One(std::wstring& value)
        {
            // Explicit UTF-16 code units for this Windows save format.
            std::vector<std::uint16_t> units(value.begin(), value.end());
            One(units);
            if (m_Reading && m_Good)
            {
                value.assign(units.begin(), units.end());
            }
        }

        void One(LifeRecord& r)
        {
            (*this)(r.seconds,
                    r.distance,
                    r.runningSeconds,
                    r.lowHealthSeconds,
                    r.shots,
                    r.hits,
                    r.kills,
                    r.pickups,
                    r.soulStones,
                    r.upgrades,
                    r.conversations,
                    r.objectsUsed,
                    r.experienceEarned,
                    r.damageTaken,
                    r.healing);
        }

        void One(PlayerProgress& p)
        {
            (*this)(p.level,
                    p.experience,
                    p.weaponRank,
                    p.health,
                    p.shootTimer,
                    p.invulnerability,
                    p.dead,
                    p.life);
        }

        std::vector<char>& m_Bytes;
        bool m_Reading;
        bool m_Good = true;
        size_t m_Position = 0;
    };

    std::uint32_t Checksum(const std::vector<char>& bytes)
    {
        std::uint32_t hash = 2166136261U;
        for (unsigned char byte : bytes)
        {
            hash = (hash ^ byte) * 16777619U;
        }
        return hash;
    }

    bool Position(double x, double y)
    {
        return std::abs(x) <= 1.0e12 && std::abs(y) <= 1.0e12;
    }

    bool Record(const LifeRecord& r)
    {
        return r.seconds >= 0 && r.distance >= 0 && r.runningSeconds >= 0 &&
               r.lowHealthSeconds >= 0 && r.shots >= 0 && r.hits >= 0 && r.kills >= 0 &&
               r.pickups >= 0 && r.soulStones >= 0 && r.upgrades >= 0 && r.conversations >= 0 &&
               r.objectsUsed >= 0 && r.experienceEarned >= 0 && r.damageTaken >= 0 &&
               r.healing >= 0;
    }

    bool Validate(const SaveGameData& d, std::string* error = nullptr)
    {
        const auto& p = d.player;
        if (d.generation < 1 || p.level < 1 || p.level > 20 || p.weaponRank < 0 ||
            p.weaponRank > 20 || p.experience < 0 || p.experience >= p.ExperienceRequired() ||
            p.health < 0 || p.health > p.MaxHealth() || p.dead != (p.health == 0) ||
            p.shootTimer < 0 || p.invulnerability < 0 || !Record(p.life) || !Position(d.x, d.y) ||
            !Position(d.cameraX, d.cameraY) || d.zoom < 0.6f || d.zoom > 1.8f || d.time < 0 ||
            d.walk < 0)
        {
            return false;
        }
        std::mt19937 random;
        std::istringstream state(d.randomState);
        state.imbue(std::locale::classic());
        if (!(state >> random))
        {
            return false;
        }
        state >> std::ws;
        if (!state.eof())
        {
            return false;
        }
        size_t bosses = 0;
        for (const auto& e : d.enemies)
        {
            if (!Position(e.x, e.y) || e.species < 0 || e.species > 6 || e.maxHealth <= 0 ||
                e.health > e.maxHealth || e.hitFlash < 0)
            {
                return false;
            }
            bosses += e.boss ? 1 : 0;
        }
        if (bosses > 1 || (!d.level.bossSpawned && bosses) ||
            (d.level.bossSpawned && !d.level.cleared && bosses != 1) ||
            (d.level.cleared && !d.enemies.empty()))
        {
            return false;
        }
        for (const auto& item : d.loot)
        {
            if (!Position(item.x, item.y) || item.kind < 0 || item.kind > 2 || item.amount <= 0 ||
                item.age < 0)
            {
                return false;
            }
        }
        for (const auto& shot : d.projectiles)
        {
            if (!Position(shot.x, shot.y) || std::abs(shot.dx) > 1.01 || std::abs(shot.dy) > 1.01 ||
                shot.remaining <= 0 || shot.damage <= 0)
            {
                return false;
            }
        }
        // Legacy count is bounded by the archive; generation IDs are checked without allocating by ID.
        std::set<int> seen;
        for (const auto& npc : d.legacies)
        {
            if (!Position(npc.x, npc.y) || npc.generation < 1 || npc.generation > d.generation ||
                npc.level < 1 || npc.level > 20 || npc.weaponRank < 0 || npc.weaponRank > 20 ||
                !Record(npc.record) || npc.personalAge < 0 || npc.personalAge > 500000 ||
                !seen.insert(npc.generation).second)
            {
                return false;
            }
        }
        if (p.dead != (seen.count(d.generation) != 0))
        {
            return false;
        }
        for (const auto& cell : d.usedObjects)
        {
            if (!Position(static_cast<double>(cell.first), static_cast<double>(cell.second)))
            {
                return false;
            }
        }
        const auto& village = d.village;
        if (d.coins < 0 || d.coins > 100000000 || village.treasury < 0 ||
            village.treasury > 100000000 || village.food < 0 || village.food > 100 ||
            village.herbs < 0 || village.herbs > 100 || village.prey < 0 || village.prey > 3 ||
            village.preyHealth <= 0 || village.preyHealth > 40 || village.regrowth < 0 ||
            village.regrowth > 20 || village.elapsed < 0 || village.trades < 0 ||
            (!village.citizens.empty() && village.citizens.size() != 5))
        {
            return false;
        }
        std::set<int> slots;
        for (const auto& npc : village.citizens)
        {
            if (!Position(npc.x, npc.y) || std::abs(npc.x) > LevelOne::CitizenNavigationExtent ||
                std::abs(npc.y) > LevelOne::CitizenNavigationExtent)
            {
                if (error)
                {
                    *error = "invalid_citizen_position_slot=" + std::to_string(npc.slot) +
                             "_x=" + std::to_string(npc.x) + "_y=" + std::to_string(npc.y);
                }
                return false;
            }
            if (npc.slot < 0 || npc.slot >= 5 || !slots.insert(npc.slot).second ||
                npc.profession != (npc.slot == 4 ? 0 : npc.slot) || npc.goal < 0 || npc.goal > 2 ||
                npc.action < 0 || npc.action > 3 || npc.health <= 0 || npc.health > npc.maxHealth ||
                npc.maxHealth < 100 || npc.maxHealth > 200 || npc.work < 0 ||
                npc.work > 100000000 || npc.coins < 0 || npc.coins > 100000000 || npc.goods < 0 ||
                npc.goods > 4 || npc.insight < 0 || npc.insight > 100000)
            {
                return false;
            }
        }
        if (d.capitalTreasury < 0 || d.capitalTreasury > 100000000 || d.residentLives.size() > 60)
        {
            return false;
        }
        std::set<std::string> residents;
        for (const auto& npc : d.residentLives)
        {
            const bool capital = npc.key.rfind("valtern_", 0) == 0;
            const std::string prefix = capital ? "valtern_" : "erdin_";
            const double cx = capital ? LevelOne::CapitalX : 0;
            const double cy = capital ? LevelOne::CapitalY : 0;
            if (npc.key.size() != prefix.size() + 2 || npc.key.rfind(prefix, 0) != 0 ||
                npc.key[prefix.size()] < '0' || npc.key[prefix.size()] > '2' ||
                npc.key.back() < '0' || npc.key.back() > '9' || !residents.insert(npc.key).second ||
                !Position(npc.x, npc.y) ||
                std::abs(npc.x - cx) > LevelOne::CitizenNavigationExtent ||
                std::abs(npc.y - cy) > LevelOne::CitizenNavigationExtent || npc.activity < 0 ||
                npc.activity > 4 || npc.progress < 0 || npc.progress > 100 || npc.health < 0 ||
                npc.health > 100 || npc.energy < 0 || npc.energy > 100 || npc.coins < 0 ||
                npc.coins > 1000000 || npc.goods < 0 || npc.goods > 24 || npc.insight < 0 ||
                npc.insight > 1000000 || npc.cycles < 0 || npc.cycles > 1000000 || npc.trades < 0 ||
                npc.trades > 1000000 || npc.materials < 0 || npc.materials > 8)
            {
                return false;
            }
        }
        return true;
    }
} // namespace

std::filesystem::path SaveGame::Path()
{
    return RuntimeDirectory() / L"Saves" / L"autosave.gse";
}

bool SaveGame::Read(const std::filesystem::path& path, SaveGameData& data, std::string& error)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    const auto size = file ? file.tellg() : std::streampos(-1);
    if (size < std::streampos(16) || size > std::streampos(MaxBytes + 16))
    {
        error = "missing_unreadable_or_invalid_size";
        return false;
    }
    file.seekg(0);
    std::array<std::uint32_t, 4> header = {};
    file.read(reinterpret_cast<char*>(header.data()), sizeof(header));
    if (!file || header[0] != Magic || header[2] != static_cast<size_t>(size) - 16)
    {
        error = "invalid_header";
        return false;
    }
    if (header[1] < 1 || header[1] > Version)
    {
        error = "unsupported_version";
        return false;
    }
    std::vector<char> bytes(header[2]);
    file.read(bytes.data(), bytes.size());
    if (!file || Checksum(bytes) != header[3])
    {
        error = "checksum_or_read_failed";
        return false;
    }
    SaveGameData candidate;
    candidate.formatVersion = header[1];
    Archive archive(bytes, true);
    candidate.Serialize(archive);
    if (header[1] >= 2)
    {
        archive(candidate.village, candidate.coins);
        for (auto& npc : candidate.legacies)
        {
            archive(npc.personalAge);
        }
        if (candidate.village.citizens.size() != 5)
        {
            error = "invalid_citizens";
            return false;
        }
    }
    if (header[1] >= 3)
    {
        for (auto& enemy : candidate.enemies)
        {
            archive(enemy.species);
        }
        archive(candidate.story);
    }
    if (header[1] >= 4)
    {
        archive(candidate.residentLives, candidate.capitalTreasury);
    }
    std::string validationError;
    if (!archive.Good() || !Validate(candidate, &validationError) || !candidate.story.Valid())
    {
        error = validationError.empty() ? "invalid_state" : validationError;
        return false;
    }
    data = std::move(candidate);
    return true;
}

bool SaveGame::Write(SaveGameData& data,
                     bool backupPrimary,
                     std::string& error,
                     bool storyCheckpoint)
{
    if (data.village.citizens.size() != 5)
    {
        error = "invalid_citizens";
        return false;
    }
    std::vector<char> bytes;
    Archive archive(bytes, false);
    data.Serialize(archive);
    archive(data.village, data.coins);
    for (auto& npc : data.legacies)
    {
        archive(npc.personalAge);
    }
    for (auto& enemy : data.enemies)
    {
        archive(enemy.species);
    }
    archive(data.story);
    archive(data.residentLives, data.capitalTreasury);
    std::string validationError;
    if (!archive.Good() || !Validate(data, &validationError) || !data.story.Valid())
    {
        error = validationError.empty() ? "invalid_or_oversized_state" : validationError;
        return false;
    }
    const auto target = storyCheckpoint ? Path().parent_path() / L"story_checkpoint.gse" : Path();
    const auto backup = std::filesystem::path(target.wstring() + L".bak");
    const auto temporary = std::filesystem::path(target.wstring() + L"." +
                                                 std::to_wstring(GetCurrentProcessId()) + L".tmp");
    std::error_code ec;
    std::filesystem::create_directories(target.parent_path(), ec);
    if (ec)
    {
        error = "create_directory_failed";
        return false;
    }
    const std::array<std::uint32_t, 4> header = {
        Magic, Version, static_cast<std::uint32_t>(bytes.size()), Checksum(bytes)};
    std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(header.data()), sizeof(header));
    file.write(bytes.data(), bytes.size());
    file.flush();
    file.close();
    if (!file)
    {
        error = "write_failed";
        std::filesystem::remove(temporary, ec);
        return false;
    }
    // Re-read before publication. Preserve the last known good primary as a backup.
    SaveGameData verification;
    if (!Read(temporary, verification, error))
    {
        std::filesystem::remove(temporary, ec);
        return false;
    }
    if (backupPrimary && !Read(target, verification, error))
    {
        error = "primary_changed_or_corrupt_" + error;
        std::filesystem::remove(temporary, ec);
        return false;
    }
    if (backupPrimary && !CopyFileW(target.c_str(), backup.c_str(), FALSE))
    {
        error = "backup_failed";
        std::filesystem::remove(temporary, ec);
        return false;
    }
    if (!MoveFileExW(
            temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        error = "replace_failed";
        std::filesystem::remove(temporary, ec);
        return false;
    }
    return true;
}
