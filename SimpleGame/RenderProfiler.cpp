#include "stdafx.h"
#include "RenderProfiler.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace
{
    using Clock = std::chrono::steady_clock;
    constexpr double LogIntervalSeconds = 1.0;

    struct FrameStatistics
    {
        Clock::time_point windowStart;
        bool started = false;
        std::uint64_t drawCalls = 0;
        std::uint64_t frames = 0;
        std::uint64_t totalDrawCalls = 0;
        std::uint64_t minDrawCalls = 0;
        std::uint64_t maxDrawCalls = 0;
    };

    FrameStatistics statistics;
} // namespace

void RenderProfiler::BeginFrame()
{
    statistics.drawCalls = 0;
    if (!statistics.started)
    {
        statistics.windowStart = Clock::now();
        statistics.started = true;
    }
}

void RenderProfiler::EndFrame()
{
    ++statistics.frames;
    statistics.totalDrawCalls += statistics.drawCalls;
    if (statistics.frames == 1)
    {
        statistics.minDrawCalls = statistics.drawCalls;
        statistics.maxDrawCalls = statistics.drawCalls;
    }
    else
    {
        statistics.minDrawCalls = (std::min)(statistics.minDrawCalls, statistics.drawCalls);
        statistics.maxDrawCalls = (std::max)(statistics.maxDrawCalls, statistics.drawCalls);
    }

    const auto now = Clock::now();
    const double elapsed = std::chrono::duration<double>(now - statistics.windowStart).count();
    if (elapsed < LogIntervalSeconds)
    {
        return;
    }

    // Wall-clock presentation cadence includes update/timer/swap waits. This is not GPU time.
    const double frames = static_cast<double>(statistics.frames);
    std::ostringstream line;
    line << std::fixed << std::setprecision(1) << "[Render] FPS: " << frames / elapsed
         << " | Frame avg: " << std::setprecision(2) << elapsed * 1000.0 / frames << " ms"
         << " | glDraw/frame: last=" << statistics.drawCalls << " avg=" << std::setprecision(1)
         << statistics.totalDrawCalls / frames << " min=" << statistics.minDrawCalls
         << " max=" << statistics.maxDrawCalls << '\n';
    std::cout << line.str() << std::flush;

    statistics.windowStart = now;
    statistics.frames = 0;
    statistics.totalDrawCalls = 0;
}

void RenderProfiler::DrawArrays(GLenum mode, GLint first, GLsizei count)
{
    glDrawArrays(mode, first, count);
    ++statistics.drawCalls;
}

void RenderProfiler::DrawArraysInstanced(GLenum mode, GLint first, GLsizei count, GLsizei instances)
{
    glDrawArraysInstanced(mode, first, count, instances);
    ++statistics.drawCalls;
}
