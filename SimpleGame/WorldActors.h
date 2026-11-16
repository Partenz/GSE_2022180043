#pragma once
#include "WorldActor.h"
#include "RenderTypes.h"
#include "TerrainTypes.h"
#include "NpcLife.h"
#include <array>
#include <string>

class HouseActor;

class NPCActor : public WorldActor
{
public:

    NPCActor(World& world,
             double x,
             double y,
             Color coat,
             std::wstring name,
             std::wstring line,
             int patrol = -1);
    void Update(float dt) override;
    void Draw(Renderer& renderer) const override;

    bool CanInteract() const override
    {
        return IsVisible();
    }

    void Interact() override;
    virtual void TakeDamage(float amount);
    void AssignResidence(HouseActor& house, const char* village, int number);
    void AssignCastleResidence(Actor& castle, int recipeIndex);

    virtual std::wstring Dialogue() const
    {
        return line + (residenceId ? L"\n거주지: " + residenceName : L"") +
               (life.enabled
                    ? L"\n현재 활동: " + std::wstring(life.traveling ? L"이동 중 · " : L"") +
                          life.activity + L"\n목적지: " + life.destinationName + L"\n체력 " +
                          std::to_wstring(static_cast<int>(life.state.health)) + L" · 기력 " +
                          std::to_wstring(static_cast<int>(life.state.energy)) + L" · 소지금 " +
                          std::to_wstring(life.state.coins) + L" · 물품 " +
                          std::to_wstring(life.state.goods)
                    : L"");
    }

    Color coat;
    std::wstring name;
    std::wstring line;
    ActorId residenceId = 0;
    Position2D residence;
    std::string villageId;
    int homeNumber = 0;
    std::wstring residenceName;
    std::string appearanceId = "NPC_Common";
    NpcLife life;

private:

    bool m_Essential = false;
};

class HouseActor : public WorldActor
{
public:

    HouseActor(World& world, double x, double y, Color roof);
    void Draw(Renderer& renderer) const override;
    bool CanInteract() const override;
    void Interact() override;
    std::wstring InteractionLabel() const override;

    Position2D InteractionPosition() const override
    {
        return {X() + 0.5, Y() + 1.65};
    }

    Color roof;
    ActorId residentId = 0;
    std::wstring residentName;
    std::string villageId;
    int number = 0;
};

class HearthActor : public WorldActor
{
public:

    explicit HearthActor(World& world);
    void Draw(Renderer& renderer) const override;
};

class PropActor : public WorldActor
{
public:

    PropActor(World& world, std::int64_t x, std::int64_t y, Prop prop, float tint);
    void Draw(Renderer& renderer) const override;
    bool CanInteract() const override;
    void Interact() override;
    std::wstring InteractionLabel() const override;

    float InteractionHeight() const override
    {
        return 88.0f;
    }

    std::int64_t tileX;
    std::int64_t tileY;
    Prop prop;
    float tint;
};

class TerrainChunkActor : public WorldActor
{
public:

    TerrainChunkActor(World& world, std::int64_t cx, std::int64_t cy);
    void Draw(Renderer& renderer) const override;
    std::int64_t cx;
    std::int64_t cy;
    std::array<Tile, TerrainChunkSize * TerrainChunkSize> tiles;
    mutable std::array<Color, (TerrainChunkSize + 1) * (TerrainChunkSize + 1)> groundCorners = {};
    mutable bool colorsReady = false;
};

class WorldEffectsActor : public WorldActor
{
public:

    explicit WorldEffectsActor(World& world);
    void Draw(Renderer& renderer) const override;
};

class HUDActor : public WorldActor
{
public:

    explicit HUDActor(World& world);
    void Draw(Renderer& renderer) const override;
};
