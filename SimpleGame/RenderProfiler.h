#pragma once
#include "Dependencies/glew.h"

// Single render-thread profiling. Count actual GL submissions, not objects or instances.
// Route new draw entry points through this class to keep the frame total complete.
class RenderProfiler
{
public:

    static void BeginFrame();
    static void EndFrame();
    static void DrawArrays(GLenum mode, GLint first, GLsizei count);
    static void DrawArraysInstanced(GLenum mode, GLint first, GLsizei count, GLsizei instances);
};
