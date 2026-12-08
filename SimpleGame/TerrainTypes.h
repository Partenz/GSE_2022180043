#pragma once

enum class Ground
{
    Grass,
    Path,
    Water,
    Flowers,
    VolcanicTrail,
    VolcanicAsh,
    VolcanicBasalt,
    VolcanicRim
};
enum class Prop
{
    None,
    Tree,
    Rock,
    Pillar,
    Chest,
    Herb,
    Lore,
    Shrine,
    CharredTree,
    VolcanicRock,
    VolcanicRidge
};

struct Tile
{
    Ground ground = Ground::Grass;
    Prop prop = Prop::None;
    float tint = 1.0f;
};

constexpr int TerrainChunkSize = 16;
