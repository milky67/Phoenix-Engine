#pragma once

#include "phoenix/core/Assert.hpp"
#include "phoenix/core/Types.hpp"

#include <limits>
#include <optional>
#include <utility>
#include <vector>

namespace phx {

// Generational handle: the index identifies the slot, the generation detects
// use-after-free. A default constructed handle is invalid.
template <class Tag = void, class IndexT = u32, class GenT = u32>
struct Handle {
    using IndexType = IndexT;
    using GenerationType = GenT;
    IndexT index = std::numeric_limits<IndexT>::max();
    GenT generation = 0;

    [[nodiscard]] constexpr bool valid() const noexcept {
        return index != std::numeric_limits<IndexT>::max();
    }
    constexpr explicit operator bool() const noexcept { return valid(); }
    friend constexpr bool operator==(const Handle&, const Handle&) = default;
};

// Pool of values addressed by generational handles. Slots are reused only
// after their generation has been bumped, so stale handles fail safely.
template <class T, class Tag = void>
class HandlePool {
public:
    using HandleType = Handle<Tag>;

    HandlePool() = default;
    explicit HandlePool(usize capacity) { m_slots.reserve(capacity); }

    template <class... Args>
    HandleType create(Args&&... args) {
        u32 index;
        if (!m_freeList.empty()) {
            index = m_freeList.back();
            m_freeList.pop_back();
        } else {
            index = static_cast<u32>(m_slots.size());
            m_slots.emplace_back();
        }
        Slot& slot = m_slots[index];
        slot.value.emplace(std::forward<Args>(args)...);
        slot.alive = true;
        ++m_liveCount;
        return HandleType{index, slot.generation};
    }

    bool destroy(HandleType handle) {
        Slot* slot = slotFor(handle);
        if (!slot) return false;
        slot->value.reset();
        slot->alive = false;
        ++slot->generation; // invalidate outstanding handles
        m_freeList.push_back(handle.index);
        --m_liveCount;
        return true;
    }

    [[nodiscard]] T* get(HandleType handle) {
        Slot* slot = slotFor(handle);
        return slot ? &*slot->value : nullptr;
    }
    [[nodiscard]] const T* get(HandleType handle) const {
        const Slot* slot = slotFor(handle);
        return slot ? &*slot->value : nullptr;
    }

    [[nodiscard]] bool alive(HandleType handle) const { return slotFor(handle) != nullptr; }
    [[nodiscard]] usize size() const { return m_liveCount; }

    template <class Fn>
    void each(Fn&& fn) {
        for (usize i = 0; i < m_slots.size(); ++i) {
            Slot& slot = m_slots[i];
            if (slot.alive && slot.value)
                fn(HandleType{static_cast<u32>(i), slot.generation}, *slot.value);
        }
    }

    void clear() {
        m_slots.clear();
        m_freeList.clear();
        m_liveCount = 0;
    }

private:
    struct Slot {
        std::optional<T> value;
        u32 generation = 0;
        bool alive = false;
    };

    Slot* slotFor(HandleType handle) {
        if (handle.index >= m_slots.size()) return nullptr;
        Slot& slot = m_slots[handle.index];
        if (!slot.alive || slot.generation != handle.generation) return nullptr;
        return &slot;
    }
    const Slot* slotFor(HandleType handle) const {
        return const_cast<HandlePool*>(this)->slotFor(handle);
    }

    std::vector<Slot> m_slots;
    std::vector<u32> m_freeList;
    usize m_liveCount = 0;
};

// Generic resource handle used by the asset system (meshes, textures...).
struct ResourceTag;
using ResourceHandle = Handle<ResourceTag>;

} // namespace phx
