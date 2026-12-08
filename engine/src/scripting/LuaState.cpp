#include "phoenix/scripting/LuaState.hpp"

#include "phoenix/core/FileSystem.hpp"
#include "phoenix/core/Log.hpp"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

namespace phx {

LuaState::~LuaState() { close(); }

bool LuaState::open() {
    if (m_state) return true;
    m_state = luaL_newstate();
    if (!m_state) {
        PHX_ERROR("Lua", "luaL_newstate failed");
        return false;
    }
    luaL_openlibs(m_state);
    return true;
}

void LuaState::close() {
    if (m_state) {
        lua_close(m_state);
        m_state = nullptr;
    }
}

bool LuaState::runString(std::string_view code, const std::string& chunkName,
                         std::string* error) {
    if (!open()) {
        if (error) *error = "Lua state unavailable";
        return false;
    }
    if (luaL_loadbuffer(m_state, code.data(), code.size(), chunkName.c_str()) != LUA_OK ||
        lua_pcall(m_state, 0, 0, 0) != LUA_OK) {
        const char* message = lua_tostring(m_state, -1);
        if (error) *error = message ? message : "unknown Lua error";
        PHX_ERROR("Lua", (message ? message : "unknown Lua error"));
        lua_pop(m_state, 1);
        return false;
    }
    return true;
}

bool LuaState::runFile(const std::string& path, std::string* error) {
    const auto source = fs::readText(path);
    if (!source) {
        if (error) *error = "cannot read '" + path + "'";
        return false;
    }
    return runString(*source, path, error);
}

void LuaState::setGlobalNumber(const char* name, f64 value) {
    if (!open()) return;
    lua_pushnumber(m_state, value);
    lua_setglobal(m_state, name);
}

void LuaState::setGlobalString(const char* name, const std::string& value) {
    if (!open()) return;
    lua_pushlstring(m_state, value.c_str(), value.size());
    lua_setglobal(m_state, name);
}

void LuaState::setGlobalBool(const char* name, bool value) {
    if (!open()) return;
    lua_pushboolean(m_state, value ? 1 : 0);
    lua_setglobal(m_state, name);
}

f64 LuaState::getGlobalNumber(const char* name, f64 fallback) const {
    if (!m_state) return fallback;
    lua_getglobal(m_state, name);
    const f64 value = lua_isnumber(m_state, -1) ? lua_tonumber(m_state, -1) : fallback;
    lua_pop(m_state, 1);
    return value;
}

std::string LuaState::getGlobalString(const char* name) const {
    if (!m_state) return {};
    lua_getglobal(m_state, name);
    std::string value;
    if (lua_isstring(m_state, -1)) {
        usize length = 0;
        const char* text = lua_tolstring(m_state, -1, &length);
        value.assign(text, length);
    }
    lua_pop(m_state, 1);
    return value;
}

} // namespace phx
