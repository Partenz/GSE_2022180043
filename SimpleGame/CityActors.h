#pragma once
#include "WorldActor.h"

enum class CityStructureKind
{
    Square,
    Wall,
    Tower,
    Keep,
    Sign
};

class CityStructureActor : public WorldActor
{
public:

    CityStructureActor(World& world,
                       double x,
                       double y,
                       double width,
                       double depth,
                       float height,
                       CityStructureKind kind);
    void Draw(Renderer& renderer) const override;
    bool CanInteract() const override;
    void Interact() override;
    std::wstring InteractionLabel() const override;

private:

    double m_Width;
    double m_Depth;
    float m_Height;
    CityStructureKind m_Kind;
    bool m_CrenellationsAlongX;
    friend class World;
};
