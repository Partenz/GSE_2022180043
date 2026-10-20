#include "stdafx.h"
#include "ObjModel.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <locale>
#include <map>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace
{
    using Vec = std::array<float, 3>;

    struct Material
    {
        Vec color{0.25f, 0.06f, 0.035f};
        Vec emission{0, 0, 0};
    };

    struct Vertex
    {
        Vec position;
        Vec normal;
        Vec color;
        Vec emission;
    };

    struct Reference
    {
        size_t vertex;
        int normal;
    };

    std::map<std::string, Material> ReadMaterials(const std::filesystem::path& path)
    {
        std::ifstream file(path);
        file.imbue(std::locale::classic());
        std::map<std::string, Material> materials;
        std::string line;
        std::string name;
        while (std::getline(file, line))
        {
            std::istringstream row(line);
            row.imbue(std::locale::classic());
            std::string key;
            row >> key;
            if (key == "newmtl")
            {
                row >> name;
            }
            else if (key == "Kd")
            {
                row >> materials[name].color[0] >> materials[name].color[1] >>
                    materials[name].color[2];
            }
            else if (key == "Ke")
            {
                row >> materials[name].emission[0] >> materials[name].emission[1] >>
                    materials[name].emission[2];
            }
        }
        for (const auto& entry : materials)
        {
            for (float v : entry.second.color)
            {
                if (!std::isfinite(v) || v < 0 || v > 100)
                {
                    throw std::runtime_error("invalid OBJ material");
                }
            }
            for (float v : entry.second.emission)
            {
                if (!std::isfinite(v) || v < 0 || v > 100)
                {
                    throw std::runtime_error("invalid OBJ emission");
                }
            }
        }
        return materials;
    }

    Vec ReadVector(std::istringstream& row)
    {
        Vec result{};
        if (!(row >> result[0] >> result[1] >> result[2]))
        {
            throw std::runtime_error("invalid OBJ vector");
        }
        for (float value : result)
        {
            if (!std::isfinite(value) || std::abs(value) > 10000)
            {
                throw std::runtime_error("OBJ coordinate out of range");
            }
        }
        // OBJ Y-up / front +Z -> game Z-up / front +X.
        return {result[2], result[0], result[1]};
    }

    size_t Index(const std::string& text, size_t count)
    {
        size_t consumed = 0;
        const long long index = std::stoll(text, &consumed);
        const long long resolved = index > 0 ? index - 1 : static_cast<long long>(count) + index;
        if (consumed != text.size() || index == 0 || resolved < 0 ||
            resolved >= static_cast<long long>(count))
        {
            throw std::runtime_error("OBJ index out of range");
        }
        return static_cast<size_t>(resolved);
    }
} // namespace

ObjModel::~ObjModel()
{
    if (m_VBO)
    {
        glDeleteBuffers(1, &m_VBO);
    }
    if (m_VAO)
    {
        glDeleteVertexArrays(1, &m_VAO);
    }
}

bool ObjModel::Load(const std::filesystem::path& path)
try
{
    const auto started = std::chrono::steady_clock::now();
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file || file.tellg() <= 0 || file.tellg() > 64 * 1024 * 1024)
    {
        return false;
    }
    file.seekg(0);
    file.imbue(std::locale::classic());
    auto materials = ReadMaterials(path.parent_path() / L"Arcadion.mtl");
    if (materials.empty())
    {
        throw std::runtime_error("Arcadion.mtl missing or empty");
    }
    std::vector<Vec> positions;
    std::vector<Vec> normals;
    std::vector<Vertex> vertices;
    vertices.reserve(240000);
    Material material;
    std::string line;
    while (std::getline(file, line))
    {
        std::istringstream row(line);
        row.imbue(std::locale::classic());
        std::string key;
        row >> key;
        if (key == "v")
        {
            positions.push_back(ReadVector(row));
        }
        else if (key == "vn")
        {
            normals.push_back(ReadVector(row));
        }
        else if (key == "usemtl")
        {
            std::string name;
            row >> name;
            const auto found = materials.find(name);
            if (found == materials.end())
            {
                throw std::runtime_error("unknown OBJ material");
            }
            material = found->second;
        }
        else if (key == "f")
        {
            std::vector<Reference> face;
            std::string token;
            while (row >> token)
            {
                if (token.front() == '#')
                {
                    break;
                }
                const size_t slash = token.find('/');
                const size_t last = token.rfind('/');
                const size_t vertex = Index(token.substr(0, slash), positions.size());
                const int normal =
                    slash != std::string::npos && last > slash && last + 1 < token.size()
                        ? static_cast<int>(Index(token.substr(last + 1), normals.size()))
                        : -1;
                face.push_back({vertex, normal});
                if (face.size() > 64)
                {
                    throw std::runtime_error("OBJ polygon too large");
                }
            }
            if (face.size() < 3)
            {
                throw std::runtime_error("OBJ face has fewer than 3 vertices");
            }
            for (size_t corner = 1; corner + 1 < face.size(); ++corner)
            {
                const Reference triangle[] = {face[0], face[corner], face[corner + 1]};
                const Vec a = positions[triangle[0].vertex];
                const Vec b = positions[triangle[1].vertex];
                const Vec c = positions[triangle[2].vertex];
                const Vec u{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
                const Vec v{c[0] - a[0], c[1] - a[1], c[2] - a[2]};
                const Vec flat{u[1] * v[2] - u[2] * v[1],
                               u[2] * v[0] - u[0] * v[2],
                               u[0] * v[1] - u[1] * v[0]};
                for (const auto& reference : triangle)
                {
                    vertices.push_back({positions[reference.vertex],
                                        reference.normal >= 0 ? normals[reference.normal] : flat,
                                        material.color,
                                        material.emission});
                }
            }
        }
        if (positions.size() > 1000000 || normals.size() > 1500000 || vertices.size() > 1500000)
        {
            throw std::runtime_error("OBJ exceeds model budget");
        }
    }
    if (vertices.empty())
    {
        return false;
    }
    float minX = 100000;
    float maxX = -100000;
    float minY = 100000;
    float maxY = -100000;
    float maxDepth = 1;
    for (const auto& vertex : vertices)
    {
        const auto& p = vertex.position;
        const float x = (p[0] - p[1]) * 0.82f;
        const float y = (p[0] + p[1]) * 0.35f - p[2];
        minX = (std::min)(minX, x);
        maxX = (std::max)(maxX, x);
        minY = (std::min)(minY, y);
        maxY = (std::max)(maxY, y);
        maxDepth = (std::max)(maxDepth, std::abs(p[0]) + std::abs(p[1]) + std::abs(p[2]));
    }
    const float extent = (std::max)(maxX - minX, maxY - minY);
    if (extent < 0.001f)
    {
        return false;
    }
    m_Scale = 480 / extent;
    m_DepthScale = 0.35f / maxDepth;
    glGenVertexArrays(1, &m_VAO);
    glGenBuffers(1, &m_VBO);
    if (!m_VAO || !m_VBO)
    {
        return false;
    }
    glBindVertexArray(m_VAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(vertices.size() * sizeof(Vertex)),
                 vertices.data(),
                 GL_STATIC_DRAW);
    GLint uploadedBytes = 0;
    glGetBufferParameteriv(GL_ARRAY_BUFFER, GL_BUFFER_SIZE, &uploadedBytes);
    if (uploadedBytes != static_cast<GLint>(vertices.size() * sizeof(Vertex)))
    {
        RenderProfiler::Event("obj upload_failed=1");
        return false;
    }
    for (GLuint attribute = 0; attribute < 4; ++attribute)
    {
        glEnableVertexAttribArray(attribute);
        glVertexAttribPointer(attribute,
                              3,
                              GL_FLOAT,
                              GL_FALSE,
                              sizeof(Vertex),
                              reinterpret_cast<void*>(attribute * sizeof(Vec)));
    }
    glBindVertexArray(0);
    m_VertexCount = static_cast<GLsizei>(vertices.size());
    RenderProfiler::Event(
        "obj model=Arcadion source=blender triangles=" + std::to_string(vertices.size() / 3) +
        " gpu_bytes=" + std::to_string(vertices.size() * sizeof(Vertex)) + " load_upload_cpu_ms=" +
        std::to_string(
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - started)
                .count()) +
        " upload=once");
    return true;
}
catch (const std::exception& error)
{
    RenderProfiler::Event("obj load_failed=" + std::string(error.what()));
    return false;
}

void ObjModel::Draw(GLuint program,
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
                    bool topDown)
{
    glUseProgram(program);
    if (m_UniformProgram != program)
    {
        const char* names[] = {"u_Viewport",
                               "u_Origin",
                               "u_Scale",
                               "u_DepthScale",
                               "u_Time",
                               "u_Flying",
                               "u_Dead",
                               "u_Quest",
                               "u_WeakSpot",
                               "u_LinearOutput",
                               "u_FadePlayer",
                               "u_PlayerRect",
                               "u_Zoom",
                               "u_TopDown"};
        for (size_t index = 0; index < m_Uniforms.size(); ++index)
        {
            m_Uniforms[index] = glGetUniformLocation(program, names[index]);
        }
        m_UniformProgram = program;
    }
    glUniform1f(m_Uniforms[12], zoom);
    glUniform1i(m_Uniforms[13], topDown);
    glUniform2f(m_Uniforms[0], static_cast<float>(width), static_cast<float>(height));
    glUniform2f(m_Uniforms[1], origin.x, origin.y);
    glUniform1f(m_Uniforms[2], m_Scale * zoom);
    glUniform1f(m_Uniforms[3], m_DepthScale);
    glUniform1f(m_Uniforms[4], time);
    glUniform1i(m_Uniforms[5], quest < 4 || quest == 30);
    glUniform1i(m_Uniforms[6], quest >= 33);
    glUniform1i(m_Uniforms[7], quest);
    glUniform1i(m_Uniforms[8], weakSpot && quest >= 30 && quest <= 32);
    glUniform1i(m_Uniforms[9], linearOutput);
    glUniform1i(m_Uniforms[10], fadePlayer);
    glUniform4f(m_Uniforms[11],
                playerFeet.x - 12 * zoom,
                playerFeet.y - 43 * zoom,
                playerFeet.x + 15 * zoom,
                playerFeet.y + 3 * zoom);
    glBindVertexArray(m_VAO);
    RenderProfiler::DrawArrays(GL_TRIANGLES, 0, m_VertexCount);
    glBindVertexArray(0);
}
