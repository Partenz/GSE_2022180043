#include "stdafx.h"
#include "World.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <vector>

namespace
{
    Color Shade(Color c, float multiplier)
    {
        return { c.r * multiplier, c.g * multiplier, c.b * multiplier, c.a, c.emission };
    }
    Color Glow(Color color, float intensity) { color.emission = intensity; return color; }
    Point Offset(Point p, float x, float y) { return {p.x + x, p.y + y}; }
    double Blend(double a, double b, double t) { return a + (b - a) * t; }
}

std::uint64_t World::Hash(Coord x, Coord y)
{
    // Unsigned overflow is deliberate; deterministic for positive and negative cells.
    std::uint64_t h = static_cast<std::uint64_t>(x) * 0x9E3779B185EBCA87ULL;
    h ^= static_cast<std::uint64_t>(y) * 0xC2B2AE3D27D4EB4FULL;
    h ^= 20260908ULL;
    h ^= h >> 30; h *= 0xBF58476D1CE4E5B9ULL;
    h ^= h >> 27; h *= 0x94D049BB133111EBULL;
    return h ^ (h >> 31);
}

double World::Noise(double x, double y)
{
    const Coord ix = static_cast<Coord>(std::floor(x)), iy = static_cast<Coord>(std::floor(y));
    double u = x - ix, v = y - iy;
    u = u*u*(3.0-2.0*u); v = v*v*(3.0-2.0*v);
    auto value = [](Coord a, Coord b) { return (Hash(a,b) & 65535) / 65535.0; };
    return Blend(Blend(value(ix,iy),value(ix+1,iy),u),
        Blend(value(ix,iy+1),value(ix+1,iy+1),u),v);
}

World::Coord World::ChunkAt(double position)
{
    return static_cast<Coord>(std::floor(position / ChunkSize));
}

World::Tile World::GenerateTerrain(Coord x, Coord y)
{
    const auto hash = Hash(x,y);
    const double distance = std::hypot(static_cast<double>(x), static_cast<double>(y));
    const bool road = std::abs(static_cast<double>(x)) < 1.1 || std::abs(static_cast<double>(y)) < 1.1;
    Tile tile = { Ground::Grass, Prop::None, 0.88f + (hash % 100) * 0.0015f };
    if (road || distance < 2.8) tile.ground = Ground::Path;
    else if (distance > 11.0 && Noise(x * 0.065, y * 0.065) < 0.28)
        tile.ground = Ground::Water;
    else if ((hash >> 10) % 11 == 0) tile.ground = Ground::Flowers;

    if (tile.ground != Ground::Water && tile.ground != Ground::Path && distance > 7.5)
    {
        const double forest = Noise(x * 0.09 + 43.0, y * 0.09 - 17.0);
        if (hash % 100 < (forest > 0.47 ? 28 : 6)) tile.prop = Prop::Tree;
        else if (hash % 83 == 0) tile.prop = Prop::Rock;
        else if (hash % 347 == 0) tile.prop = Prop::Pillar;
    }
    return tile;
}

bool World::IsInteractable(Prop prop)
{
    return prop == Prop::Chest || prop == Prop::Herb || prop == Prop::Lore || prop == Prop::Shrine;
}

bool World::IsSolid(Prop prop)
{
    return prop != Prop::None && prop != Prop::Herb;
}

const wchar_t* World::ObjectName(Prop prop)
{
    switch (prop)
    {
    case Prop::Chest: return L"여행자의 보급 상자";
    case Prop::Herb: return L"별잎 약초";
    case Prop::Lore: return L"오래된 기록석";
    case Prop::Shrine: return L"잊힌 성소";
    default: return L"";
    }
}

World::Tile World::Generate(Coord x, Coord y)
{
    Tile tile = GenerateTerrain(x,y);
    // Accessible examples near home, independent of the procedural seed.
    if (x == 2 && y == 2) tile.prop = Prop::Chest;
    else if (x == -2 && y == 3) tile.prop = Prop::Herb;
    else if (x == 2 && y == -2) tile.prop = Prop::Lore;
    else if (x == -3 && y == -6) tile.prop = Prop::Shrine;
    else
    {
        if (std::hypot(static_cast<double>(x),static_cast<double>(y)) < 9.0 ||
            tile.ground == Ground::Water || tile.prop != Prop::None) return tile;
        // One candidate per 6x6 region. Floor division keeps negative coordinates stable.
        const Coord cellX = static_cast<Coord>(std::floor(static_cast<double>(x)/6.0));
        const Coord cellY = static_cast<Coord>(std::floor(static_cast<double>(y)/6.0));
        const auto hash = Hash(cellX,cellY);
        if (x != cellX*6+1+static_cast<Coord>(hash%4) ||
            y != cellY*6+1+static_cast<Coord>((hash>>8)%4)) return tile;
        // At least one unobstructed neighboring tile. Check terrain only to avoid recursion.
        bool accessible = false;
        for (const auto& step : {std::make_pair(-1,0),std::make_pair(1,0),
            std::make_pair(0,-1),std::make_pair(0,1)})
        {
            const Tile neighbor = GenerateTerrain(x+step.first,y+step.second);
            if (neighbor.ground != Ground::Water && neighbor.prop == Prop::None) accessible = true;
        }
        if (!accessible) return tile;
        const unsigned kind = static_cast<unsigned>((hash>>16)%10);
        tile.prop = kind < 4 ? Prop::Herb : kind < 7 ? Prop::Chest : kind < 9 ? Prop::Lore : Prop::Shrine;
    }
    return tile;
}

bool World::ObjectUsed(Coord x, Coord y) const
{
    return m_UsedObjects.find(std::make_pair(x,y)) != m_UsedObjects.end();
}

const World::Tile& World::GetTile(Coord x, Coord y)
{
    const Coord cx = ChunkAt(static_cast<double>(x)), cy = ChunkAt(static_cast<double>(y));
    const auto key = std::make_pair(cx,cy);
    auto found = m_Chunks.find(key);
    if (found == m_Chunks.end())
    {
        Chunk chunk;
        for (int row = 0; row < ChunkSize; ++row)
            for (int col = 0; col < ChunkSize; ++col)
                chunk.tiles[row * ChunkSize + col] = Generate(cx * ChunkSize + col, cy * ChunkSize + row);
        found = m_Chunks.emplace(key, chunk).first;
    }
    return found->second.tiles[static_cast<size_t>(y - cy * ChunkSize) * ChunkSize
        + static_cast<size_t>(x - cx * ChunkSize)];
}

void World::Stream()
{
    // Cover the inverse-projected viewport plus tall props; unload distant chunks.
    const int radius = static_cast<int>(std::ceil((m_Width / (128.0f * m_Zoom)
        + m_Height / (64.0f * m_Zoom) + 9.0f) / ChunkSize)) + 1;
    const Coord cx = ChunkAt(m_CameraX), cy = ChunkAt(m_CameraY);
    for (auto it = m_Chunks.begin(); it != m_Chunks.end(); )
    {
        if (std::abs(it->first.first - cx) > radius || std::abs(it->first.second - cy) > radius)
            it = m_Chunks.erase(it);
        else ++it;
    }
    for (Coord y = cy-radius; y <= cy+radius; ++y)
        for (Coord x = cx-radius; x <= cx+radius; ++x)
            GetTile(x * ChunkSize, y * ChunkSize);
}

bool World::Walkable(double x, double y)
{
    for (double dy : {-0.18,0.18})
        for (double dx : {-0.18,0.18})
        {
            const Tile& tile = GetTile(static_cast<Coord>(std::floor(x+dx+0.5)),
                static_cast<Coord>(std::floor(y+dy+0.5)));
            if (tile.ground == Ground::Water || IsSolid(tile.prop)) return false;
        }
    for (const House& house : m_Houses)
        if (std::abs(x-house.x) < 1.35 && std::abs(y-house.y) < 1.15) return false;
    if (std::hypot(x-3.0,y-3.0) < 0.65) return false;
    return true;
}

void World::Update(float dt, float screenX, float screenY, bool running)
{
    if (m_Paused) return;
    m_Time += dt;
    // Invert the isometric transform so W moves up the screen, not diagonally.
    double dx = screenX + screenY, dy = screenY - screenX;
    const double length = std::hypot(dx,dy);
    m_Moving = length > 0.0 && m_Dialog < 0 && m_ObjectMessage.empty();
    if (m_Moving)
    {
        const double step = (running ? 6.0 : 3.5) * dt / length;
        dx *= step; dy *= step;
        // Axis separation allows sliding along a blocked cell; capped dt avoids tunneling.
        if (Walkable(m_PlayerX+dx,m_PlayerY)) m_PlayerX += dx;
        if (Walkable(m_PlayerX,m_PlayerY+dy)) m_PlayerY += dy;
        m_Walk += dt * (running ? 15.0f : 10.0f);
    }
    const double follow = 1.0 - std::exp(-8.0 * dt);
    m_CameraX = Blend(m_CameraX,m_PlayerX,follow);
    m_CameraY = Blend(m_CameraY,m_PlayerY,follow);
    // Small scripted motions only. These are not simulated personalities or AI.
    if (m_Dialog != 0) m_Actors[0].y = std::sin(m_Time * 0.28) * 0.65;
    if (m_Dialog != 1) m_Actors[1].x = 2.0 + std::sin(m_Time * 0.22) * 0.7;
    if (m_Dialog != 2) m_Actors[2].y = -2.5 + std::sin(m_Time * 0.18) * 0.7;
}

void World::Zoom(int direction)
{
    m_Zoom = (std::max)(0.6f,(std::min)(1.8f,m_Zoom + direction * 0.1f));
}

void World::ReturnHome()
{
    m_PlayerX = m_CameraX = 0.0;
    m_PlayerY = m_CameraY = 2.5;
    m_Dialog = -1;
    m_ObjectTitle.clear();
    m_ObjectMessage.clear();
}

bool World::CanReach(double x, double y)
{
    const double distance = std::hypot(x-m_PlayerX,y-m_PlayerY);
    // Stop before the target's solid tile; prevent interaction across intervening obstacles.
    for (double step = 0.15; step < distance-0.8; step += 0.15)
        if (!Walkable(Blend(m_PlayerX,x,step/distance),Blend(m_PlayerY,y,step/distance))) return false;
    return true;
}

World::Interaction World::FindInteraction()
{
    Interaction nearest;
    double distance = 1.8;
    for (int i = 0; i < static_cast<int>(m_Actors.size()); ++i)
    {
        const double d = std::hypot(m_PlayerX-m_Actors[i].x,m_PlayerY-m_Actors[i].y);
        if (d < distance && CanReach(m_Actors[i].x,m_Actors[i].y))
        {
            nearest.actor = i;
            distance = d;
        }
    }
    const Coord px = static_cast<Coord>(std::floor(m_PlayerX+0.5));
    const Coord py = static_cast<Coord>(std::floor(m_PlayerY+0.5));
    for (Coord y = py-2; y <= py+2; ++y)
        for (Coord x = px-2; x <= px+2; ++x)
        {
            const Prop prop = Generate(x,y).prop;
            if (!IsInteractable(prop)) continue;
            const double d = std::hypot(m_PlayerX-x,m_PlayerY-y);
            if (d < distance && CanReach(static_cast<double>(x),static_cast<double>(y)))
            {
                nearest = {-1,x,y,prop};
                distance = d;
            }
        }
    return nearest;
}

void World::UseObject(Coord x, Coord y, Prop prop)
{
    const bool used = ObjectUsed(x,y);
    m_ObjectTitle = ObjectName(prop);
    switch (prop)
    {
    case Prop::Chest:
        if (used) m_ObjectMessage = L"상자는 비어 있다. 챙긴 물자는 이미 가방에 넣어 두었다.";
        else
        {
            const std::uint64_t amount = 3+Hash(x,y)%5;
            m_Fragments += amount;
            m_UsedObjects.emplace(x,y);
            m_ObjectMessage = L"누군가 다음 여행자를 위해 남겨 둔 물자다.\n빛 조각 "+std::to_wstring(amount)+L"개를 얻었다.";
        }
        break;
    case Prop::Herb:
        if (used) m_ObjectMessage = L"여린 뿌리가 남아 있다. 다시 자랄 수 있도록 그대로 두자.";
        else
        {
            ++m_Herbs;
            m_UsedObjects.emplace(x,y);
            m_ObjectMessage = L"잎 끝에서 희미한 빛이 난다. 뿌리를 다치지 않게 잎을 모았다.\n별잎 약초 1개를 얻었다.";
        }
        break;
    case Prop::Lore:
        {
            const wchar_t* records[] = {
                L"길을 잃은 이여, 불빛을 따라오라. 그대의 이름을 몰라도 자리는 비워 두겠다.",
                L"우리가 심은 나무의 그늘에서, 언젠가 모르는 누군가가 쉬어 가기를.",
                L"떠난 이를 대신할 수는 없어도, 그가 지키던 약속은 이어 갈 수 있다.",
                L"겨울을 넘긴 날, 우리는 빵 한 덩이를 나누었다. 마을은 그날을 봄이라 불렀다."
            };
            m_ObjectMessage = std::wstring(L"돌에 남은 글을 읽었다.\n\n")+records[Hash(x,y)%4];
            if (!used) { ++m_Records; m_UsedObjects.emplace(x,y); }
        }
        break;
    case Prop::Shrine:
        if (used) m_ObjectMessage = L"작은 불빛이 조용히 빛나고 있다. 이곳을 지나는 누군가에게 길잡이가 되어 줄 것이다.";
        else if (m_Herbs == 0) m_ObjectMessage = L"불이 꺼진 작은 성소다.\n별잎 약초 1개가 있으면 향을 피워 불을 밝힐 수 있을 것 같다.";
        else
        {
            --m_Herbs;
            ++m_Shrines;
            m_UsedObjects.emplace(x,y);
            m_ObjectMessage = L"별잎 약초 1개를 바치자 따뜻한 불빛이 피어났다.\n잊힌 성소에 다시 빛을 밝혔다.";
        }
        break;
    default:
        m_ObjectTitle.clear(); m_ObjectMessage.clear();
        break;
    }
}

void World::Interact()
{
    if (m_Paused) return;
    if (m_Dialog >= 0) { m_Dialog = -1; return; }
    if (!m_ObjectMessage.empty()) { m_ObjectTitle.clear(); m_ObjectMessage.clear(); return; }
    const Interaction target = FindInteraction();
    m_Moving = false;
    if (target.actor >= 0) m_Dialog = target.actor;
    else if (IsInteractable(target.object)) UseObject(target.x,target.y,target.object);
}

Point World::Project(double x, double y, float height) const
{
    const double dx = x-m_CameraX, dy = y-m_CameraY;
    return { m_Width * 0.5f + static_cast<float>(dx-dy) * 32.0f * m_Zoom,
        m_Height * 0.52f + static_cast<float>(dx+dy) * 16.0f * m_Zoom - height * m_Zoom };
}

void World::Diamond(Renderer& r, double x, double y, float radius, Color color)
{
    r.Polygon({Project(x-radius,y-radius), Project(x+radius,y-radius),
        Project(x+radius,y+radius), Project(x-radius,y+radius)},color);
}

void World::DrawProp(Renderer& r, double x, double y, Prop prop, float tint)
{
    if (IsInteractable(prop))
    {
        DrawObject(r,static_cast<Coord>(x),static_cast<Coord>(y),prop);
        return;
    }
    const Point p = Project(x,y);
    const float z = m_Zoom;
    r.Ellipse(Offset(p,13*z,3*z),25*z,10*z,{0.07f,0.12f,0.11f,0.22f});
    if (prop == Prop::Tree)
    {
        const float height = (68.0f + tint * 18.0f) * z;
        r.Rect(p.x-4*z,p.y-30*z,8*z,30*z,{0.27f,0.21f,0.14f});
        const Color leaf = Shade({0.20f,0.34f,0.25f},tint);
        for (int layer = 0; layer < 3; ++layer)
        {
            const float bottom = p.y - (18+layer*18)*z;
            const float half = (29-layer*6)*z;
            const Point top = {p.x,p.y-height-layer*3*z};
            r.Polygon({top,{p.x+half,bottom},{p.x,bottom+8*z},{p.x-half,bottom}},leaf);
            r.Polygon({top,{p.x,bottom+8*z},{p.x-half,bottom}},Shade(leaf,1.17f));
        }
    }
    else if (prop == Prop::Rock)
    {
        r.Polygon({Offset(p,-15*z,-3*z),Offset(p,-10*z,-19*z),Offset(p,6*z,-23*z),
            Offset(p,17*z,-8*z),Offset(p,11*z,3*z),Offset(p,-5*z,6*z)}, {0.43f,0.47f,0.42f});
        r.Polygon({Offset(p,-10*z,-19*z),Offset(p,6*z,-23*z),Offset(p,3*z,-7*z),
            Offset(p,-15*z,-3*z)}, {0.57f,0.60f,0.52f});
    }
    else if (prop == Prop::Pillar)
    {
        Diamond(r,x,y,0.45f,{0.36f,0.41f,0.38f});
        r.Polygon({Offset(p,-9*z,-4*z),Offset(p,-9*z,-48*z),Offset(p,0,-54*z),
            Offset(p,0,1*z)}, {0.62f,0.63f,0.52f});
        r.Polygon({Offset(p,0,1*z),Offset(p,0,-54*z),Offset(p,11*z,-49*z),
            Offset(p,11*z,-5*z)}, {0.43f,0.48f,0.43f});
        r.Line(Offset(p,1*z,-38*z),Offset(p,6*z,-31*z),2*z,{0.20f,0.29f,0.26f});
        r.Ellipse(Offset(p,2*z,-26*z),2*z,5*z,{0.85f,0.71f,0.38f,0.8f});
    }
}

void World::DrawObject(Renderer& r, Coord x, Coord y, Prop prop)
{
    const Point p = Project(static_cast<double>(x),static_cast<double>(y));
    const float z = m_Zoom;
    const bool used = ObjectUsed(x,y);
    const Color gold = {0.90f,0.73f,0.43f};
    auto at = [&](float dx, float dy) { return Offset(p,dx*z,dy*z); };
    r.Ellipse(at(4,2),19*z,7*z,{0.07f,0.12f,0.11f,0.25f});
    float markerHeight = 30;
    if (prop == Prop::Chest)
    {
        r.Polygon({at(-17,-5),at(4,4),at(4,-12),at(-17,-21)},{0.50f,0.32f,0.17f});
        r.Polygon({at(4,4),at(19,-5),at(19,-21),at(4,-12)},{0.32f,0.23f,0.14f});
        r.Polygon({at(-17,-21),at(-2,-30),at(19,-21),at(4,-12)},
            used ? Color{0.12f,0.15f,0.12f} : Color{0.65f,0.44f,0.22f});
        if (used)
        {
            r.Polygon({at(-17,-21),at(-2,-30),at(-3,-44),at(-18,-35)},{0.52f,0.36f,0.21f});
            r.Line(at(-18,-35),at(-3,-44),2*z,gold);
        }
        r.Line(at(-12,-19),at(-12,-4),2*z,{0.72f,0.61f,0.35f});
        r.Line(at(0,-14),at(0,1),2*z,{0.72f,0.61f,0.35f});
        r.Rect(p.x-5*z,p.y-12*z,5*z,6*z,used ? Color{0.34f,0.31f,0.23f} : gold);
        markerHeight = 43;
    }
    else if (prop == Prop::Herb)
    {
        r.Ellipse(p,12*z,5*z,{0.26f,0.31f,0.19f});
        r.Line(at(0,0),at(0,used ? -5.0f : -19.0f),2*z,{0.40f,0.57f,0.28f});
        if (used)
        {
            r.Line(at(-4,0),at(-2,-5),2*z,{0.34f,0.43f,0.25f});
            r.Line(at(3,0),at(4,-4),2*z,{0.34f,0.43f,0.25f});
        }
        else
        {
            for (int i = 0; i < 3; ++i)
            {
                const float h = -6.0f-i*5;
                r.Polygon({at(0,h),at(-12+i*2.0f,h-7),at(-9+i*2.0f,h+1)},
                    {0.43f,0.63f,0.34f});
                r.Polygon({at(0,h),at(10-i*2.0f,h-8),at(9-i*2.0f,h)},
                    {0.58f,0.73f,0.42f});
            }
            r.Ellipse(at(0,-22),4*z,4*z,Glow({0.84f,0.78f,0.95f},1.8f));
            r.Ellipse(at(0,-22),2*z,2*z,gold);
        }
    }
    else if (prop == Prop::Lore)
    {
        DrawProp(r,static_cast<double>(x),static_cast<double>(y),Prop::Pillar,1);
        for (int i = 0; i < 3; ++i)
            r.Line(at(-7,-35+i*6.0f),at(-2,-38+i*6.0f),z,
                used ? Color{0.45f,0.75f,0.73f} : gold);
        markerHeight = 65;
    }
    else if (prop == Prop::Shrine)
    {
        Diamond(r,static_cast<double>(x),static_cast<double>(y),0.45f,{0.51f,0.51f,0.42f});
        r.Rect(p.x-15*z,p.y-43*z,7*z,40*z,{0.50f,0.54f,0.47f});
        r.Rect(p.x+8*z,p.y-43*z,7*z,40*z,{0.37f,0.44f,0.40f});
        r.Polygon({at(-21,-40),at(0,-61),at(21,-40)}, {0.57f,0.59f,0.49f});
        r.Polygon({at(-13,-40),at(0,-52),at(13,-40)}, {0.29f,0.38f,0.34f});
        r.Rect(p.x-7*z,p.y-17*z,14*z,13*z,{0.34f,0.37f,0.31f});
        r.Ellipse(at(0,-17),9*z,3*z,{0.60f,0.55f,0.39f});
        if (used)
        {
            // Render only the luminous source; post-processing supplies the halo.
            r.Polygon({at(-5,-19),at(0,-35+std::sin(m_Time*5)*2),at(6,-19)},
                Glow({1.0f,0.77f,0.30f},5.0f));
            r.Ellipse(at(0,-24),2*z,5*z,Glow({1.0f,0.95f,0.64f},8.0f));
        }
        markerHeight = 71;
    }
    if (!used)
    {
        const float floatY = -markerHeight + std::sin(m_Time*2.0f)*2;
        // A small translucent glint identifies untouched objects without triggering occlusion fades.
        r.Polygon({at(0,floatY-3),at(3,floatY),at(0,floatY+3),at(-3,floatY)},
            {gold.r,gold.g,gold.b,0.85f});
    }
}

void World::DrawHouse(Renderer& r, const House& h)
{
    const float z = m_Zoom;
    auto at = [&](double dx, double dy, float height) { return Project(h.x+dx,h.y+dy,height); };
    r.Ellipse(at(0.65,0.5,0),75*z,26*z,{0.08f,0.12f,0.10f,0.25f});
    const Point left = at(-1.15,0.95,0), front = at(1.15,0.95,0), right = at(1.15,-0.95,0);
    const Point lt = at(-1.15,0.95,50), ft = at(1.15,0.95,50), rt = at(1.15,-0.95,50);
    r.Polygon({left,front,ft,lt},{0.70f,0.64f,0.48f});
    r.Polygon({front,right,rt,ft},{0.48f,0.46f,0.35f});
    for (double x : {-1.15,0.0,1.15}) r.Line(at(x,0.96,0),at(x,0.96,50),4*z,{0.29f,0.25f,0.18f});
    for (double y : {-0.95,0.95}) r.Line(at(1.16,y,0),at(1.16,y,50),4*z,{0.25f,0.23f,0.17f});
    r.Line(at(-1.15,0.96,12),at(1.15,0.96,12),4*z,{0.40f,0.36f,0.27f});
    // Front door and warm window are geometry on the two visible walls.
    r.Polygon({at(0.22,0.97,0),at(0.78,0.97,0),at(0.78,0.97,32),at(0.22,0.97,32)},
        {0.25f,0.23f,0.17f});
    r.Polygon({at(-0.88,0.98,23),at(-0.32,0.98,23),at(-0.32,0.98,39),at(-0.88,0.98,39)},
        Glow({0.92f,0.69f,0.33f},3.2f));
    r.Line(at(-0.60,0.99,23),at(-0.60,0.99,39),2*z,{0.40f,0.31f,0.20f});
    r.Polygon({at(1.18,-0.50,23),at(1.18,0.18,23),at(1.18,0.18,38),at(1.18,-0.50,38)},
        Glow({0.80f,0.58f,0.28f},2.5f));
    // Ridge follows the world X axis. Far roof first, then the near slope and gable.
    const Point ridgeA = at(-1.38,0,83), ridgeB = at(1.38,0,83);
    r.Polygon({at(-1.38,-1.20,49),at(1.38,-1.20,49),ridgeB,ridgeA},Shade(h.roof,0.85f));
    r.Polygon({ridgeA,ridgeB,at(1.38,1.20,49),at(-1.38,1.20,49)},h.roof);
    r.Polygon({ridgeB,at(1.38,-1.20,49),at(1.38,1.20,49)},Shade(h.roof,0.7f));
    for (double x : {-1.1,-0.55,0.0,0.55,1.1})
        r.Line(at(x,0,83),at(x,1.20,49),1*z,Shade(h.roof,1.25f));
    r.Line(ridgeA,ridgeB,3*z,Shade(h.roof,1.4f));
    const Point chimney = at(-0.7,-0.35,71);
    r.Rect(chimney.x-5*z,chimney.y-22*z,10*z,25*z,{0.40f,0.38f,0.32f});
    r.Rect(chimney.x-7*z,chimney.y-24*z,14*z,5*z,{0.53f,0.50f,0.42f});
    for (int i = 0; i < 3; ++i)
    {
        const float rise = std::fmod(m_Time*8+i*13.0f,40.0f);
        r.Ellipse(Offset(chimney,(std::sin(m_Time+i)*4+rise*0.18f)*z,(-30-rise)*z),
            (5+rise*0.13f)*z,(4+rise*0.09f)*z,{0.77f,0.77f,0.65f,0.18f*(1-rise/40)});
    }
}

void World::DrawPerson(Renderer& r, double x, double y, Color coat, bool player)
{
    const Point p = Project(x,y);
    const float z = m_Zoom;
    const float bob = player && m_Moving ? std::sin(m_Walk) * 1.4f * z : 0.0f;
    r.Ellipse(Offset(p,3*z,2*z),10*z,4*z,{0.05f,0.10f,0.09f,0.33f});
    const Point b = Offset(p,0,bob);
    const float stride = player && m_Moving ? std::sin(m_Walk)*3*z : 0;
    r.Line(Offset(b,-3*z,-11*z),Offset(p,-4*z+stride,0),4*z,{0.20f,0.23f,0.22f});
    r.Line(Offset(b,3*z,-11*z),Offset(p,4*z-stride,0),4*z,{0.16f,0.19f,0.18f});
    r.Polygon({Offset(b,-6*z,-28*z),Offset(b,5*z,-28*z),Offset(b,9*z,-9*z),
        Offset(b,-9*z,-9*z)},Shade(coat,0.7f));
    r.Polygon({Offset(b,-5*z,-28*z),Offset(b,4*z,-28*z),Offset(b,5*z,-12*z),
        Offset(b,-6*z,-12*z)},coat);
    r.Line(Offset(b,-5*z,-16*z),Offset(b,6*z,-16*z),2*z,{0.31f,0.26f,0.18f});
    r.Ellipse(Offset(b,0,-33*z),5*z,6*z,{0.80f,0.65f,0.45f});
    r.Polygon({Offset(b,-6*z,-33*z),Offset(b,-5*z,-39*z),Offset(b,4*z,-40*z),
        Offset(b,6*z,-33*z)},player ? Color{0.27f,0.24f,0.20f} : Shade(coat,0.65f));
    if (player)
    {
        r.Line(Offset(b,7*z,-23*z),Offset(b,12*z,-4*z),2*z,{0.72f,0.65f,0.43f});
        r.Ellipse(Offset(b,10*z,-21*z),3*z,4*z,Glow({1.0f,0.78f,0.32f},6.0f));
        r.Polygon({Offset(b,0,-52*z),Offset(b,4*z,-47*z),Offset(b,0,-43*z),
            Offset(b,-4*z,-47*z)},{0.94f,0.80f,0.49f});
    }
}

void World::DrawHearth(Renderer& r)
{
    const Point p = Project(3,3);
    const float z = m_Zoom;
    // No ground-space glow rings: the HDR flame becomes the bloom source.
    Diamond(r,3,3,0.6f,{0.42f,0.43f,0.35f});
    r.Rect(p.x-4*z,p.y-34*z,8*z,32*z,{0.30f,0.28f,0.22f});
    r.Polygon({Offset(p,-14*z,-32*z),Offset(p,14*z,-32*z),Offset(p,8*z,-23*z),
        Offset(p,-8*z,-23*z)},{0.34f,0.29f,0.20f});
    const float flicker = std::sin(m_Time*7)*3*z;
    r.Polygon({Offset(p,-10*z,-32*z),Offset(p,-5*z,-45*z),Offset(p,-1*z,-40*z),
        Offset(p,4*z,-53*z+flicker),Offset(p,10*z,-32*z)},Glow({0.93f,0.48f,0.17f},4.0f));
    r.Polygon({Offset(p,-5*z,-31*z),Offset(p,0,-45*z+flicker),Offset(p,5*z,-31*z)},
        Glow({1.0f,0.84f,0.43f},7.0f));
}

void World::Draw(Renderer& r)
{
    m_Width = static_cast<float>(r.Width()); m_Height = static_cast<float>(r.Height());
    Stream();
    r.Begin({0.12f,0.20f,0.19f});
    struct Item { double x,y,depth; int type,index; Prop prop; float tint; };
    std::vector<Item> items;
    const int reach = static_cast<int>(std::ceil(m_Width / (128*m_Zoom) + m_Height / (64*m_Zoom))) + 9;
    const Coord centerX = static_cast<Coord>(std::floor(m_CameraX));
    const Coord centerY = static_cast<Coord>(std::floor(m_CameraY));
    for (Coord y = centerY-reach; y <= centerY+reach; ++y)
        for (Coord x = centerX-reach; x <= centerX+reach; ++x)
        {
            const Point p = Project(static_cast<double>(x),static_cast<double>(y));
            if (p.x < -110*m_Zoom || p.x > m_Width+110*m_Zoom ||
                p.y < -40*m_Zoom || p.y > m_Height+150*m_Zoom) continue;
            const Tile& tile = GetTile(x,y);
            Color color = {0.34f,0.43f,0.28f};
            if (tile.ground == Ground::Path) color = {0.56f,0.53f,0.40f};
            if (tile.ground == Ground::Water) color = {0.22f,0.38f,0.40f};
            if (tile.ground == Ground::Flowers) color = {0.38f,0.46f,0.29f};
            Diamond(r,static_cast<double>(x),static_cast<double>(y),0.5f,Shade(color,tile.tint));
            const auto h = Hash(x,y);
            if (tile.ground == Ground::Water)
            {
                const float wave = std::sin(m_Time*1.7f + static_cast<float>(h%100)) * 3*m_Zoom;
                r.Line(Offset(p,-10*m_Zoom,wave),Offset(p,9*m_Zoom,wave),m_Zoom,
                    {0.59f,0.73f,0.66f,0.28f});
            }
            else if (tile.ground == Ground::Path && h%3 == 0)
            {
                r.Line(Offset(p,-8*m_Zoom,0),Offset(p,-1*m_Zoom,3*m_Zoom),m_Zoom,
                    {0.36f,0.37f,0.29f,0.3f});
                r.Line(Offset(p,6*m_Zoom,-4*m_Zoom),Offset(p,11*m_Zoom,-2*m_Zoom),m_Zoom,
                    {0.76f,0.70f,0.53f,0.5f});
            }
            else if (tile.ground == Ground::Flowers)
            {
                for (int i = 0; i < 3; ++i)
                    r.Rect(p.x+(i*9-10)*m_Zoom,p.y+((h>>(i*3))%7-3.0f)*m_Zoom,
                        2*m_Zoom,2*m_Zoom,{0.85f,0.74f,0.44f});
            }
            if (tile.prop != Prop::None)
                items.push_back({static_cast<double>(x),static_cast<double>(y),
                    static_cast<double>(x+y),0,0,tile.prop,tile.tint});
        }
    if (m_ShowChunks)
        for (const auto& entry : m_Chunks)
        {
            const double x = static_cast<double>(entry.first.first * ChunkSize) - 0.5;
            const double y = static_cast<double>(entry.first.second * ChunkSize) - 0.5;
            r.Line(Project(x,y),Project(x+ChunkSize,y),1,{0.83f,0.87f,0.58f,0.6f});
            r.Line(Project(x,y),Project(x,y+ChunkSize),1,{0.83f,0.87f,0.58f,0.6f});
        }
    for (int i = 0; i < static_cast<int>(m_Houses.size()); ++i)
        items.push_back({m_Houses[i].x,m_Houses[i].y,m_Houses[i].x+m_Houses[i].y+1.8,1,i,Prop::None,1});
    for (int i = 0; i < static_cast<int>(m_Actors.size()); ++i)
        items.push_back({m_Actors[i].x,m_Actors[i].y,m_Actors[i].x+m_Actors[i].y,2,i,Prop::None,1});
    items.push_back({3,3,6,3,0,Prop::None,1});
    items.push_back({m_PlayerX,m_PlayerY,m_PlayerX+m_PlayerY,4,0,Prop::None,1});
    std::stable_sort(items.begin(),items.end(),[](const Item& a, const Item& b) { return a.depth < b.depth; });
    const Point playerFeet = Project(m_PlayerX,m_PlayerY);
    // Include the walking bob and carried lantern, but not the floating marker.
    const Point playerTopLeft = Offset(playerFeet,-12*m_Zoom,-43*m_Zoom);
    const Point playerBottomRight = Offset(playerFeet,15*m_Zoom,3*m_Zoom);
    bool playerDrawn = false;
    for (const Item& item : items)
    {
        const Point p = Project(item.x,item.y);
        if (p.x < -220*m_Zoom || p.x > m_Width+220*m_Zoom ||
            p.y < -150*m_Zoom || p.y > m_Height+200*m_Zoom) continue;
        const size_t objectStart = r.GeometryMark();
        switch (item.type)
        {
        case 0: DrawProp(r,item.x,item.y,item.prop,item.tint); break;
        case 1: DrawHouse(r,m_Houses[item.index]); break;
        case 2: DrawPerson(r,item.x,item.y,m_Actors[item.index].coat,false); break;
        case 3: DrawHearth(r); break;
        case 4: DrawPerson(r,item.x,item.y,{0.31f,0.53f,0.51f},true); break;
        }
        // Use actual painter order (including equal-depth ties), not distance alone.
        // NPCs remain opaque; houses, trees, rocks, pillars and the hearth can fade.
        if (playerDrawn && (item.type == 0 || item.type == 1 || item.type == 3))
            r.FadeOccluder(objectStart,playerTopLeft,playerBottomRight,0.20f);
        if (item.type == 4) playerDrawn = true;
    }
    // Complete the world image first. HUD, prompts and Korean text remain sharp.
    r.FinishWorld();
    DrawHUD(r);
    r.Flush();
}

void World::DrawHUD(Renderer& r)
{
    const Color ink = {0.90f,0.87f,0.75f}, muted = {0.64f,0.71f,0.65f};
    const Color gold = {0.90f,0.73f,0.43f};
    const bool wide = m_Width >= 800 && m_Height >= 550;
    r.Rect(20,20,wide ? 302.0f : 280.0f,138,{0.08f,0.14f,0.14f,0.93f});
    r.Rect(20,20,3,138,gold);
    r.Text(38,44,"LIFE / WORLD STUDY  01",gold);
    const bool village = std::hypot(m_PlayerX,m_PlayerY) < 10;
    r.Text(38,70,village ? "Hearthfield" : "The Unwritten Wilds",ink,true);
    r.Text(38,94,"Quarter-view rendering prototype",muted);
    r.Text(38,120,L"약초 "+std::to_wstring(m_Herbs)+L"  ·  빛 조각 "+std::to_wstring(m_Fragments),ink);
    r.Text(38,144,L"기록석 "+std::to_wstring(m_Records)+L"  ·  밝힌 성소 "+std::to_wstring(m_Shrines),muted);

    if (wide)
    {
        const float mx = m_Width-160, my = 38;
        r.Rect(mx-12,my-18,140,168,{0.08f,0.14f,0.14f,0.93f});
        const Coord px = static_cast<Coord>(std::floor(m_PlayerX+0.5));
        const Coord py = static_cast<Coord>(std::floor(m_PlayerY+0.5));
        for (int y = -10; y <= 10; ++y)
            for (int x = -10; x <= 10; ++x)
            {
                const Tile tile = Generate(px+x,py+y);
                Color c = {0.29f,0.37f,0.25f};
                if (tile.ground == Ground::Water) c = {0.21f,0.39f,0.43f};
                else if (tile.ground == Ground::Path) c = {0.63f,0.57f,0.39f};
                else if (tile.prop == Prop::Tree) c = {0.15f,0.27f,0.22f};
                if (IsInteractable(tile.prop))
                    c = ObjectUsed(px+x,py+y) ? Color{0.42f,0.48f,0.43f} : gold;
                r.Rect(mx+(x+10)*5.0f,my+(y+10)*5.0f,5,5,c);
            }
        r.Ellipse({mx+52.5f,my+52.5f},3,3,gold);
        r.Text(mx,my+124,"LOCAL MAP / X-Y",muted);
        r.Text(mx,my+140,"SEED 20260908",gold);
    }

    const Interaction target = FindInteraction();
    if ((target.actor >= 0 || IsInteractable(target.object)) && m_Dialog < 0 && m_ObjectMessage.empty())
    {
        const bool actor = target.actor >= 0;
        const Point p = actor ? Project(m_Actors[target.actor].x,m_Actors[target.actor].y,60) :
            Project(static_cast<double>(target.x),static_cast<double>(target.y),88);
        std::wstring prompt = L"E / 대화";
        if (!actor)
        {
            prompt = L"E / ";
            prompt += ObjectName(target.object);
            if (ObjectUsed(target.x,target.y)) prompt += L" (확인)";
        }
        const float boxWidth = actor ? 92.0f : 280.0f;
        const float left = (std::max)(8.0f,(std::min)(p.x-boxWidth*0.5f,m_Width-boxWidth-8));
        r.Rect(left,p.y-19,boxWidth,28,{0.08f,0.14f,0.14f,0.9f});
        r.Text(left+10,p.y,prompt,gold);
    }

    const float bottom = m_Height-108;
    r.Rect(20,bottom,m_Width-40,88,{0.08f,0.14f,0.14f,0.94f});
    r.Text(34,bottom+19,wide ? "WASD / ARROWS  Move     SHIFT  Run     WHEEL / +/-  Zoom     E  Interact" :
        "WASD Move   E Interact   R Home",ink);
    std::ostringstream status;
    status << std::fixed << std::setprecision(1) << "X " << m_PlayerX << "  Y " << m_PlayerY;
    if (wide) status << "     CHUNKS " << m_Chunks.size() << "     C Grid   R Home   P Pause   ESC Exit";
    r.Text(34,bottom+36,status.str(),muted);
    const auto& effects = r.Post().Options();
    auto onOff = [](bool enabled) { return enabled ? "ON" : "OFF"; };
    std::ostringstream fx;
    if (!r.Post().Available()) fx << "FX UNAVAILABLE / see console";
    else
    {
        fx << "F1 FX " << onOff(effects.enabled);
        if (wide) fx << "   F2 Bloom " << onOff(effects.bloom)
            << "   F3 Vignette " << onOff(effects.vignette)
            << "   F4 Edge blur " << onOff(effects.edgeBlur)
            << "   F5 HDR " << onOff(effects.toneMapping);
        else fx << "   F2-F5 Effects";
    }
    r.Text(34,bottom+56,fx.str(),gold);
    std::ostringstream exposure;
    exposure << std::fixed << std::setprecision(2) << "[ / ] Exposure " << effects.exposure << "   F6 Reset";
    r.Text(34,bottom+74,exposure.str(),muted);

    if (m_Dialog >= 0 || !m_ObjectMessage.empty())
    {
        const bool dialogue = m_Dialog >= 0;
        const std::wstring title = dialogue ? m_Actors[m_Dialog].name : m_ObjectTitle;
        const std::wstring body = dialogue ? m_Actors[m_Dialog].line : m_ObjectMessage;
        const float width = (std::min)(620.0f,m_Width-40);
        const float textWidth = (std::max)(1.0f,width-36);
        const std::wstring footer = dialogue ? L"고정 대화 예시 · AI 미연결 · E 닫기" : L"E 닫기";
        const int nameLines = r.TextLines(title,textWidth,true);
        const int bodyLines = r.TextLines(body,textWidth);
        const int footerLines = r.TextLines(footer,textWidth);
        const float bodyBaseline = 30.0f + nameLines*28.0f;
        const float footerBaseline = bodyBaseline + bodyLines*24.0f + 8.0f;
        const float height = footerBaseline + (footerLines-1)*24.0f + 18.0f;
        const float x = (m_Width-width)*0.5f, y = bottom-height-12;
        r.Rect(x,y,width,height,{0.09f,0.15f,0.15f,0.98f});
        r.Rect(x,y,3,height,gold);
        r.Text(x+18,y+30,title,gold,true,textWidth);
        // Fixed short preview; AI generation will replace this in a later milestone.
        r.Text(x+18,y+bodyBaseline,body,ink,false,textWidth);
        r.Text(x+18,y+footerBaseline,footer,muted,false,textWidth);
    }
    if (m_Paused)
    {
        r.Rect(m_Width*0.5f-85,130,170,40,{0.08f,0.14f,0.14f,0.95f});
        r.Text(m_Width*0.5f-60,156,"PAUSED / P",gold,true);
    }
}
