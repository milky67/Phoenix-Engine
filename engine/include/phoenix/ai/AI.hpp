#pragma once

#include "phoenix/math/Math.hpp"

#include <any>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace phx {

// ---------------------------------------------------------------------------
// Navigation grid + A*
// ---------------------------------------------------------------------------
struct NavCell {
    bool walkable = true;
    f32 cost = 1.0f;
};

class NavigationGrid {
public:
    void resize(u32 width, u32 depth);
    void setWalkable(u32 x, u32 z, bool walkable);
    [[nodiscard]] bool walkable(u32 x, u32 z) const;

    // 8-directional A*. Returns world-space waypoints (y = 0), empty when no
    // path exists. `start`/`end` are snapped to the closest walkable cells.
    [[nodiscard]] std::vector<Vec3> findPath(const Vec3& start, const Vec3& end,
                                            f32 cellSize = 1.0f) const;

    [[nodiscard]] u32 width() const { return m_width; }
    [[nodiscard]] u32 depth() const { return m_depth; }

private:
    [[nodiscard]] bool inBounds(i32 x, i32 z) const;
    [[nodiscard]] usize index(u32 x, u32 z) const { return static_cast<usize>(z) * m_width + x; }

    u32 m_width = 0;
    u32 m_depth = 0;
    std::vector<NavCell> m_cells;
};

// ---------------------------------------------------------------------------
// Blackboard + behavior tree
// ---------------------------------------------------------------------------
class Blackboard {
public:
    template <class T>
    void set(const std::string& key, T value) {
        m_values[key] = std::move(value);
    }
    template <class T>
    T get(const std::string& key, T fallback = T{}) const {
        const auto it = m_values.find(key);
        if (it == m_values.end()) return fallback;
        if (const auto* value = std::any_cast<T>(&it->second)) return *value;
        return fallback;
    }
    [[nodiscard]] bool has(const std::string& key) const { return m_values.count(key) > 0; }
    void remove(const std::string& key) { m_values.erase(key); }
    void clear() { m_values.clear(); }

private:
    std::unordered_map<std::string, std::any> m_values;
};

enum class BTStatus { Success, Failure, Running };

class BTNode {
public:
    virtual ~BTNode() = default;
    virtual BTStatus tick(Blackboard& blackboard) = 0;
};
using BTNodePtr = std::shared_ptr<BTNode>;

BTNodePtr makeSequence(std::vector<BTNodePtr> children);
BTNodePtr makeSelector(std::vector<BTNodePtr> children);
BTNodePtr makeInverter(BTNodePtr child);
BTNodePtr makeCondition(std::function<bool(Blackboard&)> predicate);
BTNodePtr makeAction(std::function<BTStatus(Blackboard&)> action);
BTNodePtr makeRepeat(BTNodePtr child, u32 times);

class BehaviorTree {
public:
    void setRoot(BTNodePtr root) { m_root = std::move(root); }
    BTStatus tick(Blackboard& blackboard) {
        return m_root ? m_root->tick(blackboard) : BTStatus::Failure;
    }

private:
    BTNodePtr m_root;
};

} // namespace phx
