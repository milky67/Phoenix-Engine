#pragma once

#include "phoenix/core/Types.hpp"

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace phx {

// Minimal dependency-free JSON value with parser and pretty writer.
// Used for scene files, project settings and editor layouts.
class Json {
public:
    using Array = std::vector<Json>;
    using Object = std::map<std::string, Json, std::less<>>;

    enum class Type { Null, Bool, Number, String, Array, Object };

    Json() = default;
    Json(std::nullptr_t) {}
    Json(bool value) : m_value(value) {}
    Json(double value) : m_value(value) {}
    Json(f32 value) : m_value(static_cast<double>(value)) {}
    Json(i32 value) : m_value(static_cast<double>(value)) {}
    Json(u32 value) : m_value(static_cast<double>(value)) {}
    Json(i64 value) : m_value(static_cast<double>(value)) {}
    Json(u64 value) : m_value(static_cast<double>(value)) {}
    Json(const char* value) : m_value(std::string(value)) {}
    Json(std::string value) : m_value(std::move(value)) {}
    Json(Array value) : m_value(std::move(value)) {}
    Json(Object value) : m_value(std::move(value)) {}

    [[nodiscard]] Type type() const {
        switch (m_value.index()) {
            case 0: return Type::Null;
            case 1: return Type::Bool;
            case 2: return Type::Number;
            case 3: return Type::String;
            case 4: return Type::Array;
            default: return Type::Object;
        }
    }

    [[nodiscard]] bool isNull() const { return type() == Type::Null; }
    [[nodiscard]] bool isBool() const { return type() == Type::Bool; }
    [[nodiscard]] bool isNumber() const { return type() == Type::Number; }
    [[nodiscard]] bool isString() const { return type() == Type::String; }
    [[nodiscard]] bool isArray() const { return type() == Type::Array; }
    [[nodiscard]] bool isObject() const { return type() == Type::Object; }

    [[nodiscard]] bool asBool(bool fallback = false) const;
    [[nodiscard]] double asNumber(double fallback = 0.0) const;
    [[nodiscard]] f32 asFloat(f32 fallback = 0.0f) const;
    [[nodiscard]] i32 asInt(i32 fallback = 0) const;
    [[nodiscard]] std::string asString(std::string fallback = {}) const;

    // Object access. Missing keys yield a null Json.
    const Json& operator[](std::string_view key) const;
    Json& operator[](std::string_view key);

    // Array access.
    const Json& at(usize index) const;
    [[nodiscard]] usize size() const;
    void push(Json value);
    const Json& operator[](usize index) const { return at(index); }

    [[nodiscard]] bool contains(std::string_view key) const;

    static std::optional<Json> parse(std::string_view text, std::string* error = nullptr);
    [[nodiscard]] std::string dump(int indent = 2) const;

    friend bool operator==(const Json&, const Json&) = default;

private:
    using Variant =
        std::variant<std::monostate, bool, double, std::string, Array, Object>;
    Variant m_value;

    void dumpTo(std::string& out, int indent, int depth) const;
    static const Json kNull;
};

} // namespace phx
