#pragma once
#include "Dependencies/glew.h"
#include "RenderTypes.h"
#include <filesystem>
#include <array>

class ObjModel
{
public:

    ObjModel() = default;
    ~ObjModel();
    ObjModel(const ObjModel&) = delete;
    ObjModel& operator=(const ObjModel&) = delete;
    bool Load(const std::filesystem::path& path);
    void Draw(GLuint program,
              Point origin,
              float zoom,
              float time,
              int quest,
              bool weakSpot,
              int width,
              int height,
              bool linearOutput,
              Point playerFeet,
              bool fadePlayer,
              bool topDown);

private:

    std::array<GLint, 14> m_Uniforms{};
    GLuint m_UniformProgram = 0;
    GLuint m_VAO = 0;
    GLuint m_VBO = 0;
    GLsizei m_VertexCount = 0;
    float m_Scale = 1;
    float m_DepthScale = 0.01f;
};
