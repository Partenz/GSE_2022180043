#include "stdafx.h"
#include "ArtAsset.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace Art
{
    Matrix Identity()
    {
        return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    }

    Matrix Multiply(const Matrix& a, const Matrix& b)
    {
        Matrix result{};
        for (int col = 0; col < 4; ++col)
        {
            for (int row = 0; row < 4; ++row)
            {
                for (int k = 0; k < 4; ++k)
                {
                    result[col * 4 + row] += a[k * 4 + row] * b[col * 4 + k];
                }
            }
        }
        return result;
    }

    static Vector Normalize(Vector q)
    {
        float length = 0;
        for (float v : q)
        {
            length += v * v;
        }
        if (length < 1e-12f)
        {
            return {0, 0, 0, 1};
        }
        for (float& v : q)
        {
            v /= std::sqrt(length);
        }
        return q;
    }

    Matrix Transform(const Vector& t, const Vector& rotation, const Vector& s)
    {
        const Vector q = Normalize(rotation);
        const float x = q[0];
        const float y = q[1];
        const float z = q[2];
        const float w = q[3];
        return {(1 - 2 * y * y - 2 * z * z) * s[0],
                (2 * x * y + 2 * z * w) * s[0],
                (2 * x * z - 2 * y * w) * s[0],
                0,
                (2 * x * y - 2 * z * w) * s[1],
                (1 - 2 * x * x - 2 * z * z) * s[1],
                (2 * y * z + 2 * x * w) * s[1],
                0,
                (2 * x * z + 2 * y * w) * s[2],
                (2 * y * z - 2 * x * w) * s[2],
                (1 - 2 * x * x - 2 * y * y) * s[2],
                0,
                t[0],
                t[1],
                t[2],
                1};
    }

    Vector Slerp(Vector a, Vector b, float t)
    {
        a = Normalize(a);
        b = Normalize(b);
        float dot = 0;
        for (int i = 0; i < 4; ++i)
        {
            dot += a[i] * b[i];
        }
        if (dot < 0)
        {
            for (float& v : b)
            {
                v = -v;
            }
            dot = -dot;
        }
        Vector result{};
        if (dot > 0.9995f)
        {
            for (int i = 0; i < 4; ++i)
            {
                result[i] = a[i] + (b[i] - a[i]) * t;
            }
            return Normalize(result);
        }
        const float angle = std::acos(std::clamp(dot, -1.0f, 1.0f));
        const float denominator = std::sin(angle);
        for (int i = 0; i < 4; ++i)
        {
            result[i] =
                (std::sin((1 - t) * angle) * a[i] + std::sin(t * angle) * b[i]) / denominator;
        }
        return Normalize(result);
    }

    void AnimationPlayer::Play(const std::string& name, bool repeat)
    {
        if (clip != name || loop != repeat)
        {
            clip = name;
            time = 0;
        }
        loop = repeat;
    }

    void AnimationPlayer::Update(float dt)
    {
        if (!paused && std::isfinite(dt) && dt > 0 && std::isfinite(speed))
        {
            time = (std::max)(0.0f, time + dt * speed);
        }
    }

    Vector Track::Sample(float time) const
    {
        const size_t count = times.size();
        const bool cubic = interpolation == Interpolation::Cubic;
        auto value = [&](size_t index)
        {
            return values[index * (cubic ? 3 : 1) + (cubic ? 1 : 0)];
        };
        if (count == 1 || time <= times.front())
        {
            return value(0);
        }
        if (time >= times.back())
        {
            return value(count - 1);
        }
        const size_t right =
            static_cast<size_t>(std::upper_bound(times.begin(), times.end(), time) - times.begin());
        const size_t left = right - 1;
        if (interpolation == Interpolation::Step)
        {
            return value(left);
        }
        const float delta = times[right] - times[left];
        const float t = (time - times[left]) / delta;
        const Vector a = value(left);
        const Vector b = value(right);
        if (!cubic && property == Property::Rotation)
        {
            return Slerp(a, b, t);
        }
        Vector result{};
        for (int i = 0; i < 4; ++i)
        {
            if (cubic)
            {
                result[i] = (2 * t * t * t - 3 * t * t + 1) * a[i] +
                            (t * t * t - 2 * t * t + t) * delta * values[left * 3 + 2][i] +
                            (-2 * t * t * t + 3 * t * t) * b[i] +
                            (t * t * t - t * t) * delta * values[right * 3][i];
            }
            else
            {
                result[i] = a[i] + (b[i] - a[i]) * t;
            }
        }
        return property == Property::Rotation ? Normalize(result) : result;
    }

    const Clip* Asset::FindClip(const std::string& name) const
    {
        for (const Clip& clip : clips)
        {
            const size_t split = clip.name.find("__");
            if (clip.name == name ||
                (split != std::string::npos && clip.name.substr(split + 2) == name))
            {
                return &clip;
            }
        }
        return nullptr;
    }

    void Asset::Evaluate(const AnimationPlayer& player,
                         std::vector<Matrix>& matrices,
                         const Asset* animationSource) const
    {
        const Asset& source = animationSource ? *animationSource : *this;
        const Clip* clip = source.FindClip(player.clip);
        if (!clip)
        {
            clip = source.FindClip("Idle");
        }
        // Per-pose TRS only; do not copy node names/children or mesh data each frame.
        std::vector<Vector> translations;
        std::vector<Vector> rotations;
        std::vector<Vector> scales;
        translations.reserve(nodes.size());
        rotations.reserve(nodes.size());
        scales.reserve(nodes.size());
        for (const Node& node : nodes)
        {
            translations.push_back(node.translation);
            rotations.push_back(node.rotation);
            scales.push_back(node.scale);
        }
        if (clip)
        {
            const float duration = clip->end - clip->start;
            const float elapsed = std::isfinite(player.time) ? (std::max)(0.0f, player.time) : 0;
            const float sample =
                clip->start + (player.loop && duration > 0 ? std::fmod(elapsed, duration)
                                                           : (std::min)(elapsed, duration));
            for (const Track& track : clip->tracks)
            {
                const auto found = nodeNames.find(track.nodeName);
                if (found == nodeNames.end())
                {
                    throw std::runtime_error("Animation skeleton mismatch: " + track.nodeName);
                }
                const size_t index = found->second;
                const Vector value = track.Sample(sample);
                if (track.property == Property::Translation)
                {
                    translations[index] = value;
                }
                else if (track.property == Property::Rotation)
                {
                    rotations[index] = value;
                }
                else
                {
                    scales[index] = value;
                }
            }
        }
        matrices.resize(matrixCount);
        for (int index : hierarchy)
        {
            const Node& node = nodes[index];
            const Matrix local =
                node.hasMatrix ? node.matrix
                               : Transform(translations[index], rotations[index], scales[index]);
            matrices[index] = node.parent < 0 ? local : Multiply(matrices[node.parent], local);
        }
        for (const Skin& skin : skins)
        {
            for (size_t i = 0; i < skin.joints.size(); ++i)
            {
                matrices[skin.paletteOffset + i] =
                    Multiply(matrices[skin.joints[i]], skin.inverseBind[i]);
            }
        }
    }
} // namespace Art
