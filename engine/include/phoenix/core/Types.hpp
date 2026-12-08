#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace phx {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
using i8 = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;
using f32 = float;
using f64 = double;
using usize = std::size_t;

template <class T>
using Scope = std::unique_ptr<T>;
template <class T>
using Ref = std::shared_ptr<T>;

template <class T, class... Args>
constexpr Scope<T> makeScope(Args&&... args) {
    return std::make_unique<T>(std::forward<Args>(args)...);
}
template <class T, class... Args>
constexpr Ref<T> makeRef(Args&&... args) {
    return std::make_shared<T>(std::forward<Args>(args)...);
}

inline constexpr u32 kInvalidIndex = ~0u;
inline constexpr u64 kInvalidId = ~0ull;

// Non-copyable / non-movable base for owning engine objects.
struct NonCopyable {
    NonCopyable() = default;
    NonCopyable(const NonCopyable&) = delete;
    NonCopyable& operator=(const NonCopyable&) = delete;
};

// Type id used by the ECS and event system.
using TypeId = u64;

namespace detail {
inline TypeId nextTypeId() noexcept {
    static TypeId counter = 0;
    return counter++;
}
} // namespace detail

template <class T>
TypeId typeId() noexcept {
    static const TypeId id = detail::nextTypeId();
    return id;
}

// 128-bit-assignable id for resources, entities, etc.
struct Uuid {
    u64 high = 0;
    u64 low = 0;

    [[nodiscard]] bool valid() const noexcept { return high != 0 || low != 0; }
    friend bool operator==(const Uuid&, const Uuid&) = default;
};

} // namespace phx
