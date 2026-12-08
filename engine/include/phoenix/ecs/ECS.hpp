#pragma once

#include "phoenix/core/Assert.hpp"
#include "phoenix/core/Types.hpp"

#include <memory>
#include <typeindex>
#include <unordered_map>
#include <utility>
#include <vector>

namespace phx {

// Entity is a generational id: index into the entity table + generation.
// A destroyed entity's generation is bumped, so stale ids compare unequal.
struct Entity {
    static constexpr u32 kInvalidIndex = ~0u;
    u32 index = kInvalidIndex;
    u32 generation = 0;

    [[nodiscard]] constexpr bool valid() const noexcept { return index != kInvalidIndex; }
    constexpr explicit operator bool() const noexcept { return valid(); }
    friend constexpr bool operator==(const Entity&, const Entity&) = default;
};

struct EntityHash {
    usize operator()(const Entity& e) const noexcept {
        return (static_cast<usize>(e.generation) << 32) ^ e.index;
    }
};

// ---------------------------------------------------------------------------
// Component storage
// ---------------------------------------------------------------------------
class IComponentPool {
public:
    virtual ~IComponentPool() = default;
    virtual void remove(Entity entity) = 0;
    [[nodiscard]] virtual bool has(Entity entity) const = 0;
    [[nodiscard]] virtual usize size() const = 0;
    [[nodiscard]] virtual const char* typeName() const = 0;
    [[nodiscard]] virtual std::vector<Entity> entities() const = 0;
    [[nodiscard]] virtual void* getErased(Entity entity) = 0;
};

// Sparse-set storage: O(1) add/get/remove, dense iteration.
template <class T>
class ComponentPool final : public IComponentPool {
public:
    static constexpr u32 kEmpty = ~0u;

    T& add(Entity entity, T value) {
        PHX_ASSERT(entity.valid());
        if (entity.index >= m_sparse.size()) m_sparse.resize(entity.index + 1, kEmpty);
        if (m_sparse[entity.index] != kEmpty) {
            m_data[m_sparse[entity.index]] = std::move(value);
            return m_data[m_sparse[entity.index]];
        }
        m_sparse[entity.index] = static_cast<u32>(m_entities.size());
        m_entities.push_back(entity);
        m_data.push_back(std::move(value));
        return m_data.back();
    }

    T* get(Entity entity) {
        if (entity.index >= m_sparse.size()) return nullptr;
        const u32 dense = m_sparse[entity.index];
        if (dense == kEmpty) return nullptr;
        if (m_entities[dense] != entity) return nullptr;
        return &m_data[dense];
    }
    const T* get(Entity entity) const {
        return const_cast<ComponentPool*>(this)->get(entity);
    }

    [[nodiscard]] bool has(Entity entity) const override { return get(entity) != nullptr; }

    void remove(Entity entity) override {
        if (entity.index >= m_sparse.size()) return;
        const u32 dense = m_sparse[entity.index];
        if (dense == kEmpty) return;
        const u32 last = static_cast<u32>(m_entities.size() - 1);
        if (dense != last) {
            m_entities[dense] = m_entities[last];
            m_data[dense] = std::move(m_data[last]);
            m_sparse[m_entities[dense].index] = dense;
        }
        m_entities.pop_back();
        m_data.pop_back();
        m_sparse[entity.index] = kEmpty;
    }

    [[nodiscard]] usize size() const override { return m_data.size(); }
    [[nodiscard]] const char* typeName() const override { return typeid(T).name(); }
    [[nodiscard]] std::vector<Entity> entities() const override { return m_entities; }

    [[nodiscard]] void* getErased(Entity entity) override { return get(entity); }

private:
    std::vector<u32> m_sparse;
    std::vector<Entity> m_entities;
    std::vector<T> m_data;
};

// ---------------------------------------------------------------------------
// World
// ---------------------------------------------------------------------------
class World {
public:
    Entity create() {
        u32 index;
        if (!m_freeList.empty()) {
            index = m_freeList.back();
            m_freeList.pop_back();
            m_records[index].alive = true;
        } else {
            index = static_cast<u32>(m_records.size());
            m_records.push_back({0, true});
        }
        return Entity{index, m_records[index].generation};
    }

    void destroy(Entity entity) {
        if (!alive(entity)) return;
        for (auto& [type, pool] : m_pools) pool->remove(entity);
        Record& record = m_records[entity.index];
        record.alive = false;
        ++record.generation;
        m_freeList.push_back(entity.index);
    }

    [[nodiscard]] bool alive(Entity entity) const {
        return entity.index < m_records.size() && m_records[entity.index].alive &&
               m_records[entity.index].generation == entity.generation;
    }

    [[nodiscard]] usize entityCount() const {
        usize n = 0;
        for (const auto& r : m_records) n += r.alive ? 1 : 0;
        return n;
    }

    template <class T, class... Args>
    T& add(Entity entity, Args&&... args) {
        PHX_ASSERT(alive(entity));
        return pool<T>().add(entity, T{std::forward<Args>(args)...});
    }

    template <class T>
    T* get(Entity entity) {
        auto* p = findPool<T>();
        return p ? p->get(entity) : nullptr;
    }
    template <class T>
    const T* get(Entity entity) const {
        const auto* p = findPool<T>();
        return p ? p->get(entity) : nullptr;
    }

    template <class T>
    bool has(Entity entity) const {
        const auto* p = findPool<T>();
        return p && p->has(entity);
    }

    template <class T>
    bool remove(Entity entity) {
        auto* p = findPool<T>();
        if (!p || !p->has(entity)) return false;
        p->remove(entity);
        return true;
    }

    // Iterate every entity owning all component types Ts..., in dense order
    // of the smallest pool. The entity list is snapshotted so the callback may
    // add/remove components.
    template <class... Ts, class Fn>
    void each(Fn&& fn) {
        static_assert(sizeof...(Ts) > 0);
        IComponentPool* pools[] = {static_cast<IComponentPool*>(findPool<Ts>())...};
        for (usize i = 0; i < sizeof...(Ts); ++i) {
            if (pools[i] == nullptr) return;
        }
        usize smallest = 0;
        for (usize i = 1; i < sizeof...(Ts); ++i) {
            if (pools[i]->size() < pools[smallest]->size()) smallest = i;
        }
        const std::vector<Entity> entities = pools[smallest]->entities();
        for (const Entity e : entities) {
            if ((has<Ts>(e) && ...)) fn(e, *get<Ts>(e)...);
        }
    }

    template <class T>
    [[nodiscard]] usize componentCount() const {
        const auto* p = findPool<T>();
        return p ? p->size() : 0;
    }

    // --- Type-erased access for the editor / scripting layer ----------------
    void* componentByTypeId(Entity entity, TypeId type);
    [[nodiscard]] bool hasComponentByTypeId(Entity entity, TypeId type) const;
    bool removeComponentByTypeId(Entity entity, TypeId type);
    [[nodiscard]] std::vector<Entity> entitiesWith(TypeId type) const;
    [[nodiscard]] std::vector<TypeId> componentTypes() const;

    void clear() {
        m_pools.clear();
        m_records.clear();
        m_freeList.clear();
    }

private:
    struct Record {
        u32 generation = 0;
        bool alive = false;
    };

    template <class T>
    ComponentPool<T>& pool() {
        const TypeId id = typeId<T>();
        auto it = m_pools.find(id);
        if (it == m_pools.end()) {
            auto created = std::make_unique<ComponentPool<T>>();
            auto* raw = created.get();
            m_pools.emplace(id, std::move(created));
            return *raw;
        }
        return static_cast<ComponentPool<T>&>(*it->second);
    }

    template <class T>
    ComponentPool<T>* findPool() {
        auto it = m_pools.find(typeId<T>());
        return it == m_pools.end() ? nullptr : static_cast<ComponentPool<T>*>(it->second.get());
    }
    template <class T>
    const ComponentPool<T>* findPool() const {
        return const_cast<World*>(this)->findPool<T>();
    }

    std::unordered_map<TypeId, std::unique_ptr<IComponentPool>> m_pools;
    std::vector<Record> m_records;
    std::vector<u32> m_freeList;
};

} // namespace phx
