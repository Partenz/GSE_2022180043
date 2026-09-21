#include "stdafx.h"
#include "ShaderLibrary.h"
#include <Windows.h>
#include <fstream>
#include <iostream>
#include <iterator>

ShaderLibrary::~ShaderLibrary()
{
    for (const auto& entry : m_Programs)
    {
        glDeleteProgram(entry.second);
    }

    for (const auto& entry : m_Shaders)
    {
        glDeleteShader(entry.second);
    }
}

std::string ShaderLibrary::LoadSource(const std::string& filename)
{
    wchar_t executable[32768] = {};
    const DWORD length = GetModuleFileNameW(nullptr, executable, 32768);
    std::wstring base;

    if (length > 0 && length < 32768)
    {
        base.assign(executable, length);
        base = base.substr(0, base.find_last_of(L"\\/") + 1);
    }

    const std::wstring name(filename.begin(), filename.end());
    const std::wstring paths[] = {
        base + L"Shaders/" + name, L"Shaders/" + name, L"SimpleGame/Shaders/" + name};

    for (const auto& path : paths)
    {
        std::ifstream file(path.c_str(), std::ios::binary);

        if (!file)
        {
            continue;
        }

        std::string source(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>{});

        // GLSL expects #version first; accept UTF-8 both with and without a BOM.
        if (source.size() >= 3 && static_cast<unsigned char>(source[0]) == 0xEF &&
            static_cast<unsigned char>(source[1]) == 0xBB &&
            static_cast<unsigned char>(source[2]) == 0xBF)
        {
            source.erase(0, 3);
        }

        if (source.empty())
        {
            std::cerr << "Shader source is empty: " << filename << '\n';
        }

        return source;
    }

    std::cerr << "Cannot load shader file: " << filename << '\n';
    return {};
}

GLuint ShaderLibrary::Compile(const std::string& filename, GLenum type)
{
    const auto key = std::make_pair(type, filename);
    const auto found = m_Shaders.find(key);

    if (found != m_Shaders.end())
    {
        return found->second;
    }

    const std::string source = LoadSource(filename);

    if (source.empty())
    {
        return 0;
    }

    const GLuint shader = glCreateShader(type);

    if (!shader)
    {
        std::cerr << "Cannot create shader: " << filename << '\n';
        return 0;
    }

    const char* text = source.c_str();
    glShaderSource(shader, 1, &text, nullptr);
    glCompileShader(shader);

    GLint success = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

    if (success != GL_TRUE)
    {
        char log[4096] = {};
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << filename << ": " << log << '\n';
        glDeleteShader(shader);
        return 0;
    }

    m_Shaders.emplace(key, shader);
    return shader;
}

GLuint ShaderLibrary::GetProgram(const std::string& vertexFile, const std::string& fragmentFile)
{
    const auto key = std::make_pair(vertexFile, fragmentFile);
    const auto found = m_Programs.find(key);

    if (found != m_Programs.end())
    {
        return found->second;
    }

    const GLuint vs = Compile(vertexFile, GL_VERTEX_SHADER);
    const GLuint fs = Compile(fragmentFile, GL_FRAGMENT_SHADER);

    if (!vs || !fs)
    {
        return 0;
    }

    const GLuint program = glCreateProgram();

    if (!program)
    {
        std::cerr << "Cannot create shader program: " << vertexFile << " / " << fragmentFile
                  << '\n';
        return 0;
    }

    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    GLint success = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &success);

    if (success != GL_TRUE)
    {
        char log[4096] = {};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        std::cerr << vertexFile << " / " << fragmentFile << " link failed: " << log << '\n';
        glDeleteProgram(program);
        return 0;
    }

    // Linked programs and shared stages (e.g. Fullscreen.vs) stay cached until shutdown.
    glDetachShader(program, vs);
    glDetachShader(program, fs);
    m_Programs.emplace(key, program);
    return program;
}
