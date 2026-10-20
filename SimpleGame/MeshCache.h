#pragma once
#include "Dependencies/glew.h"
#include "RenderTypes.h"
#include <array>
#include <cstddef>
#include <vector>

// Immutable primitive meshes shared by every draw in one OpenGL context.
class MeshCache
{
public:

    enum class Kind : GLint
    {
        Triangle,
        Quad,
        Ellipse,
        Count
    };

    struct Vertex
    {
        float x;
        float y;

        operator Point() const
        {
            return {x, y};
        }
    };

    struct Mesh
    {
        // CPU vertices are retained for occlusion queries; GPU vertices never change.
        std::vector<Vertex> vertices;
        GLint first = 0;
        GLsizei count = 0;
    };

    // Every kind occupies one fixed slot in the texture buffer; unused triangles are degenerate.
    static constexpr GLsizei SlotVertices = 60;

    MeshCache() = default;
    ~MeshCache();
    MeshCache(const MeshCache&) = delete;
    MeshCache& operator=(const MeshCache&) = delete;

    bool Initialize();

    bool IsInitialized() const
    {
        return m_VertexBuffer != 0 && m_VertexTexture != 0;
    }

    GLuint VertexBuffer() const
    {
        return m_VertexBuffer;
    }

    GLuint VertexTexture() const
    {
        return m_VertexTexture;
    }

    const Mesh& Get(Kind kind) const
    {
        return m_Meshes[static_cast<size_t>(kind)];
    }

private:

    bool LoadFile();
    void SaveFile() const;
    void Generate();

    std::array<Mesh, static_cast<size_t>(Kind::Count)> m_Meshes;
    GLuint m_VertexBuffer = 0;
    GLuint m_VertexTexture = 0;
};
