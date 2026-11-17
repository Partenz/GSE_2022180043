#include "stdafx.h"
#include "RenderProfiler.h"
#include "RuntimePaths.h"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace
{
    using Clock = std::chrono::steady_clock;
    constexpr double LogIntervalSeconds = 1.0;
    constexpr std::uint64_t FramesPerFile = 60000;
    const char* CsvHeader =
        "frame,elapsed_s,frame_interval_ms,batching,width,height,fx_mask,exposure,camera_x,camera_"
        "y,zoom,chunks,draw_calls,world_draws,post_draws,ui_draws,flushes,empty_flushes,text_"
        "barriers,instances,triangle_instances,quad_instances,ellipse_instances,reference_geometry_"
        "draws,instance_upload_bytes,instance_buffer_reallocs,useful_vertices,submitted_vertices,"
        "glyph_misses,update_cpu_ms,draw_cpu_ms,swap_cpu_ms,event_poll_cpu_ms,simulation_steps,"
        "simulation_dropped_ms\n";

    struct Frame
    {
        std::uint64_t draws = 0;
        std::array<std::uint64_t, 3> passes = {};
        std::uint64_t flushes = 0;
        std::uint64_t emptyFlushes = 0;
        std::uint64_t textBarriers = 0;
        std::uint64_t instances = 0;
        std::array<std::uint64_t, 3> kinds = {};
        std::uint64_t referenceRuns = 0;
        std::uint64_t uploadBytes = 0;
        std::uint64_t reallocs = 0;
        std::uint64_t usefulVertices = 0;
        std::uint64_t submittedVertices = 0;
        std::uint64_t glyphMisses = 0;
        double updateMs = 0;
        double pollMs = 0;
        double droppedMs = 0;
        unsigned simulationSteps = 0;
        double drawMs = 0;
        double swapMs = 0;
        bool batching = true;
        int width = 0;
        int height = 0;
        unsigned effects = 0;
        float exposure = 0;
        double cameraX = 0;
        double cameraY = 0;
        float zoom = 0;
        size_t chunks = 0;
    };

    struct Statistics
    {
        Frame frame;
        RenderProfiler::Pass pass = RenderProfiler::Pass::World;
        Clock::time_point sessionStart = Clock::now();
        Clock::time_point windowStart;
        Clock::time_point lastFrame;
        bool started = false;
        bool filesInitialized = false;
        bool fileWarning = false;
        std::uint64_t frameId = 0;
        std::uint64_t frames = 0;
        std::uint64_t totalDraws = 0;
        std::uint64_t minDraws = 0;
        std::uint64_t maxDraws = 0;
        double pendingUpdateMs = 0;
        double pendingPollMs = 0;
        double pendingDroppedMs = 0;
        unsigned pendingSimulationSteps = 0;
        unsigned part = 0;
        std::filesystem::path prefix;
        std::ofstream csv;
        std::ofstream events;
    };

    Statistics& State()
    {
        static Statistics state;
        return state;
    }

    double Milliseconds(Clock::duration duration)
    {
        return std::chrono::duration<double, std::milli>(duration).count();
    }

    void OpenCsv(Statistics& state)
    {
        auto path = state.prefix;
        path += "_frames_" + std::to_string(state.part++) + ".csv";
        state.csv.open(path, std::ios::out | std::ios::trunc);
        if (state.csv)
        {
            state.csv << CsvHeader;
        }
    }

    void InitializeFiles(Statistics& state)
    {
        if (state.filesInitialized)
        {
            return;
        }
        state.filesInitialized = true;
        const auto directory = RuntimeDirectory() / L"Logs";
        std::error_code error;
        std::filesystem::create_directories(directory, error);
        SYSTEMTIME time = {};
        GetLocalTime(&time);
        std::ostringstream name;
        name << "render_" << time.wYear << std::setfill('0') << std::setw(2) << time.wMonth
             << std::setw(2) << time.wDay << '_' << std::setw(2) << time.wHour << std::setw(2)
             << time.wMinute << std::setw(2) << time.wSecond << '_' << time.wMilliseconds << '_'
             << GetCurrentProcessId();
        state.prefix = directory / name.str();
        if (!error)
        {
            auto path = state.prefix;
            path += "_events.log";
            state.events.open(path, std::ios::out | std::ios::trunc);
            OpenCsv(state);
        }
        if (error || !state.csv || !state.events)
        {
            std::cerr << "[Profile] Cannot create log files; console profiling remains enabled.\n";
            state.fileWarning = true;
        }
        else
        {
            std::cout << "[Profile] Session files: " << state.prefix.u8string() << "_*\n";
        }
        if (state.events)
        {
#ifdef GSE_DEBUG_BUILD
            state.events << "build=Debug optimization=O2 crt=MD ";
#else
            state.events << "build=Release ";
#endif
            state.events << "compiled=" << __DATE__ << ' ' << __TIME__
                         << " schema=2 backend=GLFW update_hz=60\n";
            for (GLenum key : {GL_VENDOR, GL_RENDERER, GL_VERSION})
            {
                const auto* value = glGetString(key);
                state.events << "gl_info key=" << key << " value="
                             << (value ? reinterpret_cast<const char*>(value) : "unavailable")
                             << '\n';
            }
            state.events << "counts=explicit_glDraw_calls bitmap_text_excluded=1 "
                            "cpu_times_not_gpu=1 csv_rotation_frames=60000\n";
        }
    }
} // namespace

void RenderProfiler::Event(const std::string& message)
{
    auto& state = State();
    InitializeFiles(state);
    std::cout << "[Profile] " << message << '\n';
    if (state.events)
    {
        state.events << "t_ms=" << Milliseconds(Clock::now() - state.sessionStart) << ' ' << message
                     << '\n';
        state.events.flush();
    }
}

void RenderProfiler::BeginFrame()
{
    auto& state = State();
    InitializeFiles(state);
    state.frame = Frame{};
    state.frame.updateMs = state.pendingUpdateMs;
    state.pendingUpdateMs = 0;
    state.frame.pollMs = state.pendingPollMs;
    state.frame.droppedMs = state.pendingDroppedMs;
    state.frame.simulationSteps = state.pendingSimulationSteps;
    state.pendingPollMs = state.pendingDroppedMs = 0;
    state.pendingSimulationSteps = 0;
    if (!state.started)
    {
        state.windowStart = Clock::now();
        state.lastFrame = state.windowStart;
        state.started = true;
    }
}

void RenderProfiler::EndFrame()
{
    auto& state = State();
    const Frame& f = state.frame;
    const auto now = Clock::now();
    const double intervalMs = Milliseconds(now - state.lastFrame);
    state.lastFrame = now;
    ++state.frameId;
    ++state.frames;
    state.totalDraws += f.draws;
    state.minDraws = state.frames == 1 ? f.draws : (std::min)(state.minDraws, f.draws);
    state.maxDraws = state.frames == 1 ? f.draws : (std::max)(state.maxDraws, f.draws);
    if (state.csv)
    {
        state.csv << std::fixed << std::setprecision(4) << state.frameId << ','
                  << Milliseconds(now - state.sessionStart) / 1000.0 << ',' << intervalMs << ','
                  << f.batching << ',' << f.width << ',' << f.height << ',' << f.effects << ','
                  << f.exposure << ',' << f.cameraX << ',' << f.cameraY << ',' << f.zoom << ','
                  << f.chunks << ',' << f.draws << ',' << f.passes[0] << ',' << f.passes[1] << ','
                  << f.passes[2] << ',' << f.flushes << ',' << f.emptyFlushes << ','
                  << f.textBarriers << ',' << f.instances << ',' << f.kinds[0] << ',' << f.kinds[1]
                  << ',' << f.kinds[2] << ',' << f.referenceRuns << ',' << f.uploadBytes << ','
                  << f.reallocs << ',' << f.usefulVertices << ',' << f.submittedVertices << ','
                  << f.glyphMisses << ',' << f.updateMs << ',' << f.drawMs << ',' << f.swapMs << ','
                  << f.pollMs << ',' << f.simulationSteps << ',' << f.droppedMs << '\n';
        if (state.frameId % FramesPerFile == 0)
        {
            state.csv.close();
            state.csv.clear();
            OpenCsv(state);
        }
    }
    const double elapsed = std::chrono::duration<double>(now - state.windowStart).count();
    if (elapsed < LogIntervalSeconds)
    {
        return;
    }
    const double frames = static_cast<double>(state.frames);
    std::ostringstream line;
    line << std::fixed << std::setprecision(1) << "[Render] FPS: " << frames / elapsed
         << " | Frame avg: " << std::setprecision(2) << elapsed * 1000.0 / frames << " ms"
         << " | glDraw/frame: last=" << f.draws << " avg=" << std::setprecision(1)
         << state.totalDraws / frames << " min=" << state.minDraws << " max=" << state.maxDraws
         << " | mode=" << (f.batching ? "unified" : "adjacent") << " | last W/P/UI=" << f.passes[0]
         << '/' << f.passes[1] << '/' << f.passes[2] << " instances=" << f.instances
         << " reference_runs=" << f.referenceRuns << " upload_KiB=" << f.uploadBytes / 1024.0
         << " CPU(update/draw/swap)_ms=" << f.updateMs << '/' << f.drawMs << '/' << f.swapMs
         << '\n';
    std::cout << line.str() << std::flush;
    if (state.events)
    {
        state.events << line.str();
        state.events.flush();
    }
    if (state.csv)
    {
        state.csv.flush();
    }
    if ((!state.csv || !state.events) && !state.fileWarning)
    {
        std::cerr << "[Profile] File logging failed (possibly disk full); console continues.\n";
        state.fileWarning = true;
    }
    state.windowStart = now;
    state.frames = 0;
    state.totalDraws = 0;
}

void RenderProfiler::SetPass(Pass pass)
{
    State().pass = pass;
}

void RenderProfiler::SetBatching(bool enabled)
{
    State().frame.batching = enabled;
}

void RenderProfiler::RecordFlush(bool empty)
{
    ++State().frame.flushes;
    if (empty)
    {
        ++State().frame.emptyFlushes;
    }
}

void RenderProfiler::RecordTextBoundary()
{
    ++State().frame.textBarriers;
}

void RenderProfiler::RecordGlyphMiss()
{
    ++State().frame.glyphMisses;
}

void RenderProfiler::RecordUpdate(double milliseconds)
{
    State().pendingUpdateMs += milliseconds;
}

void RenderProfiler::RecordLoop(double pollMilliseconds,
                                unsigned simulationSteps,
                                double droppedMilliseconds)
{
    auto& state = State();
    state.pendingPollMs += pollMilliseconds;
    state.pendingSimulationSteps += simulationSteps;
    state.pendingDroppedMs += droppedMilliseconds;
}

void RenderProfiler::RecordDisplay(double drawMilliseconds, double swapMilliseconds)
{
    State().frame.drawMs = drawMilliseconds;
    State().frame.swapMs = swapMilliseconds;
}

void RenderProfiler::RecordBatch(size_t instances,
                                 size_t referenceRuns,
                                 size_t uploadBytes,
                                 bool reallocated,
                                 const std::array<size_t, 3>& kinds,
                                 size_t usefulVertices,
                                 size_t submittedVertices)
{
    auto& f = State().frame;
    f.instances += instances;
    f.referenceRuns += referenceRuns;
    f.uploadBytes += uploadBytes;
    f.reallocs += reallocated ? 1 : 0;
    f.usefulVertices += usefulVertices;
    f.submittedVertices += submittedVertices;
    for (size_t i = 0; i < kinds.size(); ++i)
    {
        f.kinds[i] += kinds[i];
    }
}

void RenderProfiler::DrawArrays(GLenum mode, GLint first, GLsizei count)
{
    glDrawArrays(mode, first, count);
    ++State().frame.draws;
    ++State().frame.passes[static_cast<size_t>(State().pass)];
}

void RenderProfiler::DrawArraysInstanced(GLenum mode, GLint first, GLsizei count, GLsizei instances)
{
    glDrawArraysInstanced(mode, first, count, instances);
    ++State().frame.draws;
    ++State().frame.passes[static_cast<size_t>(State().pass)];
}

void RenderProfiler::Shutdown()
{
    auto& state = State();
    if (state.events)
    {
        state.events << "session_end frames=" << state.frameId << '\n';
        state.events.flush();
    }
    if (state.csv)
    {
        state.csv.flush();
    }
}

void RenderProfiler::RecordContext(int width, int height, unsigned effects, float exposure)
{
    auto& f = State().frame;
    f.width = width;
    f.height = height;
    f.effects = effects;
    f.exposure = exposure;
}

void RenderProfiler::RecordWorld(double x, double y, float zoom, size_t chunks)
{
    auto& f = State().frame;
    f.cameraX = x;
    f.cameraY = y;
    f.zoom = zoom;
    f.chunks = chunks;
}
