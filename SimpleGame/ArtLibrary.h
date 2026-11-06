#pragma once
#include "ArtAsset.h"
#include "RenderTypes.h"
#include <memory>

class ShaderLibrary;

struct ArtDrawRequest
{
    std::string asset;
    Point origin{};
    float zoom = 1;
    float yaw = 0;
    float scale = 1;
    float opacity = 1;
    float heightOffset = 0;
    float fitWidth = 0;
    float fitDepth = 0;
    float fitHeight = 0;
    // Environment modules fit their existing footprint; characters keep uniform scale/origin.
    bool stretchToFit = false;
    bool groundCentered = false;
    bool fadeOccluder = false;
    Point fadeTopLeft{};
    Point fadeBottomRight{};
    std::uint64_t instance = 0;
    Art::AnimationPlayer animation;
};

// One GPU mesh/clip resource per canonical GLB path. No per-frame mesh generation.
class ArtLibrary
{
public:

    explicit ArtLibrary(ShaderLibrary& shaders);
    ~ArtLibrary();
    void BeginFrame();
    void Reload();
    bool Draw(const ArtDrawRequest& request, int width, int height, bool topDown, bool linear);

private:

    struct State;
    std::unique_ptr<State> m_State;
};
