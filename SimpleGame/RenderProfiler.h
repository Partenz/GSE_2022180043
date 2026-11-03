#pragma once
#include "Dependencies/glew.h"
#include <array>
#include <cstddef>
#include <string>

// Single render-thread profiling. Count actual GL submissions, not objects or instances.
// Route new draw entry points through this class to keep the frame total complete.
class RenderProfiler
{
public:

    enum class Pass
    {
        World,
        Post,
        UI
    };
    static void SetPass(Pass pass);
    static void SetBatching(bool enabled);
    static void RecordContext(int width, int height, unsigned effects, float exposure);
    static void RecordWorld(double x, double y, float zoom, size_t chunks);
    static void RecordFlush(bool empty);
    static void RecordTextBoundary();
    static void RecordGlyphMiss();
    static void RecordUpdate(double milliseconds);
    static void RecordLoop(double pollMilliseconds,
                           unsigned simulationSteps,
                           double droppedMilliseconds);
    static void RecordDisplay(double drawMilliseconds, double swapMilliseconds);
    static void RecordBatch(size_t instances,
                            size_t referenceRuns,
                            size_t uploadBytes,
                            bool reallocated,
                            const std::array<size_t, 3>& kinds,
                            size_t usefulVertices,
                            size_t submittedVertices);
    static void Event(const std::string& message);
    static void Shutdown();

    static void BeginFrame();
    static void EndFrame();
    static void DrawArrays(GLenum mode, GLint first, GLsizei count);
    static void DrawArraysInstanced(GLenum mode, GLint first, GLsizei count, GLsizei instances);
};
