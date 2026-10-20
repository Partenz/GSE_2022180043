#pragma once
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace arcadion {
struct Vertex {
    float position[3];
    float normal[3];
    float uv[2];
    float color[4];
    float emission;
};
static_assert(sizeof(Vertex) == 52, "Unexpected GPU vertex layout");
static_assert(offsetof(Vertex, normal) == 12 && offsetof(Vertex, uv) == 24 &&
              offsetof(Vertex, color) == 32 && offsetof(Vertex, emission) == 48);
struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
};
inline std::uint32_t ReadU32(std::istream& in) {
    unsigned char b[4]{};
    if (!in.read(reinterpret_cast<char*>(b), 4)) throw std::runtime_error("Truncated arcmesh");
    return std::uint32_t(b[0]) | (std::uint32_t(b[1]) << 8) |
           (std::uint32_t(b[2]) << 16) | (std::uint32_t(b[3]) << 24);
}
inline float ReadFloat(std::istream& in) {
    static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559);
    const auto bits = ReadU32(in);
    float value;
    std::memcpy(&value, &bits, 4);
    if (!std::isfinite(value)) throw std::runtime_error("Non-finite arcmesh vertex");
    return value;
}
inline Mesh Load(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open arcmesh");
    std::array<char, 8> magic{};
    in.read(magic.data(), 8);
    if (std::memcmp(magic.data(), "ARCADM01", 8) != 0) throw std::runtime_error("Bad arcmesh magic");
    const auto version = ReadU32(in);
    const auto vertexCount = ReadU32(in);
    const auto indexCount = ReadU32(in);
    const auto stride = ReadU32(in);
    if (version != 1 || stride != sizeof(Vertex) || vertexCount == 0 || vertexCount > 2000000 ||
        indexCount == 0 || indexCount > 6000000 || indexCount % 3 != 0)
        throw std::runtime_error("Unsupported or invalid arcmesh header");
    const auto expectedBytes = std::uintmax_t(24) + std::uintmax_t(vertexCount) * stride +
                               std::uintmax_t(indexCount) * 4;
    in.seekg(0, std::ios::end);
    if (in.tellg() < 0 || static_cast<std::uintmax_t>(in.tellg()) != expectedBytes)
        throw std::runtime_error("Invalid arcmesh file size");
    in.seekg(24, std::ios::beg);
    Mesh result;
    result.vertices.resize(vertexCount);
    result.indices.resize(indexCount);
    for (auto& v : result.vertices) {
        for (auto& x : v.position) x = ReadFloat(in);
        for (auto& x : v.normal) x = ReadFloat(in);
        for (auto& x : v.uv) x = ReadFloat(in);
        for (auto& x : v.color) x = ReadFloat(in);
        v.emission = ReadFloat(in);
        const float normalLength = v.normal[0] * v.normal[0] + v.normal[1] * v.normal[1] +
                                   v.normal[2] * v.normal[2];
        if (normalLength < 0.8f || normalLength > 1.2f || v.emission < 0)
            throw std::runtime_error("Invalid arcmesh normal or emission");
    }
    for (auto& i : result.indices) {
        i = ReadU32(in);
        if (i >= vertexCount) throw std::runtime_error("Arcmesh index out of bounds");
    }
    return result;
}
} // namespace arcadion
