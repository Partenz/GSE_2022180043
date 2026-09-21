#pragma once

enum class Ground
{
    Grass,
    Path,
    Water,
    Flowers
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
    Shrine
};

struct Tile
{
    Ground ground = Ground::Grass;
    Prop prop = Prop::None;
    float tint = 1.0f;
};

constexpr int TerrainChunkSize = 16;
