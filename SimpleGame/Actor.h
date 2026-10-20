#pragma once
#include <cstdint>
#include <string>
#include <vector>

class Renderer;
class SceneGraph;
using ActorId = std::uint64_t;

struct Position2D
{
    double x = 0.0;
    double y = 0.0;
};

enum class RenderLayer
{
    Terrain,
    GroundEffects,
    World,
    UI
};

// SceneGraph owns actors. Local translation, visibility and activity inherit
// through the parent chain; gameplay always moves through world-space accessors.
class Actor
{
public:

    virtual ~Actor() = default;
    Actor() = default;
    Actor(const Actor&) = delete;
    Actor& operator=(const Actor&) = delete;

    ActorId Id() const
    {
        return m_Id;
    }

    Position2D LocalPosition() const
    {
        return m_Local;
    }

    Position2D WorldPosition() const;

    double X() const
    {
        return WorldPosition().x;
    }

    double Y() const
    {
        return WorldPosition().y;
    }

    void SetLocalPosition(double x, double y);
    void SetWorldPosition(double x, double y);
    void Translate(double x, double y);

    const Actor* Parent() const
    {
        return m_Parent;
    }

    const std::vector<ActorId>& Children() const
    {
        return m_Children;
    }

    bool IsAlive() const;
    bool IsActive() const;
    bool IsVisible() const;
    void SetActive(bool value);

    void SetVisible(bool value)
    {
        m_Visible = value;
    }

    void Destroy();
    void SetCollisionBox(double halfWidth, double halfHeight);
    void SetCollisionCircle(double radius);
    bool BlocksPoint(double x, double y) const;

    virtual void Update(float dt)
    {
    }

    virtual void Draw(Renderer& renderer) const
    {
    }

    virtual bool CanInteract() const
    {
        return false;
    }

    virtual void Interact()
    {
    }

    virtual std::wstring InteractionLabel() const
    {
        return L"E / 대화";
    }

    virtual Position2D InteractionPosition() const
    {
        return WorldPosition();
    }

    virtual float InteractionHeight() const
    {
        return 60.0f;
    }

    bool drawable = false;
    bool tickEnabled = false;
    bool occludesPlayer = false;
    RenderLayer layer = RenderLayer::World;
    int updateOrder = 0;
    int drawOrder = 0;
    double depthOffset = 0.0;
    // Ground footprint for isometric occlusion; independent of collision and sprite height.
    Position2D drawHalfSize;

private:

    friend class SceneGraph;
    void InvalidateCollision();
    SceneGraph* m_Scene = nullptr;
    Position2D m_CollisionHalfSize;
    bool m_CollisionCircle = false;
    ActorId m_Id = 0;
    Actor* m_Parent = nullptr;
    Position2D m_Local;
    std::vector<ActorId> m_Children;
    bool m_Active = true;
    bool m_Visible = true;
    bool m_Destroyed = false;
};
