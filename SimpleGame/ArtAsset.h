#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace Art
{
    using Vector = std::array<float, 4>;
    using Matrix = std::array<float, 16>;
    Matrix Identity();
    Matrix Multiply(const Matrix& a, const Matrix& b);
    Matrix Transform(const Vector& translation, const Vector& rotation, const Vector& scale);
    Vector Slerp(Vector a, Vector b, float t);

    struct AnimationPlayer
    {
        std::string clip = "Idle";
        float time = 0;
        float speed = 1;
        bool loop = true;
        bool paused = false;
        void Play(const std::string& name, bool repeat = true);
        void Update(float dt);
    };

    struct Node
    {
        std::string name;
        int parent = -1;
        Vector translation{0, 0, 0, 0};
        Vector rotation{0, 0, 0, 1};
        Vector scale{1, 1, 1, 0};
        Matrix matrix{};
        bool hasMatrix = false;
    };

    struct Skin
    {
        std::vector<int> joints;
        std::vector<Matrix> inverseBind;
        size_t paletteOffset = 0;
    };

    enum class Property
    {
        Translation,
        Rotation,
        Scale
    };
    enum class Interpolation
    {
        Linear,
        Step,
        Cubic
    };

    struct Track
    {
        std::string nodeName;
        Property property;
        Interpolation interpolation;
        std::vector<float> times;
        std::vector<Vector> values;
        Vector Sample(float time) const;
    };

    struct Clip
    {
        std::string name;
        float start = 0;
        float end = 0;
        std::vector<Track> tracks;
    };

    struct Vertex
    {
        float position[3]{};
        float normal[3]{};
        float color[4]{1, 1, 1, 1};
        float emission[3]{};
        std::uint32_t joints[4]{};
        float weights[4]{1, 0, 0, 0};
        int paletteRole = -1;
    };

    // Immutable CPU asset data. Matrices in a pose are separate per playing actor.
    class Asset
    {
    public:

        void Load(const std::filesystem::path& path);
        const Clip* FindClip(const std::string& name) const;
        void Evaluate(const AnimationPlayer& player,
                      std::vector<Matrix>& matrices,
                      const Asset* animationSource = nullptr) const;
        std::vector<Vertex> vertices;
        std::vector<Node> nodes;
        std::vector<Skin> skins;
        std::vector<Clip> clips;
        std::vector<int> hierarchy;
        std::map<std::string, size_t> nodeNames;
        size_t matrixCount = 0;
        Vector minimum{};
        Vector maximum{};
    };
} // namespace Art
