#include "stdafx.h"
#include "MeshCache.h"
#include "RuntimePaths.h"
#include "RenderProfiler.h"
#include <cmath>
#include <fstream>
#include <cstdint>
#include <iostream>

MeshCache::~MeshCache()
{
    if (m_VertexTexture)
    {
        glDeleteTextures(1, &m_VertexTexture);
    }
    if (m_VertexBuffer)
    {
        glDeleteBuffers(1, &m_VertexBuffer);
    }
}

void MeshCache::Generate()
{
    m_Meshes[static_cast<size_t>(Kind::Triangle)].vertices = {{0, 0}, {1, 0}, {1, 1}};
    m_Meshes[static_cast<size_t>(Kind::Quad)].vertices = {
        {0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};

    Mesh& ellipse = m_Meshes[static_cast<size_t>(Kind::Ellipse)];
    constexpr int segments = 20;
    ellipse.vertices.clear();
    ellipse.vertices.reserve(segments * 3);

    for (int i = 0; i < segments; ++i)
    {
        const float a = i * 6.2831853f / segments;
        const float b = (i + 1) * 6.2831853f / segments;
        ellipse.vertices.push_back({0.5f, 0.5f});
        ellipse.vertices.push_back({0.5f + std::cos(a) * 0.5f, 0.5f + std::sin(a) * 0.5f});
        ellipse.vertices.push_back({0.5f + std::cos(b) * 0.5f, 0.5f + std::sin(b) * 0.5f});
    }
    RenderProfiler::Event("mesh_cache generated=3 reason=missing_or_invalid_file");
}

bool MeshCache::Initialize()
{
    if (IsInitialized())
    {
        return true;
    }
    if (!LoadFile())
    {
        Generate();
        SaveFile();
    }

    std::vector<MeshCache::Vertex> vertices;

    for (Mesh& mesh : m_Meshes)
    {
        mesh.first = static_cast<GLint>(vertices.size());
        mesh.count = static_cast<GLsizei>(mesh.vertices.size());
        vertices.insert(vertices.end(), mesh.vertices.begin(), mesh.vertices.end());
        vertices.resize(static_cast<size_t>(mesh.first) + SlotVertices, mesh.vertices.front());
    }

    glGenBuffers(1, &m_VertexBuffer);

    if (!m_VertexBuffer)
    {
        std::cerr << "Cannot create cached mesh buffer.\n";
        return false;
    }

    const GLsizeiptr bytes = static_cast<GLsizeiptr>(vertices.size() * sizeof(MeshCache::Vertex));
    glBindBuffer(GL_ARRAY_BUFFER, m_VertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, bytes, vertices.data(), GL_STATIC_DRAW);

    GLint allocatedBytes = 0;
    glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &allocatedBytes);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    if (allocatedBytes != bytes)
    {
        std::cerr << "Cannot allocate cached mesh vertices.\n";
        glDeleteBuffers(1, &m_VertexBuffer);
        m_VertexBuffer = 0;
        return false;
    }

    glGenTextures(1, &m_VertexTexture);
    if (!m_VertexTexture)
    {
        return false;
    }
    glBindTexture(GL_TEXTURE_BUFFER, m_VertexTexture);
    glTexBuffer(GL_TEXTURE_BUFFER, GL_RG32F, m_VertexBuffer);
    glBindTexture(GL_TEXTURE_BUFFER, 0);
    RenderProfiler::Event("mesh_cache gpu_uploads=1 bytes=" + std::to_string(bytes) +
                          " slots=3 vertices_per_slot=60");

    return true;
}

namespace
{
    constexpr std::uint32_t CacheMagic = 0x4753454D;
    constexpr std::uint32_t CacheVersion = 1;
    constexpr size_t VertexCount = 3 + 6 + 60;

    std::uint32_t Checksum(const std::array<MeshCache::Vertex, VertexCount>& points)
    {
        std::uint32_t hash = 2166136261U;
        const auto* bytes = reinterpret_cast<const unsigned char*>(points.data());
        for (size_t i = 0; i < sizeof(points); ++i)
        {
            hash = (hash ^ bytes[i]) * 16777619U;
        }
        return hash;
    }
} // namespace

bool MeshCache::LoadFile()
{
    // Fixed-size, versioned records: never allocate from untrusted counts in the file.
    static_assert(sizeof(MeshCache::Vertex) == 8, "Mesh cache requires two packed float32 values");
    std::ifstream file(RuntimeDirectory() / L"Cache" / L"primitives_v1.bin", std::ios::binary);
    if (!file)
    {
        RenderProfiler::Event("mesh_cache file_miss=3 reason=missing_or_unreadable");
        return false;
    }
    std::array<std::uint32_t, 4> header = {};
    std::array<MeshCache::Vertex, VertexCount> points = {};
    if (!file.read(reinterpret_cast<char*>(header.data()), sizeof(header)) ||
        !file.read(reinterpret_cast<char*>(points.data()), sizeof(points)) ||
        file.peek() != std::char_traits<char>::eof() || header[0] != CacheMagic ||
        header[1] != CacheVersion || header[2] != VertexCount || header[3] != Checksum(points))
    {
        RenderProfiler::Event("mesh_cache invalid=1 reason=size_header_version_or_checksum");
        return false;
    }
    for (const MeshCache::Vertex& point : points)
    {
        if (!std::isfinite(point.x) || !std::isfinite(point.y) || point.x < 0 || point.x > 1 ||
            point.y < 0 || point.y > 1)
        {
            RenderProfiler::Event("mesh_cache invalid=1 reason=vertex_range");
            return false;
        }
    }
    size_t offset = 0;
    const size_t counts[] = {3, 6, 60};
    for (size_t i = 0; i < m_Meshes.size(); ++i)
    {
        m_Meshes[i].vertices.assign(points.begin() + offset, points.begin() + offset + counts[i]);
        offset += counts[i];
    }
    RenderProfiler::Event("mesh_cache file_hit=3 generated=0 format=v1");
    return true;
}

void MeshCache::SaveFile() const
{
    const auto directory = RuntimeDirectory() / L"Cache";
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error)
    {
        RenderProfiler::Event("mesh_cache save_failed=create_directory memory_fallback=1");
        return;
    }
    std::array<MeshCache::Vertex, VertexCount> points = {};
    size_t offset = 0;
    for (const Mesh& mesh : m_Meshes)
    {
        for (MeshCache::Vertex point : mesh.vertices)
        {
            points[offset++] = point;
        }
    }
    const std::array<std::uint32_t, 4> header = {
        CacheMagic, CacheVersion, VertexCount, Checksum(points)};
    const auto target = directory / L"primitives_v1.bin";
    const auto temporary =
        directory / (L"primitives_v1." + std::to_wstring(GetCurrentProcessId()) + L".tmp");
    std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(header.data()), sizeof(header));
    file.write(reinterpret_cast<const char*>(points.data()), sizeof(points));
    file.flush();
    const bool written = file.good();
    file.close();
    const bool saved = written && MoveFileExW(temporary.c_str(),
                                              target.c_str(),
                                              MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!saved)
    {
        std::filesystem::remove(temporary, error);
    }
    RenderProfiler::Event(saved ? "mesh_cache file_saved=1 format=v1"
                                : "mesh_cache save_failed=write_or_replace memory_fallback=1");
}
