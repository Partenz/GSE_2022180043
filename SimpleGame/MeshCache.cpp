#include "stdafx.h"
#include "MeshCache.h"
#include <cmath>
#include <iostream>

MeshCache::~MeshCache()
{
    if (m_VertexBuffer)
    {
        glDeleteBuffers(1, &m_VertexBuffer);
    }
}

bool MeshCache::Initialize()
{
    if (IsInitialized())
    {
        return true;
    }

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

    std::vector<Point> vertices;

    for (Mesh& mesh : m_Meshes)
    {
        mesh.first = static_cast<GLint>(vertices.size());
        mesh.count = static_cast<GLsizei>(mesh.vertices.size());
        vertices.insert(vertices.end(), mesh.vertices.begin(), mesh.vertices.end());
    }

    glGenBuffers(1, &m_VertexBuffer);

    if (!m_VertexBuffer)
    {
        std::cerr << "Cannot create cached mesh buffer.\n";
        return false;
    }

    const GLsizeiptr bytes = static_cast<GLsizeiptr>(vertices.size() * sizeof(Point));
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

    return true;
}
