#include "phoenix/ai/AI.hpp"

#include <algorithm>
#include <cmath>
#include <queue>

namespace phx {
namespace {

struct OpenNode {
    f32 score;
    u32 index;
    bool operator>(const OpenNode& other) const { return score > other.score; }
};

constexpr u32 kUnreachable = ~0u;

} // namespace

// ---------------------------------------------------------------------------
// NavigationGrid
// ---------------------------------------------------------------------------
void NavigationGrid::resize(u32 width, u32 depth) {
    m_width = width;
    m_depth = depth;
    m_cells.assign(static_cast<usize>(width) * depth, NavCell{});
}

bool NavigationGrid::inBounds(i32 x, i32 z) const {
    return x >= 0 && z >= 0 && static_cast<u32>(x) < m_width && static_cast<u32>(z) < m_depth;
}

void NavigationGrid::setWalkable(u32 x, u32 z, bool walkable) {
    if (x >= m_width || z >= m_depth) return;
    m_cells[index(x, z)].walkable = walkable;
}

bool NavigationGrid::walkable(u32 x, u32 z) const {
    return x < m_width && z < m_depth && m_cells[index(x, z)].walkable;
}

std::vector<Vec3> NavigationGrid::findPath(const Vec3& start, const Vec3& end,
                                           f32 cellSize) const {
    std::vector<Vec3> path;
    if (m_width == 0 || m_depth == 0 || cellSize <= 0.0f) return path;

    const auto toCell = [&](const Vec3& world) {
        return std::pair<i32, i32>{static_cast<i32>(std::floor(world.x / cellSize + 0.5f)),
                                  static_cast<i32>(std::floor(world.z / cellSize + 0.5f))};
    };
    auto [startX, startZ] = toCell(start);
    auto [endX, endZ] = toCell(end);
    startX = clamp(startX, 0, static_cast<i32>(m_width) - 1);
    startZ = clamp(startZ, 0, static_cast<i32>(m_depth) - 1);
    endX = clamp(endX, 0, static_cast<i32>(m_width) - 1);
    endZ = clamp(endZ, 0, static_cast<i32>(m_depth) - 1);

    const u32 startIndex = static_cast<u32>(index(static_cast<u32>(startX), static_cast<u32>(startZ)));
    const u32 endIndex = static_cast<u32>(index(static_cast<u32>(endX), static_cast<u32>(endZ)));
    if (!m_cells[startIndex].walkable || !m_cells[endIndex].walkable) return path;

    const usize cellCount = m_cells.size();
    std::vector<f32> gScore(cellCount, std::numeric_limits<f32>::max());
    std::vector<u32> cameFrom(cellCount, kUnreachable);
    std::vector<bool> closed(cellCount, false);

    const auto heuristic = [&](u32 a, u32 b) {
        const i32 ax = static_cast<i32>(a % m_width), az = static_cast<i32>(a / m_width);
        const i32 bx = static_cast<i32>(b % m_width), bz = static_cast<i32>(b / m_width);
        const f32 dx = static_cast<f32>(std::abs(ax - bx));
        const f32 dz = static_cast<f32>(std::abs(az - bz));
        // Octile distance.
        return (dx + dz) + (std::sqrt(2.0f) - 2.0f) * std::min(dx, dz);
    };

    std::priority_queue<OpenNode, std::vector<OpenNode>, std::greater<>> open;
    gScore[startIndex] = 0.0f;
    open.push({heuristic(startIndex, endIndex), startIndex});

    static constexpr int kNeighbors[8][2] = {{1, 0},  {-1, 0}, {0, 1},  {0, -1},
                                            {1, 1},  {1, -1}, {-1, 1}, {-1, -1}};

    while (!open.empty()) {
        const u32 current = open.top().index;
        open.pop();
        if (current == endIndex) break;
        if (closed[current]) continue;
        closed[current] = true;

        const i32 cx = static_cast<i32>(current % m_width);
        const i32 cz = static_cast<i32>(current / m_width);
        for (const auto& offset : kNeighbors) {
            const i32 nx = cx + offset[0];
            const i32 nz = cz + offset[1];
            if (!inBounds(nx, nz)) continue;
            const u32 neighbor = static_cast<u32>(index(static_cast<u32>(nx), static_cast<u32>(nz)));
            if (!m_cells[neighbor].walkable || closed[neighbor]) continue;
            // No corner cutting through blocked cells.
            if (offset[0] != 0 && offset[1] != 0) {
                if (!walkable(static_cast<u32>(nx), static_cast<u32>(cz)) ||
                    !walkable(static_cast<u32>(cx), static_cast<u32>(nz)))
                    continue;
            }
            const f32 step = (offset[0] != 0 && offset[1] != 0) ? std::sqrt(2.0f) : 1.0f;
            const f32 tentative = gScore[current] + step * m_cells[neighbor].cost;
            if (tentative < gScore[neighbor]) {
                gScore[neighbor] = tentative;
                cameFrom[neighbor] = current;
                open.push({tentative + heuristic(neighbor, endIndex), neighbor});
            }
        }
    }

    if (cameFrom[endIndex] == kUnreachable && endIndex != startIndex) return path;

    std::vector<u32> cells;
    for (u32 current = endIndex; current != kUnreachable; current = cameFrom[current]) {
        cells.push_back(current);
        if (current == startIndex) break;
    }
    std::reverse(cells.begin(), cells.end());
    path.reserve(cells.size());
    for (const u32 cell : cells) {
        path.push_back({static_cast<f32>(cell % m_width) * cellSize, 0.0f,
                        static_cast<f32>(cell / m_width) * cellSize});
    }
    return path;
}

// ---------------------------------------------------------------------------
// Behavior tree composites
// ---------------------------------------------------------------------------
namespace {

class SequenceNode : public BTNode {
public:
    explicit SequenceNode(std::vector<BTNodePtr> children) : m_children(std::move(children)) {}
    BTStatus tick(Blackboard& blackboard) override {
        for (auto& child : m_children) {
            const BTStatus status = child->tick(blackboard);
            if (status != BTStatus::Success) return status;
        }
        return BTStatus::Success;
    }

private:
    std::vector<BTNodePtr> m_children;
};

class SelectorNode : public BTNode {
public:
    explicit SelectorNode(std::vector<BTNodePtr> children) : m_children(std::move(children)) {}
    BTStatus tick(Blackboard& blackboard) override {
        for (auto& child : m_children) {
            const BTStatus status = child->tick(blackboard);
            if (status != BTStatus::Failure) return status;
        }
        return BTStatus::Failure;
    }

private:
    std::vector<BTNodePtr> m_children;
};

class InverterNode : public BTNode {
public:
    explicit InverterNode(BTNodePtr child) : m_child(std::move(child)) {}
    BTStatus tick(Blackboard& blackboard) override {
        switch (m_child->tick(blackboard)) {
            case BTStatus::Success: return BTStatus::Failure;
            case BTStatus::Failure: return BTStatus::Success;
            default: return BTStatus::Running;
        }
    }

private:
    BTNodePtr m_child;
};

class ConditionNode : public BTNode {
public:
    explicit ConditionNode(std::function<bool(Blackboard&)> predicate)
        : m_predicate(std::move(predicate)) {}
    BTStatus tick(Blackboard& blackboard) override {
        return m_predicate(blackboard) ? BTStatus::Success : BTStatus::Failure;
    }

private:
    std::function<bool(Blackboard&)> m_predicate;
};

class ActionNode : public BTNode {
public:
    explicit ActionNode(std::function<BTStatus(Blackboard&)> action)
        : m_action(std::move(action)) {}
    BTStatus tick(Blackboard& blackboard) override { return m_action(blackboard); }

private:
    std::function<BTStatus(Blackboard&)> m_action;
};

class RepeatNode : public BTNode {
public:
    RepeatNode(BTNodePtr child, u32 times) : m_child(std::move(child)), m_times(times) {}
    BTStatus tick(Blackboard& blackboard) override {
        for (u32 i = 0; i < m_times; ++i) {
            const BTStatus status = m_child->tick(blackboard);
            if (status != BTStatus::Success) return status;
        }
        return BTStatus::Success;
    }

private:
    BTNodePtr m_child;
    u32 m_times;
};

} // namespace

BTNodePtr makeSequence(std::vector<BTNodePtr> children) {
    return std::make_shared<SequenceNode>(std::move(children));
}
BTNodePtr makeSelector(std::vector<BTNodePtr> children) {
    return std::make_shared<SelectorNode>(std::move(children));
}
BTNodePtr makeInverter(BTNodePtr child) {
    return std::make_shared<InverterNode>(std::move(child));
}
BTNodePtr makeCondition(std::function<bool(Blackboard&)> predicate) {
    return std::make_shared<ConditionNode>(std::move(predicate));
}
BTNodePtr makeAction(std::function<BTStatus(Blackboard&)> action) {
    return std::make_shared<ActionNode>(std::move(action));
}
BTNodePtr makeRepeat(BTNodePtr child, u32 times) {
    return std::make_shared<RepeatNode>(std::move(child), times);
}

} // namespace phx
