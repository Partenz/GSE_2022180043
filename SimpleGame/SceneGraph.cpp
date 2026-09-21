#include "stdafx.h"
#include "SceneGraph.h"
#include "Renderer.h"
#include <algorithm>
#include <cmath>
#include <tuple>

namespace
{
    class TraversalScope
    {
    public:

        explicit TraversalScope(bool& traversing) : m_Traversing(traversing)
        {
            if (m_Traversing)
            {
                throw std::logic_error("Scene traversal cannot be nested");
            }
            m_Traversing = true;
        }

        ~TraversalScope()
        {
            m_Traversing = false;
        }

    private:

        bool& m_Traversing;
    };
} // namespace

SceneGraph::SceneGraph()
{
    auto root = std::make_unique<Actor>();
    root->m_Id = Root();
    root->m_Scene = this;
    m_Actors.emplace(Root(), std::move(root));
}

bool SceneGraph::Reparent(ActorId childId, ActorId parentId, bool keepWorldPosition)
{
    Actor* child = Get(childId);
    Actor* parent = Get(parentId);
    if (!child || !parent || childId == Root() || m_Traversing)
    {
        return false;
    }
    for (const Actor* node = parent; node; node = node->Parent())
    {
        if (node == child)
        {
            return false;
        }
    }
    const Position2D position = child->WorldPosition();
    auto& siblings = child->m_Parent->m_Children;
    siblings.erase(std::remove(siblings.begin(), siblings.end(), childId), siblings.end());
    parent->m_Children.push_back(childId);
    child->m_Parent = parent;
    InvalidateCollision();
    if (keepWorldPosition)
    {
        child->SetWorldPosition(position.x, position.y);
    }
    return true;
}

void SceneGraph::Destroy(ActorId id)
{
    if (id != Root())
    {
        if (Actor* actor = Get(id))
        {
            actor->Destroy();
        }
    }
}

void SceneGraph::ClearChildren(ActorId parentId)
{
    if (Actor* parent = Get(parentId))
    {
        for (ActorId child : parent->Children())
        {
            Destroy(child);
        }
    }
}

void SceneGraph::EraseSubtree(ActorId id)
{
    const auto found = m_Actors.find(id);
    if (found == m_Actors.end())
    {
        return;
    }
    for (ActorId child : found->second->Children())
    {
        EraseSubtree(child);
    }
    for (auto& entry : m_Queries)
    {
        auto& actors = entry.second.actors;
        actors.erase(std::remove(actors.begin(), actors.end(), found->second.get()), actors.end());
    }
    m_Actors.erase(found);
    InvalidateCollision();
}

bool SceneGraph::IsBlocked(double x, double y) const
{
    if (m_CollisionDirty)
    {
        m_CollisionCells.clear();
        for (const auto& entry : m_Actors)
        {
            Actor* actor = entry.second.get();
            const Position2D half = actor->m_CollisionHalfSize;
            if (!actor->IsActive() || half.x <= 0.0 || half.y <= 0.0)
            {
                continue;
            }
            const Position2D position = actor->WorldPosition();
            const auto minX = static_cast<std::int64_t>(std::floor(position.x - half.x));
            const auto maxX = static_cast<std::int64_t>(std::floor(position.x + half.x));
            const auto minY = static_cast<std::int64_t>(std::floor(position.y - half.y));
            const auto maxY = static_cast<std::int64_t>(std::floor(position.y + half.y));
            for (auto cy = minY; cy <= maxY; ++cy)
            {
                for (auto cx = minX; cx <= maxX; ++cx)
                {
                    m_CollisionCells[{cx, cy}].push_back(actor);
                }
            }
        }
        m_CollisionDirty = false;
    }
    const auto found = m_CollisionCells.find(
        {static_cast<std::int64_t>(std::floor(x)), static_cast<std::int64_t>(std::floor(y))});
    if (found == m_CollisionCells.end())
    {
        return false;
    }
    for (const Actor* actor : found->second)
    {
        if (actor->BlocksPoint(x, y))
        {
            return true;
        }
    }
    return false;
}

void SceneGraph::CollectChildren(Actor& parent)
{
    auto& children = parent.m_Children;
    for (auto it = children.begin(); it != children.end();)
    {
        Actor& child = *m_Actors.at(*it);
        if (child.m_Destroyed)
        {
            EraseSubtree(*it);
            it = children.erase(it);
        }
        else
        {
            CollectChildren(child);
            ++it;
        }
    }
}

void SceneGraph::CollectDestroyed()
{
    if (!m_Traversing)
    {
        CollectChildren(*m_Actors.at(Root()));
    }
}

void SceneGraph::Update(float dt)
{
    CollectDestroyed();
    auto snapshot = FindAll<Actor>();
    snapshot.erase(std::remove_if(snapshot.begin(),
                                  snapshot.end(),
                                  [](const Actor* actor)
                                  {
                                      return !actor->tickEnabled;
                                  }),
                   snapshot.end());
    std::stable_sort(snapshot.begin(),
                     snapshot.end(),
                     [](const Actor* a, const Actor* b)
                     {
                         return a->updateOrder < b->updateOrder;
                     });
    {
        TraversalScope traversal(m_Traversing);
        for (Actor* actor : snapshot)
        {
            if (actor->IsActive() && actor->tickEnabled)
            {
                actor->Update(dt);
            }
        }
    }
    CollectDestroyed();
}

void SceneGraph::Draw(Renderer& renderer,
                      RenderLayer layer,
                      const std::function<bool(const Actor&)>& visible,
                      const std::function<void(const Actor&, size_t)>& afterDraw)
{
    std::vector<Actor*> queue;
    for (Actor* actor : FindAll<Actor>())
    {
        if (actor->drawable && actor->layer == layer && actor->IsVisible() &&
            (!visible || visible(*actor)))
        {
            queue.push_back(actor);
        }
    }
    std::stable_sort(
        queue.begin(),
        queue.end(),
        [](const Actor* a, const Actor* b)
        {
            return std::make_tuple(a->X() + a->Y() + a->depthOffset, a->drawOrder, a->Id()) <
                   std::make_tuple(b->X() + b->Y() + b->depthOffset, b->drawOrder, b->Id());
        });
    {
        TraversalScope traversal(m_Traversing);
        for (Actor* actor : queue)
        {
            if (!actor->IsVisible())
            {
                continue;
            }
            const size_t mark = renderer.GeometryMark();
            actor->Draw(renderer);
            if (afterDraw)
            {
                afterDraw(*actor, mark);
            }
        }
    }
    CollectDestroyed();
}
