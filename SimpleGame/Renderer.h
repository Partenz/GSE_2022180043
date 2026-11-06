#pragma once
#include <array>
#include <cstddef>
#include <initializer_list>
#include <map>
#include <memory>
#include "ObjModel.h"
#include "ArtLibrary.h"
#include <string>
#include <utility>
#include <tuple>
#include <vector>
#include "Dependencies/glew.h"
#include "RenderTypes.h"
#include "MeshCache.h"
#include "ShaderLibrary.h"
#include "PostProcessing.h"

// Top-left screen origin, pixel coordinates, painter's order.
class Renderer
{
public:

    Renderer(int width, int height);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool IsInitialized() const
    {
        return m_Program && m_MeshCache.IsInitialized() && m_InstanceVBO && m_VAO;
    }

    void Resize(int width, int height);

    int Width() const
    {
        return m_Width;
    }

    int Height() const
    {
        return m_Height;
    }

    void Begin(Color background);
    void FinishWorld();

    PostProcessing& Post()
    {
        return m_Post;
    }

    const PostProcessing& Post() const
    {
        return m_Post;
    }

    void Flush();
    void SetTopDownView(bool enabled);

    bool TopDownView() const
    {
        return m_TopDownView;
    }

    void SetPrimitiveHeight(float height)
    {
        m_PrimitiveHeight = height;
    }

    void ToggleBatching();
    bool DrawArtAsset(const ArtDrawRequest& request);

    void SetArtOcclusion(bool enabled, Point topLeft = {}, Point bottomRight = {})
    {
        m_ArtOcclusion = enabled;
        m_ArtFadeTopLeft = topLeft;
        m_ArtFadeBottomRight = bottomRight;
    }

    void ReloadArtAssets();
    bool DrawObjModel(Point origin,
                      float zoom,
                      float time,
                      int quest,
                      bool weakSpot,
                      Point playerFeet,
                      bool fadePlayer);
    void Polygon(std::initializer_list<Point> points, Color color);
    // Corner RGBA is interpolated; the whole quad shares colors[0].emission.
    void GradientQuad(const std::array<Point, 4>& corners, const std::array<Color, 4>& colors);
    void Rect(float x, float y, float width, float height, Color color);
    void Ellipse(Point center, float rx, float ry, Color color);
    void Line(Point a, Point b, float width, Color color);
    void Text(float x, float y, const std::string& text, Color color, bool large = false);
    void Text(float x,
              float y,
              const std::wstring& text,
              Color color,
              bool large = false,
              float maxWidth = 0);
    int TextLines(const std::wstring& text, float maxWidth, bool large = false);

    // Monotonic marker: GLB draws may flush earlier primitives in the same actor.
    // Already submitted primitives cannot be faded; GLB occlusion is handled before drawing.
    size_t GeometryMark() const
    {
        return m_InstanceBase + m_Instances.size();
    }

    void FadeOccluder(size_t firstInstance, Point topLeft, Point bottomRight, float opacity);

private:

    using MeshKind = MeshCache::Kind;
    bool EnsureModelDepth();

    struct Instance
    {
        // Unit-square corners in screen pixels: top-left, top-right, bottom-right, bottom-left.
        // Arbitrary quads retain their original shape; triangles use the first three corners.
        std::array<Point, 4> corners;
        std::array<Color, 4> colors;
        MeshKind mesh;
    };

    struct Glyph
    {
        GLuint list = 0;
        float advance = 0;
    };

    const Glyph& GetGlyph(wchar_t character, bool large, bool ascii = false);
    std::vector<std::wstring> WrapText(const std::wstring& text, float maxWidth, bool large);
    void BindInstances(size_t firstInstance);
    static Point TransformPoint(const Instance& instance, Point local);
    void Triangle(Point a, Point b, Point c, Color color);
    void QueueInstance(Instance instance);
    int m_Width;
    int m_Height;
    GLuint m_Program = 0;
    GLuint m_InstanceVBO = 0;
    GLuint m_VAO = 0;
    GLint m_LinearOutput = -1;
    GLint m_ViewportSize = -1;
    GLint m_MeshVertices = -1;
    GLint m_TopDownUniform = -1;
    bool m_TopDownView = false;
    bool m_ArtOcclusion = false;
    Point m_ArtFadeTopLeft{};
    Point m_ArtFadeBottomRight{};
    float m_PrimitiveHeight = 0;
    bool m_Batching = true;
    // Owners precede their borrowers so cached GL resources outlive post-processing.
    ShaderLibrary m_Shaders;
    MeshCache m_MeshCache;
    std::unique_ptr<ObjModel> m_ArcadionModel;
    std::unique_ptr<ArtLibrary> m_ArtLibrary;
    bool m_ObjAttempted = false;
    GLuint m_ObjProgram = 0;
    GLuint m_ModelDepth = 0;
    int m_ModelDepthWidth = 0;
    int m_ModelDepthHeight = 0;
    PostProcessing m_Post;
    std::vector<Instance> m_Instances;
    size_t m_InstanceBase = 0;
    size_t m_InstanceCapacity = 0;
    std::map<std::tuple<wchar_t, bool, bool>, Glyph> m_Glyphs;
};
