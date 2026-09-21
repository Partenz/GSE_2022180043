#pragma once
#include "Dependencies/glew.h"
#include <map>
#include <string>
#include <utility>

// Loads external .vs/.fs files and owns cached shaders/programs for one GL context.
class ShaderLibrary
{
public:

    ShaderLibrary() = default;
    ~ShaderLibrary();
    ShaderLibrary(const ShaderLibrary&) = delete;
    ShaderLibrary& operator=(const ShaderLibrary&) = delete;

    // Returned programs are borrowed. Callers must not delete them.
    GLuint GetProgram(const std::string& vertexFile, const std::string& fragmentFile);

private:

    static std::string LoadSource(const std::string& filename);
    GLuint Compile(const std::string& filename, GLenum type);

    std::map<std::pair<GLenum, std::string>, GLuint> m_Shaders;
    std::map<std::pair<std::string, std::string>, GLuint> m_Programs;
};
