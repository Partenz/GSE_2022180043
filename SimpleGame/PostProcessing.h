#pragma once
#include "Dependencies/glew.h"

// World-only HDR pipeline. The caller draws HUD/text after Composite().
class PostProcessing
{
public:
    struct Settings
    {
        bool enabled = true;
        bool toneMapping = true;
        bool bloom = true;
        bool vignette = true;
        bool edgeBlur = true;
        float exposure = 0.95f;
        float bloomThreshold = 1.0f;
        float bloomStrength = 0.50f;
        float vignetteStrength = 0.32f;
        float edgeBlurStrength = 0.80f;
    };
    PostProcessing() = default;
    ~PostProcessing();
    PostProcessing(const PostProcessing&) = delete;
    PostProcessing& operator=(const PostProcessing&) = delete;
    // Takes ownership of both linked programs, including on initialization failure.
    void Initialize(GLuint filterProgram, GLuint compositeProgram);
    void Resize(int width, int height);
    bool BeginScene();
    void Composite();
    bool Available() const { return m_Ready; }
    bool Capturing() const { return m_Capturing; }
    Settings& Options() { return m_Settings; }
    const Settings& Options() const { return m_Settings; }
    void Reset() { m_Settings = Settings{}; }

private:
    struct Target { GLuint framebuffer = 0, texture = 0; int width = 0, height = 0; };
    static bool CreateTarget(Target& target, int width, int height);
    static void DestroyTarget(Target& target);
    void DestroyTargets();
    void Filter(const Target& target, GLuint source, int mode, float dx = 0, float dy = 0);
    void Blur(Target (&targets)[2], int pairs, float radius);
    Settings m_Settings;
    Target m_Scene, m_Bloom[2], m_BloomWide[2], m_Blur[2];
    GLuint m_FilterProgram = 0, m_CompositeProgram = 0, m_VAO = 0;
    GLint m_FilterSource = -1, m_FilterMode = -1, m_FilterDirection = -1, m_FilterThreshold = -1;
    GLint m_SceneSampler = -1, m_BloomSampler = -1, m_WideBloomSampler = -1, m_BlurSampler = -1;
    GLint m_Exposure = -1, m_ToneMapping = -1, m_BloomStrength = -1;
    GLint m_VignetteStrength = -1, m_EdgeBlurStrength = -1;
    int m_Width = 1, m_Height = 1;
    bool m_Ready = false, m_Capturing = false;
};
