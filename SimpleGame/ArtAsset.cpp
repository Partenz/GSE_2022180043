#include "stdafx.h"
#include "ArtAsset.h"
#define CGLTF_IMPLEMENTATION
#ifdef _MSC_VER
// Upstream includes an unused narrow-file fallback; this loader supplies GLB memory.
#pragma warning(push)
#pragma warning(disable : 4996)
#endif
#include "Dependencies/cgltf.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif
#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>

namespace
{
    void Require(bool condition, const char* message)
    {
        if (!condition)
        {
            throw std::runtime_error(message);
        }
    }

    std::vector<float> Floats(const cgltf_accessor* accessor, size_t components)
    {
        Require(accessor && cgltf_num_components(accessor->type) == components &&
                    accessor->count <= 1000000,
                "Invalid or oversized accessor");
        std::vector<float> values(accessor->count * components);
        Require(cgltf_accessor_unpack_floats(accessor, values.data(), values.size()) ==
                    values.size(),
                "Cannot decode accessor");
        for (float value : values)
        {
            Require(std::isfinite(value), "Non-finite accessor");
        }
        return values;
    }

    const cgltf_accessor* Attribute(const cgltf_primitive& primitive,
                                    cgltf_attribute_type type,
                                    int set = 0)
    {
        for (size_t i = 0; i < primitive.attributes_count; ++i)
        {
            if (primitive.attributes[i].type == type && primitive.attributes[i].index == set)
            {
                return primitive.attributes[i].data;
            }
        }
        return nullptr;
    }
} // namespace

namespace Art
{
    void Asset::Load(const std::filesystem::path& path)
    {
        // std::filesystem uses the native Windows Unicode path. cgltf receives memory,
        // never a narrow fopen path containing the Korean workspace directory.
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        const auto size = file ? file.tellg() : std::streampos(-1);
        Require(size >= 20 && size <= 256 * 1024 * 1024, "Unreadable/oversized GLB");
        std::vector<char> bytes(static_cast<size_t>(size));
        file.seekg(0);
        Require(static_cast<bool>(file.read(bytes.data(), bytes.size())), "Truncated GLB");
        cgltf_options options{};
        options.type = cgltf_file_type_glb;
        cgltf_data* parsed = nullptr;
        Require(cgltf_parse(&options, bytes.data(), bytes.size(), &parsed) == cgltf_result_success,
                "Invalid GLB document");
        std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(parsed, cgltf_free);
        Require(data->buffers_count == 1 && data->buffers[0].uri == nullptr,
                "Only self-contained GLB buffers are supported");
        Require(data->extensions_required_count == 0,
                "Required compressed/extended GLB features are unsupported");
        Require(data->textures_count == 0, "Textured GLB needs a future texture/material backend");
        Require(cgltf_load_buffers(&options, data.get(), nullptr) == cgltf_result_success,
                "GLB buffer load failed");
        Require(cgltf_validate(data.get()) == cgltf_result_success, "GLB validation failed");
        Require(data->nodes_count > 0 && data->nodes_count <= 4096 && data->skins_count <= 256 &&
                    data->animations_count <= 512,
                "GLB scene limit exceeded");
        vertices.clear();
        nodes.clear();
        skins.clear();
        clips.clear();
        hierarchy.clear();
        nodeNames.clear();
        nodes.resize(data->nodes_count);
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            const cgltf_node& input = data->nodes[i];
            Node& node = nodes[i];
            node.name = input.name ? input.name : "#node_" + std::to_string(i);
            Require(nodeNames.emplace(node.name, i).second,
                    "Duplicate node name is ambiguous for animation retargeting");
            node.parent =
                input.parent ? static_cast<int>(cgltf_node_index(data.get(), input.parent)) : -1;
            std::copy_n(input.translation, 3, node.translation.begin());
            std::copy_n(input.rotation, 4, node.rotation.begin());
            std::copy_n(input.scale, 3, node.scale.begin());
            node.hasMatrix = input.has_matrix != 0;
            std::copy_n(input.matrix, 16, node.matrix.begin());
            for (float value : node.translation)
            {
                Require(std::isfinite(value), "Invalid node translation");
            }
            for (float value : node.rotation)
            {
                Require(std::isfinite(value), "Invalid node rotation");
            }
            for (float value : node.scale)
            {
                Require(std::isfinite(value), "Invalid node scale");
            }
            if (node.hasMatrix)
            {
                for (float value : node.matrix)
                {
                    Require(std::isfinite(value), "Invalid node matrix");
                }
            }
        }
        std::vector<int> visited(nodes.size());
        std::function<void(int, int)> visit = [&](int index, int depth)
        {
            Require(index >= 0 && static_cast<size_t>(index) < nodes.size() && depth <= 256,
                    "Invalid node ancestry");
            if (visited[index] == 2)
            {
                return;
            }
            Require(visited[index] == 0, "Cyclic node ancestry");
            visited[index] = 1;
            if (nodes[index].parent >= 0)
            {
                visit(nodes[index].parent, depth + 1);
            }
            visited[index] = 2;
            hierarchy.push_back(index);
        };
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            visit(static_cast<int>(i), 0);
        }
        matrixCount = nodes.size();
        for (size_t i = 0; i < data->skins_count; ++i)
        {
            const cgltf_skin& input = data->skins[i];
            Require(input.joints_count > 0 && input.joints_count <= 1024,
                    "Invalid skin joint count");
            Skin skin;
            skin.paletteOffset = matrixCount;
            matrixCount += input.joints_count;
            Require(matrixCount <= 8192, "Skin matrix palette limit exceeded");
            std::vector<float> inverse;
            if (input.inverse_bind_matrices)
            {
                Require(input.inverse_bind_matrices->count == input.joints_count,
                        "Inverse-bind count mismatch");
                inverse = Floats(input.inverse_bind_matrices, 16);
            }
            for (size_t j = 0; j < input.joints_count; ++j)
            {
                skin.joints.push_back(
                    static_cast<int>(cgltf_node_index(data.get(), input.joints[j])));
                Matrix bind = Identity();
                if (!inverse.empty())
                {
                    std::copy_n(inverse.begin() + j * 16, 16, bind.begin());
                }
                skin.inverseBind.push_back(bind);
            }
            skins.push_back(std::move(skin));
        }
        // Honour the active glTF scene instead of drawing every library/hidden scene.
        std::vector<bool> active(nodes.size(), data->scenes_count == 0);
        const cgltf_scene* scene =
            data->scene ? data->scene : (data->scenes_count ? &data->scenes[0] : nullptr);
        std::function<void(cgltf_node*)> activate = [&](cgltf_node* node)
        {
            const size_t index = cgltf_node_index(data.get(), node);
            if (active[index])
            {
                return;
            }
            active[index] = true;
            for (size_t i = 0; i < node->children_count; ++i)
            {
                activate(node->children[i]);
            }
        };
        if (scene)
        {
            for (size_t i = 0; i < scene->nodes_count; ++i)
            {
                activate(scene->nodes[i]);
            }
        }
        for (size_t n = 0; n < nodes.size(); ++n)
        {
            const cgltf_node& node = data->nodes[n];
            if (!active[n] || !node.mesh)
            {
                continue;
            }
            const Skin* skin =
                node.skin ? &skins[static_cast<size_t>(node.skin - data->skins)] : nullptr;
            for (size_t p = 0; p < node.mesh->primitives_count; ++p)
            {
                const cgltf_primitive& primitive = node.mesh->primitives[p];
                Require(primitive.type == cgltf_primitive_type_triangles &&
                            !primitive.has_draco_mesh_compression && primitive.targets_count == 0,
                        "Only triangle meshes without compression/morph targets are supported");
                const cgltf_accessor* positions =
                    Attribute(primitive, cgltf_attribute_type_position);
                const cgltf_accessor* normals = Attribute(primitive, cgltf_attribute_type_normal);
                Require(positions && normals && positions->count == normals->count,
                        "Position/normal accessor mismatch");
                const auto xyz = Floats(positions, 3);
                const auto normal = Floats(normals, 3);
                const auto* joints = Attribute(primitive, cgltf_attribute_type_joints);
                const auto* weights = Attribute(primitive, cgltf_attribute_type_weights);
                Require(!Attribute(primitive, cgltf_attribute_type_joints, 1) &&
                            !Attribute(primitive, cgltf_attribute_type_weights, 1),
                        "More than four skin influences are unsupported");
                Require(!skin || (joints && weights && joints->count == positions->count &&
                                  weights->count == positions->count),
                        "Skin influences missing");
                const auto jointData = skin ? Floats(joints, 4) : std::vector<float>{};
                const auto weightData = skin ? Floats(weights, 4) : std::vector<float>{};
                const auto* colors = Attribute(primitive, cgltf_attribute_type_color);
                const size_t colorComponents = colors ? cgltf_num_components(colors->type) : 0;
                Require(!colors || (colors->count == positions->count &&
                                    (colorComponents == 3 || colorComponents == 4)),
                        "Invalid vertex colors");
                const auto colorData =
                    colors ? Floats(colors, colorComponents) : std::vector<float>{};
                const cgltf_material* material = primitive.material;
                if (material)
                {
                    Require(!material->pbr_metallic_roughness.base_color_texture.texture &&
                                !material->normal_texture.texture &&
                                !material->emissive_texture.texture &&
                                material->alpha_mode == cgltf_alpha_mode_opaque,
                            "Texture/transparent materials require a future material backend");
                }
                int role = -1;
                float environmentEmission = 0;
                if (material && material->name)
                {
                    const std::string name = material->name;
                    // The authored environment uses flat colors for lamp glass and embers.
                    // Supply radiance once at load; existing HDR/Bloom handles the glow.
                    if (node.mesh->name && std::string(node.mesh->name).rfind("ENV_", 0) == 0 &&
                        material->emissive_factor[0] == 0 && material->emissive_factor[1] == 0 &&
                        material->emissive_factor[2] == 0)
                    {
                        environmentEmission = name == "LP_ember"   ? 4.0f
                                              : name == "LP_glass" ? 2.0f
                                                                   : 0;
                    }
                    const char* names[] = {"LP_skin", "LP_hair", "LP_cloth", "LP_trim"};
                    for (int i = 0; i < 4; ++i)
                    {
                        if (name == names[i])
                        {
                            role = i;
                        }
                    }
                }
                const size_t count =
                    primitive.indices ? primitive.indices->count : positions->count;
                Require(count % 3 == 0 && vertices.size() + count <= 2000000,
                        "Invalid/oversized triangle indices");
                Require(!primitive.indices || !primitive.indices->is_sparse,
                        "Sparse indices unsupported");
                for (size_t i = 0; i < count; ++i)
                {
                    const size_t v =
                        primitive.indices ? cgltf_accessor_read_index(primitive.indices, i) : i;
                    Require(v < positions->count, "Triangle index out of bounds");
                    Vertex output;
                    std::copy_n(xyz.begin() + v * 3, 3, output.position);
                    std::copy_n(normal.begin() + v * 3, 3, output.normal);
                    output.paletteRole = role;
                    for (int c = 0; c < 4; ++c)
                    {
                        const float base =
                            material ? material->pbr_metallic_roughness.base_color_factor[c] : 1;
                        output.color[c] = base * (colors && static_cast<size_t>(c) < colorComponents
                                                      ? colorData[v * colorComponents + c]
                                                      : 1);
                    }
                    for (int c = 0; c < 3; ++c)
                    {
                        output.emission[c] =
                            material ? material->emissive_factor[c] *
                                           (material->has_emissive_strength
                                                ? material->emissive_strength.emissive_strength
                                                : 1)
                                     : 0;
                        output.emission[c] += output.color[c] * environmentEmission;
                    }
                    output.joints[0] = static_cast<std::uint32_t>(n);
                    if (skin)
                    {
                        float sum = 0;
                        for (int c = 0; c < 4; ++c)
                        {
                            const float joint = jointData[v * 4 + c];
                            Require(joint >= 0 && joint < skin->joints.size() &&
                                        std::floor(joint) == joint,
                                    "Invalid joint index");
                            Require(weightData[v * 4 + c] >= 0, "Negative joint weight");
                            output.joints[c] = static_cast<std::uint32_t>(
                                skin->paletteOffset + static_cast<size_t>(joint));
                            output.weights[c] = weightData[v * 4 + c];
                            sum += output.weights[c];
                        }
                        Require(std::isfinite(sum) && sum > 1e-8f,
                                "Unweighted or invalid skinned vertex");
                        for (float& weight : output.weights)
                        {
                            weight /= sum;
                        }
                    }
                    vertices.push_back(output);
                }
            }
        }
        Require(!vertices.empty(), "Active scene contains no renderable mesh");
        for (size_t a = 0; a < data->animations_count; ++a)
        {
            const cgltf_animation& input = data->animations[a];
            Clip clip;
            clip.name = input.name ? input.name : "clip_" + std::to_string(a);
            clip.start = (std::numeric_limits<float>::max)();
            for (size_t c = 0; c < input.channels_count; ++c)
            {
                const cgltf_animation_channel& channel = input.channels[c];
                Require(channel.target_node && !channel.target_node->has_matrix &&
                            (channel.target_path == cgltf_animation_path_type_translation ||
                             channel.target_path == cgltf_animation_path_type_rotation ||
                             channel.target_path == cgltf_animation_path_type_scale),
                        "Unsupported animation target");
                Track track;
                track.nodeName = nodes[cgltf_node_index(data.get(), channel.target_node)].name;
                track.property = channel.target_path == cgltf_animation_path_type_rotation
                                     ? Property::Rotation
                                 : channel.target_path == cgltf_animation_path_type_translation
                                     ? Property::Translation
                                     : Property::Scale;
                const auto& sampler = *channel.sampler;
                track.interpolation =
                    sampler.interpolation == cgltf_interpolation_type_step ? Interpolation::Step
                    : sampler.interpolation == cgltf_interpolation_type_cubic_spline
                        ? Interpolation::Cubic
                        : Interpolation::Linear;
                track.times = Floats(sampler.input, 1);
                Require(!track.times.empty() && track.times.front() >= 0,
                        "Invalid animation time keys");
                for (size_t i = 1; i < track.times.size(); ++i)
                {
                    Require(track.times[i] > track.times[i - 1], "Non-increasing animation keys");
                }
                const size_t width = track.property == Property::Rotation ? 4 : 3;
                const auto values = Floats(sampler.output, width);
                Require(sampler.output->count ==
                            track.times.size() *
                                (track.interpolation == Interpolation::Cubic ? 3 : 1),
                        "Animation output/key mismatch");
                for (size_t i = 0; i < sampler.output->count; ++i)
                {
                    Vector value{};
                    std::copy_n(values.begin() + i * width, width, value.begin());
                    track.values.push_back(value);
                }
                clip.start = (std::min)(clip.start, track.times.front());
                clip.end = (std::max)(clip.end, track.times.back());
                clip.tracks.push_back(std::move(track));
            }
            if (!clip.tracks.empty())
            {
                clips.push_back(std::move(clip));
            }
        }
        // Bounds use bind transforms without re-centering: modular parts retain the shared foot origin.
        AnimationPlayer bind;
        bind.clip = "__bind_pose_only__";
        std::vector<Matrix> matrices;
        Asset rest;
        Evaluate(bind, matrices, &rest);
        minimum = {(std::numeric_limits<float>::max)(),
                   (std::numeric_limits<float>::max)(),
                   (std::numeric_limits<float>::max)(),
                   0};
        maximum = {-minimum[0], -minimum[1], -minimum[2], 0};
        for (const Vertex& v : vertices)
        {
            Vector position{};
            for (int j = 0; j < 4; ++j)
            {
                const Matrix& m = matrices[v.joints[j]];
                for (int c = 0; c < 3; ++c)
                {
                    position[c] += v.weights[j] * (m[c] * v.position[0] + m[4 + c] * v.position[1] +
                                                   m[8 + c] * v.position[2] + m[12 + c]);
                }
            }
            for (int c = 0; c < 3; ++c)
            {
                minimum[c] = (std::min)(minimum[c], position[c]);
                maximum[c] = (std::max)(maximum[c], position[c]);
            }
        }
    }
} // namespace Art
