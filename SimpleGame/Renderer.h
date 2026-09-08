#pragma once
#include <cstddef>
#include <initializer_list>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Dependencies/glew.h"
#include "PostProcessing.h"

struct Point { float x, y; };
// RGB is authored in sRGB. Emission multiplies linear radiance in the HDR world pass.
struct Color { float r, g, b, a = 1.0f, emission = 1.0f; };

// Top-left screen origin, pixel coordinates, painter's order.
class Renderer
{
public:
    Renderer(int width, int height);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;
    bool IsInitialized() const { return m_Program && m_VBO && m_VAO; }
    void Resize(int width, int height);
    int Width() const { return m_Width; }
    int Height() const { return m_Height; }
    void Begin(Color background);
    void FinishWorld();
    PostProcessing& Post() { return m_Post; }
    const PostProcessing& Post() const { return m_Post; }
    void Flush();
    void Polygon(std::initializer_list<Point> points, Color color);
    void Rect(float x, float y, float width, float height, Color color);
    void Ellipse(Point center, float rx, float ry, Color color);
    void Line(Point a, Point b, float width, Color color);
    void Text(float x, float y, const std::string& text, Color color, bool large = false);
    void Text(float x, float y, const std::wstring& text, Color color, bool large = false, float maxWidth = 0);
    int TextLines(const std::wstring& text, float maxWidth, bool large = false);
    // Mark a group of submitted shapes; do not Flush before fading that group.
    size_t GeometryMark() const { return m_Vertices.size(); }
    void FadeOccluder(size_t firstVertex, Point topLeft, Point bottomRight, float opacity);
private:
    struct Vertex { float x, y, r, g, b, a, emission; };
    struct Glyph { GLuint list = 0; float advance = 0; };
    const Glyph& GetGlyph(wchar_t character, bool large);
    std::vector<std::wstring> WrapText(const std::wstring& text, float maxWidth, bool large);
    void Triangle(Point a, Point b, Point c, Color color);
    GLuint CompileShader(const char* filename, GLenum type);
    GLuint CreateProgram(const char* vertexFile, const char* fragmentFile);
    int m_Width, m_Height;
    GLuint m_Program = 0, m_VBO = 0, m_VAO = 0;
    GLint m_LinearOutput = -1;
    PostProcessing m_Post;
    std::vector<Vertex> m_Vertices;
    std::map<std::pair<wchar_t, bool>, Glyph> m_Glyphs;
};
