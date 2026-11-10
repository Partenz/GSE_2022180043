/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)
This program is free software: you can redistribute it and/or modify
it under the terms of the What The Hell License. Do it plz.
This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY.
*/
#include "stdafx.h"
#include "Renderer.h"
#include "RenderProfiler.h"
#include "World.h"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <iostream>
#include <memory>

namespace
{
    using Clock = std::chrono::steady_clock;
    constexpr double UpdateStep = 1.0 / 60.0;
    constexpr double MaxElapsed = UpdateStep * 3;
    std::unique_ptr<Renderer> renderer;
    World world;
    std::array<bool, GLFW_KEY_LAST + 1> keys{};
    bool focused = false;
    bool vsync = true;
    double wheelRemainder = 0;
    int framebufferWidth = 0;
    int framebufferHeight = 0;

    void ClearInput()
    {
        keys.fill(false);
        wheelRemainder = 0;
    }

    void Error(int code, const char* description)
    {
        std::cerr << "[GLFW] error=" << code << " " << (description ? description : "unknown")
                  << '\n';
    }

    void Resize(GLFWwindow*, int width, int height)
    {
        framebufferWidth = width;
        framebufferHeight = height;
        // Minimized framebuffers may be 0x0; do not reallocate the HDR targets then.
        if (renderer && width > 0 && height > 0)
        {
            renderer->Resize(width, height);
        }
    }

    void Focus(GLFWwindow*, int value)
    {
        focused = value == GLFW_TRUE;
        ClearInput();
    }

    void Key(GLFWwindow* window, int key, int, int action, int mods)
    {
        if (key < 0 || key > GLFW_KEY_LAST || action == GLFW_REPEAT)
        {
            return;
        }
        if (action == GLFW_RELEASE)
        {
            keys[key] = false;
            return;
        }
        if (!focused || action != GLFW_PRESS || keys[key])
        {
            return;
        }
        keys[key] = true;
        auto& effects = renderer->Post().Options();
        switch (key)
        {
        case GLFW_KEY_ESCAPE:
            glfwSetWindowShouldClose(window, GLFW_TRUE);
            break;
        case GLFW_KEY_E:
            world.Interact();
            break;
        case GLFW_KEY_J:
            world.ToggleStoryJournal();
            break;
        case GLFW_KEY_N:
            world.ToggleVillageLedger();
            break;
        case GLFW_KEY_1:
        case GLFW_KEY_2:
        case GLFW_KEY_3:
            world.VillageCommand(key - GLFW_KEY_0);
            break;
        case GLFW_KEY_4:
        case GLFW_KEY_5:
        case GLFW_KEY_6:
            world.StoryCommand(key - GLFW_KEY_3);
            break;
        case GLFW_KEY_ENTER:
        case GLFW_KEY_KP_ENTER:
            world.StartNextLife();
            ClearInput();
            break;
        case GLFW_KEY_V:
            world.ToggleAttackRange();
            break;
        case GLFW_KEY_C:
            world.ToggleChunks();
            break;
        case GLFW_KEY_P:
            world.TogglePause();
            ClearInput();
            break;
        case GLFW_KEY_R:
            world.ReturnHome();
            ClearInput();
            break;
        case GLFW_KEY_EQUAL:
        case GLFW_KEY_KP_ADD:
            world.Zoom(1);
            break;
        case GLFW_KEY_MINUS:
        case GLFW_KEY_KP_SUBTRACT:
            world.Zoom(-1);
            break;
        case GLFW_KEY_LEFT_BRACKET:
        case GLFW_KEY_RIGHT_BRACKET:
            effects.exposure = std::clamp(
                effects.exposure + (key == GLFW_KEY_RIGHT_BRACKET ? 0.1f : -0.1f), 0.1f, 4.0f);
            break;
        case GLFW_KEY_F1:
            effects.enabled = !effects.enabled;
            break;
        case GLFW_KEY_F2:
            effects.bloom = !effects.bloom;
            break;
        case GLFW_KEY_F3:
            effects.vignette = !effects.vignette;
            break;
        case GLFW_KEY_F4:
            effects.edgeBlur = !effects.edgeBlur;
            break;
        case GLFW_KEY_F5:
            effects.toneMapping = !effects.toneMapping;
            break;
        case GLFW_KEY_F6:
            renderer->Post().Reset();
            break;
        case GLFW_KEY_F7:
            renderer->ToggleBatching();
            break;
        case GLFW_KEY_F8:
            renderer->ReloadArtAssets();
            break;
        case GLFW_KEY_F9:
            world.SaveGame();
            break;
        case GLFW_KEY_F10:
            world.StartNewWorld();
            ClearInput();
            break;
        case GLFW_KEY_F11:
            vsync = !vsync;
            glfwSwapInterval(vsync ? 1 : 0);
            RenderProfiler::Event(std::string("window backend=GLFW swap_interval=") +
                                  (vsync ? "1" : "0") + " update_hz=60 render_cap=none");
            break;
        case GLFW_KEY_F12:
            if ((mods & GLFW_MOD_SHIFT) != 0)
            {
                world.TriggerTestDeath();
            }
            break;
        }
    }

    void Scroll(GLFWwindow*, double, double y)
    {
        if (!focused || !std::isfinite(y))
        {
            return;
        }
        wheelRemainder = std::clamp(wheelRemainder + y, -10.0, 10.0);
        while (wheelRemainder >= 1)
        {
            world.Zoom(1);
            wheelRemainder -= 1;
        }
        while (wheelRemainder <= -1)
        {
            world.Zoom(-1);
            wheelRemainder += 1;
        }
    }

    void Run(GLFWwindow* window)
    {
        auto previous = Clock::now();
        double accumulator = 0;
        while (!glfwWindowShouldClose(window))
        {
            const auto eventStart = Clock::now();
            glfwPollEvents();
            const auto now = Clock::now();
            if (glfwWindowShouldClose(window))
            {
                break;
            }
            const double pollMs =
                std::chrono::duration<double, std::milli>(now - eventStart).count();
            const double elapsed = std::chrono::duration<double>(now - previous).count();
            previous = now;
            accumulator += (std::min)(elapsed, MaxElapsed);
            const auto updateStart = Clock::now();
            const float x = static_cast<float>((keys[GLFW_KEY_D] || keys[GLFW_KEY_RIGHT]) -
                                               (keys[GLFW_KEY_A] || keys[GLFW_KEY_LEFT]));
            const float y = static_cast<float>((keys[GLFW_KEY_S] || keys[GLFW_KEY_DOWN]) -
                                               (keys[GLFW_KEY_W] || keys[GLFW_KEY_UP]));
            const bool running =
                focused && (keys[GLFW_KEY_LEFT_SHIFT] || keys[GLFW_KEY_RIGHT_SHIFT]);
            unsigned updates = 0;
            // Rendering may run faster than the simulation without repeating NPC/pathfinding work.
            while (accumulator >= UpdateStep)
            {
                world.Update(static_cast<float>(UpdateStep), x, y, running);
                accumulator -= UpdateStep;
                ++updates;
            }
            world.UpdateMonitoring();
            const double updateMs =
                std::chrono::duration<double, std::milli>(Clock::now() - updateStart).count();
            world.AutoSave();
            if (framebufferWidth <= 0 || framebufferHeight <= 0 ||
                glfwGetWindowAttrib(window, GLFW_ICONIFIED))
            {
                // Continue NPCs/autosave without busy-waiting or drawing an invisible framebuffer.
                glfwWaitEventsTimeout(UpdateStep);
                continue;
            }
            RenderProfiler::RecordUpdate(updateMs);
            RenderProfiler::RecordLoop(
                pollMs, updates, (std::max)(0.0, elapsed - MaxElapsed) * 1000);
            RenderProfiler::BeginFrame();
            const auto drawStart = Clock::now();
            world.Draw(*renderer);
            const auto drawEnd = Clock::now();
            glfwSwapBuffers(window);
            const auto swapEnd = Clock::now();
            RenderProfiler::RecordDisplay(
                std::chrono::duration<double, std::milli>(drawEnd - drawStart).count(),
                std::chrono::duration<double, std::milli>(swapEnd - drawEnd).count());
            RenderProfiler::EndFrame();
        }
    }
} // namespace

int main()
{
    glfwSetErrorCallback(Error);
    if (!glfwInit())
    {
        return 1;
    }
    // Preserve GDI bitmap text; the existing renderer requires a compatibility context.
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_COMPAT_PROFILE);
    glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_TRUE);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
    glfwWindowHint(GLFW_STENCIL_BITS, 0);
    glfwWindowHint(GLFW_SAMPLES, 0);
    glfwWindowHint(GLFW_SRGB_CAPABLE, GLFW_FALSE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    GLFWwindow* window =
        glfwCreateWindow(1280, 800, "GSE | Life & World - Level 1", nullptr, nullptr);
    if (!window)
    {
        glfwTerminate();
        return 1;
    }
    glfwSetWindowPos(window, 80, 60);
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    glewExperimental = GL_TRUE;
    const GLenum result = glewInit();
    if (result != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 compatibility context and GLEW are required.\n";
        if (result != GLEW_OK)
        {
            std::cerr << glewGetErrorString(result) << '\n';
        }
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    renderer = std::make_unique<Renderer>((std::max)(1, framebufferWidth),
                                          (std::max)(1, framebufferHeight));
    if (!renderer->IsInitialized())
    {
        std::cerr << "Renderer initialization failed. Check shader errors.\n";
        renderer.reset();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    world.LoadGame();
    RenderProfiler::Event(
        std::string("window backend=GLFW version=") + glfwGetVersionString() +
        " swap_interval=1 update_hz=60 max_catchup_steps=3 render_cap=none minimized=wait_events");
    std::cout << "WASD / arrows: move | Shift: run | wheel / +/-: zoom\n"
              << "E: interact | J: story | N: village | 1-3: trade | 4-6: story choice\n"
              << "V: range | C: grid | R: home | P: pause | Enter: next life | Esc: exit\n"
              << "F1-F6: post FX | [ / ]: exposure | F7: batching | F8: reload Art\n"
              << "F9: save | F10: new world (archives previous saves) | F11: VSync on/off\n"
              << "Shift+F12: test death (autosaved) | Enter: start next life\n"
              << "Simulation: fixed 60 Hz | Rendering: no software cap; VSync on by default\n"
              << "Detailed frame CPU/update/draw/swap/events counters: exe/Logs\n";
    glfwSetFramebufferSizeCallback(window, Resize);
    for (GLenum key : {GL_VENDOR, GL_RENDERER, GL_VERSION})
    {
        const auto* value = glGetString(key);
        RenderProfiler::Event("window_gl_info key=" + std::to_string(key) + " value=" +
                              (value ? reinterpret_cast<const char*>(value) : "unavailable"));
    }
    glfwSetWindowFocusCallback(window, Focus);
    glfwSetKeyCallback(window, Key);
    glfwSetScrollCallback(window, Scroll);
    glfwShowWindow(window);
    focused = glfwGetWindowAttrib(window, GLFW_FOCUSED) == GLFW_TRUE;
    Run(window);
    // One exit save. Destroy GPU/font resources while their GL context is still current.
    world.StopMonitoring();
    world.SaveGame("exit");
    renderer.reset();
    RenderProfiler::Shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
