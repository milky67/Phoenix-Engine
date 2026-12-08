#pragma once

#include "phoenix/core/Types.hpp"

#include <string>
#include <string_view>

struct lua_State;

namespace phx {

// RAII wrapper around a Lua interpreter state.
class LuaState {
public:
    LuaState() = default;
    ~LuaState();
    LuaState(const LuaState&) = delete;
    LuaState& operator=(const LuaState&) = delete;

    bool open();
    void close();
    [[nodiscard]] bool valid() const { return m_state != nullptr; }
    [[nodiscard]] lua_State* raw() const { return m_state; }

    bool runString(std::string_view code, const std::string& chunkName = "chunk",
                   std::string* error = nullptr);
    bool runFile(const std::string& path, std::string* error = nullptr);

    void setGlobalNumber(const char* name, f64 value);
    void setGlobalString(const char* name, const std::string& value);
    void setGlobalBool(const char* name, bool value);
    [[nodiscard]] f64 getGlobalNumber(const char* name, f64 fallback = 0.0) const;
    [[nodiscard]] std::string getGlobalString(const char* name) const;

private:
    lua_State* m_state = nullptr;
};

} // namespace phx
