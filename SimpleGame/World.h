#pragma once
#include "Renderer.h"
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <utility>

// Rendering prototype only: transient world, no saves, AI service or death rules.
class World
{
public:
    void Update(float dt, float screenX, float screenY, bool running);
    void Draw(Renderer& renderer);
    void Zoom(int direction);
    void ReturnHome();
    void Interact();
    void ToggleChunks() { m_ShowChunks = !m_ShowChunks; }
    void TogglePause() { m_Paused = !m_Paused; }

private:
    using Coord = std::int64_t;
    static const int ChunkSize = 16;
    enum class Ground { Grass, Path, Water, Flowers };
    enum class Prop { None, Tree, Rock, Pillar, Chest, Herb, Lore, Shrine };
    struct Tile { Ground ground; Prop prop; float tint; };
    struct Chunk { std::array<Tile, ChunkSize * ChunkSize> tiles; };
    struct Actor { double x, y; Color coat; const wchar_t* name; const wchar_t* line; };
    struct House { double x, y; Color roof; };
    struct Interaction
    {
        int actor = -1;
        Coord x = 0, y = 0;
        Prop object = Prop::None;
    };
    std::map<std::pair<Coord, Coord>, Chunk> m_Chunks;
    std::array<Actor, 3> m_Actors = {{
        { -1.2, 0.0, {0.67f,0.40f,0.23f}, L"마라 / 불꽃지기", L"돌아오는 이들을 위해, 이 불은 꺼뜨리지 않아요." },
        { 2.0, 0.0, {0.40f,0.51f,0.59f}, L"엘리안 / 여행자", L"저 오래된 돌 너머에는 아직 아무도 모르는 길이 있어요." },
        { 0.0, -2.5, {0.54f,0.44f,0.63f}, L"이보 / 정원사", L"오늘 조금만 돌봐 주면, 내일은 새싹이 돋아날 거예요." }
    }};
    std::array<House, 3> m_Houses = {{
        {-4.0,-3.0,{0.46f,0.24f,0.19f}},
        {3.0,-4.0,{0.29f,0.36f,0.38f}},
        {-5.0,2.0,{0.48f,0.34f,0.22f}}
    }};
    double m_PlayerX = 0.0, m_PlayerY = 2.5;
    double m_CameraX = 0.0, m_CameraY = 2.5;
    float m_Zoom = 1.0f, m_Time = 0.0f, m_Walk = 0.0f;
    float m_Width = 1280.0f, m_Height = 800.0f;
    bool m_ShowChunks = false, m_Paused = false, m_Moving = false;
    int m_Dialog = -1;
    // Changes outlive chunk eviction, but not application exit.
    std::set<std::pair<Coord, Coord>> m_UsedObjects;
    std::uint64_t m_Herbs = 0, m_Fragments = 0, m_Records = 0, m_Shrines = 0;
    std::wstring m_ObjectTitle, m_ObjectMessage;

    static std::uint64_t Hash(Coord x, Coord y);
    static double Noise(double x, double y);
    static Coord ChunkAt(double position);
    static Tile Generate(Coord x, Coord y);
    static Tile GenerateTerrain(Coord x, Coord y);
    static bool IsInteractable(Prop prop);
    static bool IsSolid(Prop prop);
    static const wchar_t* ObjectName(Prop prop);
    bool ObjectUsed(Coord x, Coord y) const;
    Interaction FindInteraction();
    bool CanReach(double x, double y);
    void UseObject(Coord x, Coord y, Prop prop);
    const Tile& GetTile(Coord x, Coord y);
    void Stream();
    bool Walkable(double x, double y);
    Point Project(double x, double y, float height = 0.0f) const;
    void Diamond(Renderer& r, double x, double y, float radius, Color color);
    void DrawProp(Renderer& r, double x, double y, Prop prop, float tint);
    void DrawObject(Renderer& r, Coord x, Coord y, Prop prop);
    void DrawHouse(Renderer& r, const House& house);
    void DrawPerson(Renderer& r, double x, double y, Color coat, bool player);
    void DrawHearth(Renderer& r);
    void DrawHUD(Renderer& r);
};
