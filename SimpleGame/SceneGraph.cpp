#include "stdafx.h"
#include "SceneGraph.h"
#include "Renderer.h"
#include <algorithm>
#include <cmath>
#include <tuple>
#include <queue>

namespace
{
    void SortGroundFootprints(std::vector<Actor*>& actors)
    {
        struct Bounds
        {
            double minX;
            double maxX;
            double minY;
            double maxY;
        };

        std::vector<Bounds> bounds;
        std::vector<size_t> structures;
        for (size_t i = 0; i < actors.size(); ++i)
        {
            const Position2D p = actors[i]->WorldPosition();
            const Position2D half = actors[i]->drawHalfSize;
            bounds.push_back({p.x - half.x, p.x + half.x, p.y - half.y, p.y + half.y});
            if (half.x > 0 || half.y > 0)
            {
                structures.push_back(i);
            }
        }
        if (structures.empty())
        {
            return;
        }

        std::vector<std::vector<size_t>> successors(actors.size());
        std::vector<size_t> predecessors(actors.size(), 0);
        for (size_t i : structures)
        {
            for (size_t j = 0; j < actors.size(); ++j)
            {
                // Only compare pairs involving a footprint; process structure pairs once.
                if (i == j ||
                    (j < i && (actors[j]->drawHalfSize.x > 0 || actors[j]->drawHalfSize.y > 0)))
                {
                    continue;
                }
                const Bounds& a = bounds[i];
                const Bounds& b = bounds[j];
                // Screen X is proportional to world X-Y. Disjoint silhouettes cannot overlap.
                constexpr double epsilon = 0.00001;
                if (a.maxX - a.minY <= b.minX - b.maxY + epsilon ||
                    b.maxX - b.minY <= a.minX - a.maxY + epsilon)
                {
                    continue;
                }
                const bool aBehind = a.maxX <= b.minX + epsilon || a.maxY <= b.minY + epsilon;
                const bool bBehind = b.maxX <= a.minX + epsilon || b.maxY <= a.minY + epsilon;
                if (aBehind == bBehind)
                {
                    // Intersecting footprints retain the original painter priority.
                    continue;
                }
                const size_t back = aBehind ? i : j;
                const size_t front = aBehind ? j : i;
                successors[back].push_back(front);
                ++predecessors[front];
            }
        }

        // Topological ordering cannot be expressed as a stable_sort comparator:
        // footprint separation is a partial order, not a strict weak order.
        std::priority_queue<size_t, std::vector<size_t>, std::greater<size_t>> ready;
        std::vector<bool> emitted(actors.size(), false);
        for (size_t i = 0; i < actors.size(); ++i)
        {
            if (predecessors[i] == 0)
            {
                ready.push(i);
            }
        }
        std::vector<Actor*> ordered;
        ordered.reserve(actors.size());
        while (ordered.size() < actors.size())
        {
            if (ready.empty())
            {
                // Interlocking shapes can form a cycle. Break it deterministically at
                // the original painter priority; never drop an actor from rendering.
                size_t next = 0;
                while (emitted[next])
                {
                    ++next;
                }
                ready.push(next);
            }
            const size_t index = ready.top();
            ready.pop();
            if (emitted[index])
            {
                continue;
            }
            emitted[index] = true;
            ordered.push_back(actors[index]);
            for (size_t front : successors[index])
            {
                if (--predecessors[front] == 0 && !emitted[front])
                {
                    ready.push(front);
                }
            }
        }
        actors.swap(ordered);
    }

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
    if (layer == RenderLayer::World)
    {
        SortGroundFootprints(queue);
    }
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
