#pragma once
#include "WorldActor.h"
#include "RenderTypes.h"
#include "TerrainTypes.h"
#include <array>
#include <string>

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
        return true;
    }

    void Interact() override;

    virtual std::wstring Dialogue() const
    {
        return line;
    }

    Color coat;
    std::wstring name;
    std::wstring line;

private:

    Position2D m_Home;
    int m_Patrol;
};

class HouseActor : public WorldActor
{
public:

    HouseActor(World& world, double x, double y, Color roof);
    void Draw(Renderer& renderer) const override;
    Color roof;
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
    std::array<Color, (TerrainChunkSize + 1) * (TerrainChunkSize + 1)> groundCorners = {};
    bool colorsReady = false;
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
