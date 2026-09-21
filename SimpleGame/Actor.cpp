#include "stdafx.h"
#include "Actor.h"
#include "SceneGraph.h"
#include <algorithm>
#include <cmath>

Position2D Actor::WorldPosition() const
{
    Position2D result = m_Local;
    for (const Actor* parent = m_Parent; parent; parent = parent->m_Parent)
    {
        result.x += parent->m_Local.x;
        result.y += parent->m_Local.y;
    }
    return result;
}

void Actor::SetWorldPosition(double x, double y)
{
    const Position2D parent = m_Parent ? m_Parent->WorldPosition() : Position2D{};
    SetLocalPosition(x - parent.x, y - parent.y);
}

void Actor::Translate(double x, double y)
{
    SetLocalPosition(m_Local.x + x, m_Local.y + y);
}

bool Actor::IsAlive() const
{
    for (const Actor* node = this; node; node = node->m_Parent)
    {
        if (node->m_Destroyed)
        {
            return false;
        }
    }
    return true;
}

bool Actor::IsActive() const
{
    for (const Actor* node = this; node; node = node->m_Parent)
    {
        if (node->m_Destroyed || !node->m_Active)
        {
            return false;
        }
    }
    return true;
}

bool Actor::IsVisible() const
{
    for (const Actor* node = this; node; node = node->m_Parent)
    {
        if (node->m_Destroyed || !node->m_Active || !node->m_Visible)
        {
            return false;
        }
    }
    return true;
}

void Actor::Destroy()
{
    // The graph root has no parent and must outlive every other node.
    if (m_Parent)
    {
        m_Destroyed = true;
        InvalidateCollision();
    }
}

void Actor::SetLocalPosition(double x, double y)
{
    if (m_Local.x == x && m_Local.y == y)
    {
        return;
    }
    m_Local = {x, y};
    if (m_CollisionHalfSize.x > 0.0 || !m_Children.empty())
    {
        InvalidateCollision();
    }
}

void Actor::SetActive(bool value)
{
    if (m_Active != value)
    {
        m_Active = value;
        InvalidateCollision();
    }
}

void Actor::InvalidateCollision()
{
    if (m_Scene)
    {
        m_Scene->InvalidateCollision();
    }
}

void Actor::SetCollisionBox(double halfWidth, double halfHeight)
{
    m_CollisionHalfSize = {(std::max)(0.0, halfWidth), (std::max)(0.0, halfHeight)};
    m_CollisionCircle = false;
    InvalidateCollision();
}

void Actor::SetCollisionCircle(double radius)
{
    SetCollisionBox(radius, radius);
    m_CollisionCircle = true;
}

bool Actor::BlocksPoint(double x, double y) const
{
    if (!IsActive() || m_CollisionHalfSize.x <= 0.0 || m_CollisionHalfSize.y <= 0.0)
    {
        return false;
    }
    const Position2D position = WorldPosition();
    const double dx = x - position.x;
    const double dy = y - position.y;
    if (m_CollisionCircle)
    {
        return dx * dx + dy * dy < m_CollisionHalfSize.x * m_CollisionHalfSize.x;
    }
    return std::abs(dx) < m_CollisionHalfSize.x && std::abs(dy) < m_CollisionHalfSize.y;
}
