#pragma once
#include "Actor.h"
#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <typeindex>
#include <utility>

class SceneGraph
{
public:

    SceneGraph();
    SceneGraph(const SceneGraph&) = delete;
    SceneGraph& operator=(const SceneGraph&) = delete;

    ActorId Root() const
    {
        return 1;
    }

    template <class T, class... Args> T& Spawn(ActorId parentId, Args&&... args)
    {
        static_assert(std::is_base_of<Actor, T>::value, "Scene nodes must derive from Actor");
        Actor* parent = Get(parentId);
        if (!parent)
        {
            throw std::invalid_argument("Actor parent is missing or destroyed");
        }
        auto node = std::make_unique<T>(std::forward<Args>(args)...);
        T& result = *node;
        result.m_Id = m_NextId++;
        result.m_Parent = parent;
        result.m_Scene = this;
        m_Actors.emplace(result.Id(), std::move(node));
        parent->m_Children.push_back(result.Id());
        if (result.m_CollisionHalfSize.x > 0.0)
        {
            InvalidateCollision();
        }
        for (auto& entry : m_Queries)
        {
            if (entry.second.matches(&result))
            {
                entry.second.actors.push_back(&result);
            }
        }
        return result;
    }

    template <class T = Actor> T* Get(ActorId id) const
    {
        const auto found = m_Actors.find(id);
        if (found == m_Actors.end() || !found->second->IsAlive())
        {
            return nullptr;
        }
        return dynamic_cast<T*>(found->second.get());
    }

    template <class T> std::vector<T*> FindAll() const
    {
        std::vector<T*> result;
        const std::type_index key(typeid(T));
        auto found = m_Queries.find(key);
        if (found == m_Queries.end())
        {
            TypeQuery query;
            query.matches = [](Actor* actor)
            {
                return dynamic_cast<T*>(actor) != nullptr;
            };
            for (const auto& entry : m_Actors)
            {
                if (query.matches(entry.second.get()))
                {
                    query.actors.push_back(entry.second.get());
                }
            }
            found = m_Queries.emplace(key, std::move(query)).first;
        }
        result.reserve(found->second.actors.size());
        for (Actor* actor : found->second.actors)
        {
            if (actor->IsActive())
            {
                result.push_back(static_cast<T*>(actor));
            }
        }
        return result;
    }

    template <class T> size_t Count() const
    {
        return FindAll<T>().size();
    }

    bool Reparent(ActorId child, ActorId parent, bool keepWorldPosition = true);
    void Destroy(ActorId id);
    void ClearChildren(ActorId parent);
    void CollectDestroyed();
    void Update(float dt);
    bool IsBlocked(double x, double y) const;
    void Draw(Renderer& renderer,
              RenderLayer layer,
              const std::function<bool(const Actor&)>& visible = {},
              const std::function<void(const Actor&, size_t)>& afterDraw = {});

private:

    friend class Actor;

    void InvalidateCollision()
    {
        m_CollisionDirty = true;
    }

    mutable bool m_CollisionDirty = true;
    mutable std::map<std::pair<std::int64_t, std::int64_t>, std::vector<Actor*>> m_CollisionCells;

    struct TypeQuery
    {
        std::function<bool(Actor*)> matches;
        std::vector<Actor*> actors;
    };

    mutable std::map<std::type_index, TypeQuery> m_Queries;
    void CollectChildren(Actor& parent);
    void EraseSubtree(ActorId id);
    std::map<ActorId, std::unique_ptr<Actor>> m_Actors;
    ActorId m_NextId = 2;
    bool m_Traversing = false;
};
