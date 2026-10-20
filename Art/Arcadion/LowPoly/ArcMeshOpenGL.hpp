#pragma once
// Include your OpenGL loader (e.g. glew.h) before this header.
#include "ArcMeshLoader.hpp"

namespace arcadion {
// Upload once on a thread with a current OpenGL 3.3+ context; retain until shutdown.
// This helper binds its own VAO and buffers. Restore your renderer's bindings afterward.
struct GpuMesh { GLuint vao = 0, vbo = 0, ebo = 0; GLsizei indexCount = 0; };
inline GpuMesh Upload(const Mesh& mesh) {
    GpuMesh gpu;
    glGenVertexArrays(1, &gpu.vao);
    glGenBuffers(1, &gpu.vbo);
    glGenBuffers(1, &gpu.ebo);
    glBindVertexArray(gpu.vao);
    glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
    glBufferData(GL_ARRAY_BUFFER, mesh.vertices.size() * sizeof(Vertex), mesh.vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, mesh.indices.size() * sizeof(std::uint32_t), mesh.indices.data(), GL_STATIC_DRAW);
    const GLint sizes[] = {3, 3, 2, 4, 1};
    const std::size_t offsets[] = {0, 12, 24, 32, 48};
    for (GLuint i = 0; i < 5; ++i) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, sizes[i], GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsets[i]));
    }
    glBindVertexArray(0);
    gpu.indexCount = static_cast<GLsizei>(mesh.indices.size());
    return gpu;
}
inline void Draw(const GpuMesh& gpu) {
    glBindVertexArray(gpu.vao);
    glDrawElements(GL_TRIANGLES, gpu.indexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}
// Call before destroying the OpenGL context. GpuMesh copies do not own separate GL handles.
inline void Destroy(GpuMesh& gpu) {
    glDeleteBuffers(1, &gpu.ebo); glDeleteBuffers(1, &gpu.vbo); glDeleteVertexArrays(1, &gpu.vao);
    gpu = {};
}
} // namespace arcadion
