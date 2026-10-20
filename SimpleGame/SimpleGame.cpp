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
#include "Dependencies/freeglut.h"
#include <Windows.h>
#include <algorithm>
#include <chrono>
#include <cctype>
#include <iostream>
#include <iterator>
#include <memory>

namespace
{
    std::unique_ptr<Renderer> renderer;
    World world;
    bool keys[256] = {};
    bool special[256] = {};
    bool closing = false;
    auto lastTick = std::chrono::steady_clock::now();

    void ClearInput()
    {
        std::fill(std::begin(keys), std::end(keys), false);
        std::fill(std::begin(special), std::end(special), false);
    }

    void Close()
    {
        if (closing)
        {
            return;
        }
        closing = true;
        world.StopMonitoring();
        world.SaveGame("exit");
        RenderProfiler::Shutdown();
        // Free GPU objects while the FreeGLUT window's context still exists.
        renderer.reset();
    }

    void Display()
    {
        if (closing || !renderer)
        {
            return;
        }
        RenderProfiler::BeginFrame();
        const auto drawStart = std::chrono::steady_clock::now();
        world.Draw(*renderer);
        const auto drawEnd = std::chrono::steady_clock::now();
        glutSwapBuffers();
        const auto swapEnd = std::chrono::steady_clock::now();
        RenderProfiler::RecordDisplay(
            std::chrono::duration<double, std::milli>(drawEnd - drawStart).count(),
            std::chrono::duration<double, std::milli>(swapEnd - drawEnd).count());
        RenderProfiler::EndFrame();
    }

    void Reshape(int width, int height)
    {
        if (renderer)
        {
            renderer->Resize(width, height);
        }
        glutPostRedisplay();
    }

    void Keyboard(unsigned char raw, int, int)
    {
        const unsigned char key = static_cast<unsigned char>(std::tolower(raw));
        if (keys[key])
        {
            return;
        }
        keys[key] = true;
        switch (key)
        {
        case 27:
            Close();
            glutLeaveMainLoop();
            break;
        case 'e':
            world.Interact();
            break;
        case 'j':
            world.ToggleStoryJournal();
            break;
        case '4':
        case '5':
        case '6':
            world.StoryCommand(key - '3');
            break;
        case 'n':
            world.ToggleVillageLedger();
            break;
        case '1':
        case '2':
        case '3':
            world.VillageCommand(key - '0');
            break;
        case 13:
            world.StartNextLife();
            ClearInput();
            break;
        case 'v':
            world.ToggleAttackRange();
            break;
        case 'c':
            world.ToggleChunks();
            break;
        case 'p':
            world.TogglePause();
            ClearInput();
            break;
        case 'r':
            world.ReturnHome();
            ClearInput();
            break;
        case '+':
        case '=':
            world.Zoom(1);
            break;
        case '-':
        case '_':
            world.Zoom(-1);
            break;
        case '[':
        case ']':
            if (renderer)
            {
                auto& exposure = renderer->Post().Options().exposure;
                exposure = std::clamp(exposure + (key == ']' ? 0.1f : -0.1f), 0.1f, 4.0f);
            }
            break;
        }
    }

    void KeyboardUp(unsigned char raw, int, int)
    {
        keys[static_cast<unsigned char>(std::tolower(raw))] = false;
    }

    void SpecialDown(int key, int, int)
    {
        if (key < 0 || key >= 256 || special[key])
        {
            return;
        }
        special[key] = true;
        if (!renderer)
        {
            return;
        }
        auto& effects = renderer->Post().Options();
        switch (key)
        {
        case GLUT_KEY_F1:
            effects.enabled = !effects.enabled;
            break;
        case GLUT_KEY_F2:
            effects.bloom = !effects.bloom;
            break;
        case GLUT_KEY_F3:
            effects.vignette = !effects.vignette;
            break;
        case GLUT_KEY_F4:
            effects.edgeBlur = !effects.edgeBlur;
            break;
        case GLUT_KEY_F5:
            effects.toneMapping = !effects.toneMapping;
            break;
        case GLUT_KEY_F6:
            renderer->Post().Reset();
            break;
        case GLUT_KEY_F7:
            renderer->ToggleBatching();
            break;
        case GLUT_KEY_F8:
            renderer->ReloadArtAssets();
            break;
        case GLUT_KEY_F9:
            world.SaveGame();
            break;
        case GLUT_KEY_F10:
            world.StartNewWorld();
            ClearInput();
            special[GLUT_KEY_F10] = true;
            break;
        }
    }

    void SpecialUp(int key, int, int)
    {
        if (key >= 0 && key < 256)
        {
            special[key] = false;
        }
    }

    void Wheel(int, int direction, int, int)
    {
        world.Zoom(direction);
    }

    void Tick(int)
    {
        if (closing)
        {
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        const float dt = (std::min)(0.05f, std::chrono::duration<float>(now - lastTick).count());
        lastTick = now;
        DWORD foregroundProcess = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &foregroundProcess);
        if (foregroundProcess != GetCurrentProcessId())
        {
            ClearInput();
        }
        const float x = static_cast<float>((keys['d'] || special[GLUT_KEY_RIGHT]) -
                                           (keys['a'] || special[GLUT_KEY_LEFT]));
        const float y = static_cast<float>((keys['s'] || special[GLUT_KEY_DOWN]) -
                                           (keys['w'] || special[GLUT_KEY_UP]));
        const auto updateStart = std::chrono::steady_clock::now();
        world.Update(dt, x, y, (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0);
        world.UpdateMonitoring();
        RenderProfiler::RecordUpdate(std::chrono::duration<double, std::milli>(
                                         std::chrono::steady_clock::now() - updateStart)
                                         .count());
        world.AutoSave();
        glutPostRedisplay();
        glutTimerFunc(16, Tick, 0);
    }
} // namespace

int main(int argc, char** argv)
{
    glutInit(&argc, argv);
    // Bitmap HUD text uses legacy raster functions alongside the shader renderer.
    glutInitContextVersion(3, 3);
    glutInitContextProfile(GLUT_COMPATIBILITY_PROFILE);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
    glutInitWindowSize(1280, 800);
    glutInitWindowPosition(80, 60);
    const int window = glutCreateWindow("GSE | Life & World - Level 1");
    if (window <= 0)
    {
        return 1;
    }

    glewExperimental = GL_TRUE;
    const GLenum result = glewInit();
    if (result != GLEW_OK || !GLEW_VERSION_3_3)
    {
        std::cerr << "OpenGL 3.3 compatibility context and GLEW are required.\n";
        if (result != GLEW_OK)
        {
            std::cerr << glewGetErrorString(result) << '\n';
        }
        glutDestroyWindow(window);
        return 1;
    }
    renderer.reset(new Renderer(1280, 800));
    if (!renderer->IsInitialized())
    {
        std::cerr << "Renderer initialization failed. Check the shader error above.\n";
        renderer.reset();
        glutDestroyWindow(window);
        return 1;
    }

    world.LoadGame();
    std::cout
        << "Level 1: farming, auto combat and inherited lives\n"
        << "WASD / arrows: move | Shift: run | wheel / +/-: zoom\n"
        << "E: interact / close | C: chunk grid | R: return home | P: pause | Esc: exit\n"
        << "V: attack range | Enter: next life after death | Combat pauses during dialogue\n"
        << "F1: post FX | F2: bloom | F3: vignette | F4: edge blur | F5: HDR tone map\n"
        << "F6: reset FX | [ / ]: exposure | HUD is not post-processed\n"
        << "F7: unified batching / adjacent reference | F8: reload Art asset catalog/cache\n"
        << "Detailed CSV and events: exe/Logs\n"
        << "Auto-resume from Saves/autosave.gse | F9: save | Autosave: 30s, checkpoints and exit\n"
        << "F10: new world (previous saves archived in Saves/Archives)\n"
        << "Inherited NPCs and world progress persist. No AI service is connected.\n"
        << "[Render] Every 1s: FPS, average frame ms, glDraw calls/frame (last/avg/min/max).\n"
        << "[Render] Includes geometry and post FX; excludes bitmap text and GL state changes.\n";
    glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
    glutIgnoreKeyRepeat(1);
    glutDisplayFunc(Display);
    glutReshapeFunc(Reshape);
    glutKeyboardFunc(Keyboard);
    glutKeyboardUpFunc(KeyboardUp);
    glutSpecialFunc(SpecialDown);
    glutSpecialUpFunc(SpecialUp);
    glutMouseWheelFunc(Wheel);
    glutCloseFunc(Close);
    lastTick = std::chrono::steady_clock::now();
    glutTimerFunc(16, Tick, 0);
    glutMainLoop();
    return 0;
}
