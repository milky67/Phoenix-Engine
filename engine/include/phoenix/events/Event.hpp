#pragma once

#include "phoenix/core/Types.hpp"

#include <functional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace phx {

// Base class for every event. TypedEvent<E> wires the runtime type id so
// polymorphic dispatch through `emit(const Event&)` is safe.
struct Event {
    virtual ~Event() = default;
    [[nodiscard]] virtual TypeId typeId() const = 0;
};

template <class E>
struct TypedEvent : Event {
    [[nodiscard]] TypeId typeId() const override { return phx::typeId<E>(); }
};

// Immediate-mode event bus with type-indexed subscriptions. Handlers return
// `true` to consume the event, which stops propagation to later handlers.
class EventBus {
public:
    using HandlerId = u64;
    using Handler = std::function<bool(const Event&)>;

    template <class E>
    HandlerId subscribe(std::function<bool(const E&)> handler) {
        static_assert(std::is_base_of_v<Event, E>, "E must derive from phx::Event");
        const HandlerId id = m_nextId++;
        m_handlers[typeId<E>()].push_back(
            {id, [h = std::move(handler)](const Event& e) { return h(static_cast<const E&>(e)); }});
        return id;
    }

    bool unsubscribe(HandlerId id) {
        for (auto& [type, handlers] : m_handlers) {
            for (auto it = handlers.begin(); it != handlers.end(); ++it) {
                if (it->id == id) {
                    handlers.erase(it);
                    return true;
                }
            }
        }
        return false;
    }

    // Returns true when a handler consumed the event.
    bool emit(const Event& event) {
        auto it = m_handlers.find(event.typeId());
        if (it == m_handlers.end()) return false;
        // Copy: handlers may subscribe/unsubscribe during dispatch.
        const auto handlers = it->second;
        for (const auto& h : handlers) {
            if (h.fn(event)) return true;
        }
        return false;
    }

    template <class E>
        requires std::is_base_of_v<Event, E>
    bool emit(const E& event) {
        return emit(static_cast<const Event&>(event));
    }

    [[nodiscard]] usize handlerCount(TypeId type) const {
        const auto it = m_handlers.find(type);
        return it == m_handlers.end() ? 0 : it->second.size();
    }

private:
    struct Entry {
        HandlerId id;
        std::function<bool(const Event&)> fn;
    };
    std::unordered_map<TypeId, std::vector<Entry>> m_handlers;
    HandlerId m_nextId = 1;
};

} // namespace phx
