#include "stdafx.h"
#include "ArtLibrary.h"
#include "ShaderLibrary.h"
#include "RenderProfiler.h"
#include "RuntimePaths.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <iostream>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>

namespace
{
    std::vector<std::string> Split(const std::string& text, char separator)
    {
        std::vector<std::string> fields;
        size_t start = 0;
        for (;;)
        {
            const size_t end = text.find(separator, start);
            fields.push_back(text.substr(start, end == std::string::npos ? end : end - start));
            if (end == std::string::npos)
            {
                return fields;
            }
            start = end + 1;
        }
    }

    struct GpuAsset
    {
        Art::Asset asset;
        GLuint vao = 0;
        GLuint vbo = 0;
        GLuint poseBuffer = 0;
        GLuint poseTexture = 0;
        std::uint64_t nextPoseRevision = 0;
        std::uint64_t uploadedRevision = 0;

        struct Pose
        {
            Art::AnimationPlayer player;
            std::vector<Art::Matrix> matrices;
            const Art::Asset* donor = nullptr;
            std::uint64_t frame = 0;
            std::uint64_t revision = 0;
        };

        std::map<std::uint64_t, Pose> poses;
        std::set<const Art::Asset*> compatibleDonors;

        ~GpuAsset()
        {
            if (poseTexture)
            {
                glDeleteTextures(1, &poseTexture);
            }
            if (poseBuffer)
            {
                glDeleteBuffers(1, &poseBuffer);
            }
            if (vbo)
            {
                glDeleteBuffers(1, &vbo);
            }
            if (vao)
            {
                glDeleteVertexArrays(1, &vao);
            }
        }

        void Upload()
        {
            GLint maximum = 0;
            glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE, &maximum);
            if (asset.matrixCount * 4 > static_cast<size_t>(maximum))
            {
                throw std::runtime_error("Skin palette exceeds GPU texture-buffer limit");
            }
            glGenVertexArrays(1, &vao);
            glGenBuffers(1, &vbo);
            glGenBuffers(1, &poseBuffer);
            glGenTextures(1, &poseTexture);
            if (!vao || !vbo || !poseBuffer || !poseTexture)
            {
                throw std::runtime_error("GLB GPU resource allocation failed");
            }
            glBindVertexArray(vao);
            glBindBuffer(GL_ARRAY_BUFFER, vbo);
            glBufferData(GL_ARRAY_BUFFER,
                         asset.vertices.size() * sizeof(Art::Vertex),
                         asset.vertices.data(),
                         GL_STATIC_DRAW);
            auto attribute = [](GLuint index, GLint count, size_t offset)
            {
                glEnableVertexAttribArray(index);
                glVertexAttribPointer(index,
                                      count,
                                      GL_FLOAT,
                                      GL_FALSE,
                                      sizeof(Art::Vertex),
                                      reinterpret_cast<const void*>(offset));
            };
            attribute(0, 3, offsetof(Art::Vertex, position));
            attribute(1, 3, offsetof(Art::Vertex, normal));
            attribute(2, 4, offsetof(Art::Vertex, color));
            attribute(3, 3, offsetof(Art::Vertex, emission));
            glEnableVertexAttribArray(4);
            glVertexAttribIPointer(4,
                                   4,
                                   GL_UNSIGNED_INT,
                                   sizeof(Art::Vertex),
                                   reinterpret_cast<const void*>(offsetof(Art::Vertex, joints)));
            attribute(5, 4, offsetof(Art::Vertex, weights));
            glEnableVertexAttribArray(6);
            glVertexAttribIPointer(
                6,
                1,
                GL_INT,
                sizeof(Art::Vertex),
                reinterpret_cast<const void*>(offsetof(Art::Vertex, paletteRole)));
            glBindBuffer(GL_TEXTURE_BUFFER, poseBuffer);
            glBufferData(GL_TEXTURE_BUFFER,
                         asset.matrixCount * sizeof(Art::Matrix),
                         nullptr,
                         GL_DYNAMIC_DRAW);
            glBindTexture(GL_TEXTURE_BUFFER, poseTexture);
            glTexBuffer(GL_TEXTURE_BUFFER, GL_RGBA32F, poseBuffer);
            glBindVertexArray(0);
        }

        void CheckDonor(const Art::Asset* donor)
        {
            if (!donor || compatibleDonors.count(donor))
            {
                return;
            }
            // Parts must share the donor's rest skeleton, not merely bone names.
            for (const auto& clip : donor->clips)
            {
                for (const auto& track : clip.tracks)
                {
                    auto source = donor->nodeNames.find(track.nodeName);
                    auto target = asset.nodeNames.find(track.nodeName);
                    if (source == donor->nodeNames.end() || target == asset.nodeNames.end())
                    {
                        throw std::runtime_error("Missing donor bone: " + track.nodeName);
                    }
                    const auto& a = donor->nodes[source->second];
                    const auto& b = asset.nodes[target->second];
                    const auto parentName = [](const Art::Asset& model, const Art::Node& node)
                    {
                        return node.parent < 0 ? std::string{} : model.nodes[node.parent].name;
                    };
                    if (a.hasMatrix || b.hasMatrix || parentName(*donor, a) != parentName(asset, b))
                    {
                        throw std::runtime_error("Incompatible donor hierarchy: " + track.nodeName);
                    }
                    const auto ma = Art::Transform(a.translation, a.rotation, a.scale);
                    const auto mb = Art::Transform(b.translation, b.rotation, b.scale);
                    for (size_t i = 0; i < ma.size(); ++i)
                    {
                        if (std::abs(ma[i] - mb[i]) > 0.001f)
                        {
                            throw std::runtime_error("Incompatible donor rest pose: " +
                                                     track.nodeName);
                        }
                    }
                }
            }
            compatibleDonors.insert(donor);
        }

        const Pose& PoseFor(const ArtDrawRequest& request,
                            const Art::Asset* donor,
                            std::uint64_t frame)
        {
            CheckDonor(donor);
            const bool staticPose = !donor && asset.clips.empty();
            auto& pose = poses[staticPose ? 0 : request.instance];
            if (pose.matrices.empty() || pose.player.clip != request.animation.clip ||
                pose.player.time != request.animation.time ||
                pose.player.loop != request.animation.loop || pose.donor != donor)
            {
                asset.Evaluate(request.animation, pose.matrices, donor);
                pose.player = request.animation;
                pose.donor = donor;
                pose.revision = ++nextPoseRevision;
            }
            pose.frame = frame;
            return pose;
        }
    };
} // namespace

struct ArtLibrary::State
{
    explicit State(ShaderLibrary& library) : shaders(library)
    {
    }

    struct Entry
    {
        std::filesystem::path path;
        std::string donor;
    };

    struct Recipe
    {
        std::vector<std::string> parts;
        std::array<float, 16> palette{};
    };

    ShaderLibrary& shaders;
    GLuint program = 0;
    bool attempted = false;
    std::uint64_t frame = 0;
    size_t draws = 0;
    size_t poseBytes = 0;
    size_t environmentDraws = 0;
    size_t fadeDepthDraws = 0;
    std::map<std::string, Entry> entries;
    std::map<std::string, Recipe> recipes;
    std::map<std::filesystem::path, std::shared_ptr<GpuAsset>> cache;
    std::set<std::string> failures;
    std::set<std::string> missingClips;
    std::map<std::string, GLint> uniforms;

    void LoadCatalog()
    {
        attempted = true;
        const auto root = std::filesystem::weakly_canonical(RuntimeDirectory() / L"Assets");
        const auto catalogPath = root / L"art_catalog.tsv";
        std::ifstream input(catalogPath, std::ios::binary | std::ios::ate);
        if (!input || input.tellg() > 8 * 1024 * 1024)
        {
            throw std::runtime_error(
                "Assets/art_catalog.tsv missing or oversized; run Prepare-ArtAssets.ps1");
        }
        input.seekg(0);
        std::string line;
        std::getline(input, line);
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        if (line != "GSE_ART_CATALOG\t1")
        {
            throw std::runtime_error("Unsupported Art catalog version");
        }
        std::map<std::string, Entry> newEntries;
        std::map<std::string, Recipe> newRecipes;
        while (std::getline(input, line))
        {
            if (!line.empty() && line.back() == '\r')
            {
                line.pop_back();
            }
            const auto fields = Split(line, '\t');
            if (fields.size() != 4 || fields[1].empty())
            {
                throw std::runtime_error("Invalid Art catalog row");
            }
            if (fields[0] == "A")
            {
                const auto relative = std::filesystem::u8path(fields[2]);
                if (relative.empty() || relative.is_absolute() || relative.has_root_name())
                {
                    throw std::runtime_error("Invalid Art asset path");
                }
                const auto path = std::filesystem::weakly_canonical(root / relative);
                const auto inside = path.lexically_relative(root);
                if (inside.empty() || *inside.begin() == L".." || path.extension() != L".glb")
                {
                    throw std::runtime_error("Art asset escapes Assets root or is not GLB");
                }
                if (!newEntries.emplace(fields[1], Entry{path, fields[3]}).second)
                {
                    throw std::runtime_error("Duplicate Art asset id");
                }
            }
            else if (fields[0] == "R")
            {
                Recipe recipe;
                recipe.parts = Split(fields[2], ';');
                const auto colors = Split(fields[3], ',');
                if (recipe.parts.empty() || recipe.parts.size() > 8 || colors.size() != 16)
                {
                    throw std::runtime_error("Invalid NPC recipe");
                }
                for (size_t i = 0; i < colors.size(); ++i)
                {
                    size_t consumed = 0;
                    recipe.palette[i] = std::stof(colors[i], &consumed);
                    if (consumed != colors[i].size() || !std::isfinite(recipe.palette[i]) ||
                        recipe.palette[i] < 0 || recipe.palette[i] > 1)
                    {
                        throw std::runtime_error("Invalid NPC palette");
                    }
                }
                if (!newRecipes.emplace(fields[1], std::move(recipe)).second)
                {
                    throw std::runtime_error("Duplicate NPC recipe");
                }
            }
            else
            {
                throw std::runtime_error("Unknown Art catalog row");
            }
        }
        for (const auto& entry : newEntries)
        {
            if (!entry.second.donor.empty() && !newEntries.count(entry.second.donor))
            {
                throw std::runtime_error("Animation donor missing from catalog");
            }
        }
        for (const auto& recipe : newRecipes)
        {
            if (newEntries.count(recipe.first))
            {
                throw std::runtime_error("Recipe/asset id collision");
            }
            for (const auto& part : recipe.second.parts)
            {
                if (!newEntries.count(part))
                {
                    throw std::runtime_error("NPC recipe part missing from catalog");
                }
            }
        }
        program = shaders.GetProgram("ArtModel.vs", "ArtModel.fs");
        if (!program)
        {
            throw std::runtime_error("ArtModel shader unavailable");
        }
        entries = std::move(newEntries);
        recipes = std::move(newRecipes);
        std::cout << "[Art] catalog aliases=" << entries.size() << " recipes=" << recipes.size()
                  << "\n";
        RenderProfiler::Event("art_catalog aliases=" + std::to_string(entries.size()) +
                              " recipes=" + std::to_string(recipes.size()));
    }

    std::shared_ptr<GpuAsset> Get(const std::string& id)
    {
        const auto entry = entries.find(id);
        if (entry == entries.end())
        {
            throw std::runtime_error("Unknown Art asset: " + id);
        }
        auto found = cache.find(entry->second.path);
        if (found != cache.end())
        {
            if (!found->second)
            {
                throw std::runtime_error("Previously failed Art asset: " + id);
            }
            return found->second;
        }
        cache[entry->second.path] = nullptr;
        const auto start = std::chrono::steady_clock::now();
        auto model = std::make_shared<GpuAsset>();
        model->asset.Load(entry->second.path);
        model->Upload();
        cache[entry->second.path] = model;
        const double ms =
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start)
                .count();
        const std::string event =
            "art_load id=" + id + " vertices=" + std::to_string(model->asset.vertices.size()) +
            " nodes=" + std::to_string(model->asset.nodes.size()) +
            " skins=" + std::to_string(model->asset.skins.size()) +
            " clips=" + std::to_string(model->asset.clips.size()) + " gpu_vertex_bytes=" +
            std::to_string(model->asset.vertices.size() * sizeof(Art::Vertex)) +
            " load_upload_ms=" + std::to_string(ms);
        std::cout << "[Art] " << event << "\n";
        RenderProfiler::Event(event);
        return model;
    }

    const Art::Asset* Donor(const std::string& id)
    {
        const auto& name = entries.at(id).donor;
        return name.empty() ? nullptr : &Get(name)->asset;
    }
};

ArtLibrary::ArtLibrary(ShaderLibrary& shaders) : m_State(std::make_unique<State>(shaders))
{
}

ArtLibrary::~ArtLibrary() = default;

void ArtLibrary::BeginFrame()
{
    auto& state = *m_State;
    ++state.frame;
    if (state.frame % 120 == 0)
    {
        for (auto& cached : state.cache)
        {
            if (!cached.second)
            {
                continue;
            }
            auto& poses = cached.second->poses;
            for (auto it = poses.begin(); it != poses.end();)
            {
                if (it->second.frame + 120 < state.frame)
                {
                    it = poses.erase(it);
                }
                else
                {
                    ++it;
                }
            }
        }
        RenderProfiler::Event("art_window frames=120 draws=" + std::to_string(state.draws) +
                              " environment_draws=" + std::to_string(state.environmentDraws) +
                              " fade_depth_draws=" + std::to_string(state.fadeDepthDraws) +
                              " pose_upload_bytes=" + std::to_string(state.poseBytes) +
                              " cached_files=" + std::to_string(state.cache.size()));
        state.draws = state.poseBytes = 0;
        state.environmentDraws = state.fadeDepthDraws = 0;
    }
}

void ArtLibrary::Reload()
{
    auto& state = *m_State;
    state.cache.clear();
    state.entries.clear();
    state.recipes.clear();
    state.failures.clear();
    state.missingClips.clear();
    state.attempted = false;
    RenderProfiler::Event("art_reload requested=1");
}

bool ArtLibrary::Draw(
    const ArtDrawRequest& request, int width, int height, bool topDown, bool linear)
{
    auto& state = *m_State;
    if (state.failures.count(request.asset))
    {
        return false;
    }
    try
    {
        if (!state.attempted)
        {
            state.LoadCatalog();
        }
        if (!state.program || state.entries.empty())
        {
            return false;
        }
        const auto recipe = state.recipes.find(request.asset);
        const std::vector<std::string> parts = recipe == state.recipes.end()
                                                   ? std::vector<std::string>{request.asset}
                                                   : recipe->second.parts;
        std::vector<std::shared_ptr<GpuAsset>> models;
        std::vector<const GpuAsset::Pose*> poses;
        // Resolve and evaluate every part before drawing anything: fallback is never half an NPC.
        for (const auto& id : parts)
        {
            auto model = state.Get(id);
            const auto* donor = state.Donor(id);
            const auto& source = donor ? *donor : model->asset;
            if (!source.clips.empty() && !source.FindClip(request.animation.clip) &&
                state.missingClips.insert(id + ":" + request.animation.clip).second)
            {
                RenderProfiler::Event("art_clip_missing id=" + id +
                                      " clip=" + request.animation.clip + " fallback=Idle_or_bind");
            }
            poses.push_back(&model->PoseFor(request, donor, state.frame));
            models.push_back(std::move(model));
        }
        auto minimum = models.front()->asset.minimum;
        auto maximum = models.front()->asset.maximum;
        for (const auto& model : models)
        {
            for (int axis = 0; axis < 3; ++axis)
            {
                minimum[axis] = (std::min)(minimum[axis], model->asset.minimum[axis]);
                maximum[axis] = (std::max)(maximum[axis], model->asset.maximum[axis]);
            }
        }
        // Fit in local game axes before yaw. Heights and footprints are independently controllable.
        const float extents[] = {
            maximum[0] - minimum[0], maximum[2] - minimum[2], maximum[1] - minimum[1]};
        const float targets[] = {request.fitWidth, request.fitDepth, request.fitHeight};
        float scale[] = {request.scale, request.scale, request.scale};
        float factor = (std::numeric_limits<float>::max)();
        bool fitted = false;
        for (int axis = 0; axis < 3; ++axis)
        {
            if (targets[axis] > 0)
            {
                const float fit = targets[axis] / (std::max)(0.001f, extents[axis]);
                scale[axis] *= fit;
                factor = (std::min)(factor, fit);
                fitted = true;
            }
        }
        if (!request.stretchToFit && fitted)
        {
            std::fill_n(scale, 3, request.scale * factor);
        }
        const float offset[] = {request.groundCentered ? -(minimum[0] + maximum[0]) * 0.5f : 0,
                                request.groundCentered ? (minimum[2] + maximum[2]) * 0.5f : 0,
                                request.groundCentered ? -minimum[1] : 0};
        float opacity = request.opacity;
        if (request.fadeOccluder && !topDown)
        {
            Point low{(std::numeric_limits<float>::max)(), (std::numeric_limits<float>::max)()};
            Point high{-low.x, -low.y};
            const float c = std::cos(request.yaw);
            const float s = std::sin(request.yaw);
            for (int corner = 0; corner < 8; ++corner)
            {
                const float x = ((corner & 1 ? maximum[0] : minimum[0]) + offset[0]) * scale[0];
                const float y = (-(corner & 2 ? maximum[2] : minimum[2]) + offset[1]) * scale[1];
                const float h = ((corner & 4 ? maximum[1] : minimum[1]) + offset[2]) * scale[2];
                const float rx = c * x - s * y;
                const float ry = s * x + c * y;
                const Point p{request.origin.x + (rx - ry) * 32 * request.zoom,
                              request.origin.y +
                                  ((rx + ry) * 16 - h * 32 - request.heightOffset) * request.zoom};
                low.x = (std::min)(low.x, p.x);
                low.y = (std::min)(low.y, p.y);
                high.x = (std::max)(high.x, p.x);
                high.y = (std::max)(high.y, p.y);
            }
            if (high.x >= request.fadeTopLeft.x && low.x <= request.fadeBottomRight.x &&
                high.y >= request.fadeTopLeft.y && low.y <= request.fadeBottomRight.y)
            {
                opacity *= 0.20f;
            }
        }
        glUseProgram(state.program);
        auto uniform = [&](const char* name)
        {
            const auto found = state.uniforms.find(name);
            if (found != state.uniforms.end())
            {
                return found->second;
            }
            const GLint location = glGetUniformLocation(state.program, name);
            state.uniforms.emplace(name, location);
            return location;
        };
        glUniform2f(uniform("u_Viewport"), static_cast<float>(width), static_cast<float>(height));
        glUniform2f(uniform("u_Origin"), request.origin.x, request.origin.y);
        glUniform1f(uniform("u_Zoom"), request.zoom);
        glUniform1f(uniform("u_Yaw"), request.yaw);
        glUniform3fv(uniform("u_Scale"), 1, scale);
        glUniform3fv(uniform("u_ModelOffset"), 1, offset);
        glUniform1f(uniform("u_Opacity"), opacity);
        glUniform1f(uniform("u_Height"), request.heightOffset);
        glUniform1i(uniform("u_TopDown"), topDown);
        glUniform1i(uniform("u_Linear"), linear);
        glUniform1i(uniform("u_UsePalette"), recipe != state.recipes.end());
        if (recipe != state.recipes.end())
        {
            glUniform4fv(uniform("u_Palette[0]"), 4, recipe->second.palette.data());
        }
        glActiveTexture(GL_TEXTURE0);
        glUniform1i(uniform("u_Pose"), 0);
        for (size_t i = 0; i < models.size(); ++i)
        {
            const auto& model = models[i];
            const auto& pose = *poses[i];
            if (model->uploadedRevision != pose.revision)
            {
                glBindBuffer(GL_TEXTURE_BUFFER, model->poseBuffer);
                // The same mesh can draw several residents in a frame. Give each upload
                // fresh storage so the CPU need not wait for the previous draw to read it.
                glBufferData(GL_TEXTURE_BUFFER,
                             pose.matrices.size() * sizeof(Art::Matrix),
                             pose.matrices.data(),
                             GL_STREAM_DRAW);
                model->uploadedRevision = pose.revision;
                state.poseBytes += pose.matrices.size() * sizeof(Art::Matrix);
            }
            glBindTexture(GL_TEXTURE_BUFFER, model->poseTexture);
            glBindVertexArray(model->vao);
            // Resolve the nearest surface first so faded closed meshes do not accumulate alpha.
            if (opacity < 0.99f && request.fadeOccluder && !topDown)
            {
                glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
                RenderProfiler::DrawArrays(
                    GL_TRIANGLES, 0, static_cast<GLsizei>(model->asset.vertices.size()));
                glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
                glDepthFunc(GL_EQUAL);
                ++state.draws;
                ++state.fadeDepthDraws;
            }
            RenderProfiler::DrawArrays(
                GL_TRIANGLES, 0, static_cast<GLsizei>(model->asset.vertices.size()));
            if (request.fadeOccluder && !topDown)
            {
                glDepthFunc(GL_LESS);
            }
            ++state.draws;
            if (request.asset.rfind("ENV_", 0) == 0)
            {
                ++state.environmentDraws;
            }
        }
        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_BUFFER, 0);
        return true;
    }
    catch (const std::exception& error)
    {
        state.failures.insert(request.asset);
        std::cerr << "[Art] " << request.asset << ": " << error.what() << "; procedural fallback\n";
        RenderProfiler::Event("art_failure id=" + request.asset + " reason=" + error.what());
        return false;
    }
}
