#include "stdafx.h"
#include "PostProcessing.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <iostream>

PostProcessing::~PostProcessing()
{
    DestroyTargets();
    if (m_VAO)
    {
        glDeleteVertexArrays(1, &m_VAO);
    }
}

void PostProcessing::Initialize(GLuint filterProgram, GLuint compositeProgram)
{
    m_FilterProgram = filterProgram;
    m_CompositeProgram = compositeProgram;
    if (!filterProgram || !compositeProgram)
    {
        std::cerr << "Post-processing shaders unavailable; using direct rendering.\n";
        return;
    }
    glGenVertexArrays(1, &m_VAO);
    m_FilterSource = glGetUniformLocation(filterProgram, "u_Source");
    m_FilterMode = glGetUniformLocation(filterProgram, "u_Mode");
    m_FilterDirection = glGetUniformLocation(filterProgram, "u_Direction");
    m_FilterThreshold = glGetUniformLocation(filterProgram, "u_Threshold");
    m_SceneSampler = glGetUniformLocation(compositeProgram, "u_Scene");
    m_BloomSampler = glGetUniformLocation(compositeProgram, "u_Bloom");
    m_WideBloomSampler = glGetUniformLocation(compositeProgram, "u_WideBloom");
    m_BlurSampler = glGetUniformLocation(compositeProgram, "u_BlurredScene");
    m_Exposure = glGetUniformLocation(compositeProgram, "u_Exposure");
    m_ToneMapping = glGetUniformLocation(compositeProgram, "u_ToneMapping");
    m_BloomStrength = glGetUniformLocation(compositeProgram, "u_BloomStrength");
    m_VignetteStrength = glGetUniformLocation(compositeProgram, "u_VignetteStrength");
    m_EdgeBlurStrength = glGetUniformLocation(compositeProgram, "u_EdgeBlurStrength");
}

bool PostProcessing::CreateTarget(Target& target, int width, int height)
{
    target.width = width;
    target.height = height;
    glGenTextures(1, &target.texture);
    glGenFramebuffers(1, &target.framebuffer);
    if (!target.texture || !target.framebuffer)
    {
        return false;
    }
    glBindTexture(GL_TEXTURE_2D, target.texture);
    // Values above 1 survive rendering and alpha blending until tone mapping.
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, target.framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target.texture, 0);
    glDrawBuffer(GL_COLOR_ATTACHMENT0);
    return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

void PostProcessing::DestroyTarget(Target& target)
{
    if (target.framebuffer)
    {
        glDeleteFramebuffers(1, &target.framebuffer);
    }
    if (target.texture)
    {
        glDeleteTextures(1, &target.texture);
    }
    target = Target{};
}

void PostProcessing::DestroyTargets()
{
    DestroyTarget(m_Scene);
    for (auto& target : m_Bloom)
    {
        DestroyTarget(target);
    }
    for (auto& target : m_BloomWide)
    {
        DestroyTarget(target);
    }
    for (auto& target : m_Blur)
    {
        DestroyTarget(target);
    }
    m_Ready = false;
    m_Capturing = false;
}

void PostProcessing::Resize(int width, int height)
{
    width = (std::max)(1, width);
    height = (std::max)(1, height);
    if (m_Ready && m_Width == width && m_Height == height)
    {
        return;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    DestroyTargets();
    m_Width = width;
    m_Height = height;
    if (!m_FilterProgram || !m_CompositeProgram || !m_VAO)
    {
        return;
    }
    GLint maxTexture = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTexture);
    if (width > maxTexture || height > maxTexture)
    {
        std::cerr
            << "Post-processing resolution exceeds GPU texture limit; using direct rendering.\n";
        return;
    }
    glActiveTexture(GL_TEXTURE0);
    const int halfWidth = (std::max)(1, (width + 1) / 2);
    const int halfHeight = (std::max)(1, (height + 1) / 2);
    bool success = CreateTarget(m_Scene, width, height);
    for (auto& target : m_Bloom)
    {
        if (success)
        {
            success = CreateTarget(target, halfWidth, halfHeight);
        }
    }
    for (auto& target : m_BloomWide)
    {
        if (success)
        {
            success = CreateTarget(
                target, (std::max)(1, (halfWidth + 1) / 2), (std::max)(1, (halfHeight + 1) / 2));
        }
    }
    for (auto& target : m_Blur)
    {
        if (success)
        {
            success = CreateTarget(target, halfWidth, halfHeight);
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (!success)
    {
        DestroyTargets();
        std::cerr << "HDR framebuffer allocation failed; using direct rendering.\n";
        return;
    }
    m_Ready = true;
}

bool PostProcessing::BeginScene()
{
    m_Capturing = m_Ready && m_Settings.enabled;
    glBindFramebuffer(GL_FRAMEBUFFER, m_Capturing ? m_Scene.framebuffer : 0);
    glViewport(0, 0, m_Width, m_Height);
    // Composite encodes sRGB explicitly; HUD keeps its original display colors.
    glDisable(GL_FRAMEBUFFER_SRGB);
    return m_Capturing;
}

void PostProcessing::Filter(const Target& target, GLuint source, int mode, float dx, float dy)
{
    // Source and destination always differ: no texture feedback in a blur pass.
    glBindFramebuffer(GL_FRAMEBUFFER, target.framebuffer);
    glViewport(0, 0, target.width, target.height);
    glUseProgram(m_FilterProgram);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, source);
    glUniform1i(m_FilterSource, 0);
    glUniform1i(m_FilterMode, mode);
    glUniform2f(m_FilterDirection, dx, dy);
    glUniform1f(m_FilterThreshold, (std::max)(0.0f, m_Settings.bloomThreshold));
    RenderProfiler::DrawArrays(GL_TRIANGLES, 0, 3);
}

void PostProcessing::Blur(Target (&targets)[2], int pairs, float radius)
{
    for (int i = 0; i < pairs; ++i)
    {
        Filter(targets[1], targets[0].texture, 1, radius / targets[0].width, 0);
        Filter(targets[0], targets[1].texture, 1, 0, radius / targets[0].height);
    }
}

void PostProcessing::Composite()
{
    if (!m_Capturing)
    {
        return;
    }
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FRAMEBUFFER_SRGB);
    glBindVertexArray(m_VAO);
    if (m_Settings.bloom)
    {
        Filter(m_Bloom[0], m_Scene.texture, 0);
        // Keep a tight glow around the source and a softer, broader falloff.
        Blur(m_Bloom, 1, 1.0f);
        Filter(m_BloomWide[0], m_Bloom[0].texture, 2);
        Blur(m_BloomWide, 4, 1.5f);
    }
    if (m_Settings.edgeBlur)
    {
        Filter(m_Blur[0], m_Scene.texture, 2);
        Blur(m_Blur, 2, 1.5f);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, m_Width, m_Height);
    glUseProgram(m_CompositeProgram);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_Scene.texture);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, m_Settings.bloom ? m_Bloom[0].texture : m_Scene.texture);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, m_Settings.edgeBlur ? m_Blur[0].texture : m_Scene.texture);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, m_Settings.bloom ? m_BloomWide[0].texture : m_Scene.texture);
    glUniform1i(m_SceneSampler, 0);
    glUniform1i(m_BloomSampler, 1);
    glUniform1i(m_WideBloomSampler, 3);
    glUniform1i(m_BlurSampler, 2);
    glUniform1f(m_Exposure, std::clamp(m_Settings.exposure, 0.1f, 4.0f));
    glUniform1i(m_ToneMapping, m_Settings.toneMapping ? 1 : 0);
    glUniform1f(m_BloomStrength,
                m_Settings.bloom ? std::clamp(m_Settings.bloomStrength, 0.0f, 2.0f) : 0);
    glUniform1f(m_VignetteStrength,
                m_Settings.vignette ? std::clamp(m_Settings.vignetteStrength, 0.0f, 1.0f) : 0);
    glUniform1f(m_EdgeBlurStrength,
                m_Settings.edgeBlur ? std::clamp(m_Settings.edgeBlurStrength, 0.0f, 1.0f) : 0);
    RenderProfiler::DrawArrays(GL_TRIANGLES, 0, 3);
    // Restore the state expected by the existing geometry and bitmap-text HUD.
    for (int unit = 3; unit >= 0; --unit)
    {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glBindVertexArray(0);
    glUseProgram(0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    m_Capturing = false;
}
