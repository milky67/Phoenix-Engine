#include "phoenix/scripting/ScriptEngine.hpp"

#include "phoenix/core/FileSystem.hpp"
#include "phoenix/core/Log.hpp"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include <cmath>

namespace phx {
namespace {

Scene* sceneArg(lua_State* L) {
    return static_cast<Scene*>(lua_touserdata(L, lua_upvalueindex(1)));
}

Entity entityArg(lua_State* L) {
    const auto index = static_cast<u32>(lua_tointeger(L, lua_upvalueindex(2)));
    const auto generation = static_cast<u32>(lua_tointeger(L, lua_upvalueindex(3)));
    return Entity{index, generation};
}

TransformComponent* transformFor(lua_State* L) {
    Scene* scene = sceneArg(L);
    const Entity entity = entityArg(L);
    if (!scene->world().alive(entity)) return nullptr;
    return scene->world().get<TransformComponent>(entity);
}

// --- entity API ------------------------------------------------------------
int apiGetPosition(lua_State* L) {
    auto* transform = transformFor(L);
    if (!transform) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushnumber(L, transform->local.position.x);
    lua_pushnumber(L, transform->local.position.y);
    lua_pushnumber(L, transform->local.position.z);
    return 3;
}

int apiSetPosition(lua_State* L) {
    auto* transform = transformFor(L);
    if (!transform) return 0;
    transform->local.position = {static_cast<f32>(luaL_checknumber(L, 1)),
                                 static_cast<f32>(luaL_checknumber(L, 2)),
                                 static_cast<f32>(luaL_checknumber(L, 3))};
    return 0;
}

int apiTranslate(lua_State* L) {
    auto* transform = transformFor(L);
    if (!transform) return 0;
    transform->local.position += Vec3{static_cast<f32>(luaL_checknumber(L, 1)),
                                      static_cast<f32>(luaL_checknumber(L, 2)),
                                      static_cast<f32>(luaL_checknumber(L, 3))};
    return 0;
}

int apiGetScale(lua_State* L) {
    auto* transform = transformFor(L);
    if (!transform) {
        lua_pushnil(L);
        return 1;
    }
    lua_pushnumber(L, transform->local.scale.x);
    lua_pushnumber(L, transform->local.scale.y);
    lua_pushnumber(L, transform->local.scale.z);
    return 3;
}

int apiSetScale(lua_State* L) {
    auto* transform = transformFor(L);
    if (!transform) return 0;
    transform->local.scale = {static_cast<f32>(luaL_checknumber(L, 1)),
                              static_cast<f32>(luaL_checknumber(L, 2)),
                              static_cast<f32>(luaL_checknumber(L, 3))};
    return 0;
}

int apiRotateY(lua_State* L) {
    auto* transform = transformFor(L);
    if (!transform) return 0;
    const f32 angle = static_cast<f32>(luaL_checknumber(L, 1));
    transform->local.rotation =
        (transform->local.rotation * Quat::fromAxisAngle(kAxisY, angle)).normalized();
    return 0;
}

int apiGetRotationY(lua_State* L) {
    auto* transform = transformFor(L);
    if (!transform) {
        lua_pushnumber(L, 0);
        return 1;
    }
    lua_pushnumber(L, transform->local.rotation.toEuler().y);
    return 1;
}

int apiSetVisible(lua_State* L) {
    Scene* scene = sceneArg(L);
    const Entity entity = entityArg(L);
    if (!scene->world().alive(entity)) return 0;
    const bool visible = lua_toboolean(L, 1) != 0;
    if (auto* visibility = scene->world().get<VisibilityComponent>(entity)) {
        visibility->visible = visible;
    } else {
        scene->world().add<VisibilityComponent>(entity, VisibilityComponent{visible});
    }
    return 0;
}

int apiName(lua_State* L) {
    Scene* scene = sceneArg(L);
    const Entity entity = entityArg(L);
    const auto* name = scene->world().alive(entity)
                           ? scene->world().get<NameComponent>(entity)
                           : nullptr;
    lua_pushstring(L, name ? name->name.c_str() : "");
    return 1;
}

// --- global phx API ---------------------------------------------------------
int apiLog(lua_State* L) {
    luaL_tolstring(L, 1, nullptr);
    Log::write(LogLevel::Info, "Lua", lua_tostring(L, -1));
    lua_pop(L, 1);
    return 0;
}

int apiWarn(lua_State* L) {
    luaL_tolstring(L, 1, nullptr);
    Log::write(LogLevel::Warn, "Lua", lua_tostring(L, -1));
    lua_pop(L, 1);
    return 0;
}

int apiError(lua_State* L) {
    luaL_tolstring(L, 1, nullptr);
    Log::write(LogLevel::Error, "Lua", lua_tostring(L, -1));
    lua_pop(L, 1);
    return 0;
}

void pushEntityTable(lua_State* L, Scene* scene, Entity entity);

int apiFind(lua_State* L) {
    Scene* scene = sceneArg(L);
    const char* name = luaL_checkstring(L, 1);
    const Entity entity = scene->findByName(name);
    if (!entity.valid()) {
        lua_pushnil(L);
        return 1;
    }
    pushEntityTable(L, scene, entity);
    return 1;
}

int apiSpawn(lua_State* L) {
    Scene* scene = sceneArg(L);
    const char* name = luaL_optstring(L, 1, "Lua Entity");
    const Entity entity = scene->createEntity(name);
    scene->updateTransforms();
    pushEntityTable(L, scene, entity);
    return 1;
}

int apiDestroy(lua_State* L) {
    Scene* scene = sceneArg(L);
    // Accepts the entity table produced by phx.find/spawn.
    if (!lua_istable(L, 1)) return 0;
    lua_getfield(L, 1, "__entity_index");
    lua_getfield(L, 1, "__entity_generation");
    const auto index = static_cast<u32>(lua_tointeger(L, -2));
    const auto generation = static_cast<u32>(lua_tointeger(L, -1));
    lua_pop(L, 2);
    const Entity entity{index, generation};
    if (scene->world().alive(entity)) scene->destroyEntity(entity);
    return 0;
}

void pushEntityTable(lua_State* L, Scene* scene, Entity entity) {
    lua_newtable(L);

    lua_pushinteger(L, static_cast<lua_Integer>(entity.index));
    lua_setfield(L, -2, "__entity_index");
    lua_pushinteger(L, static_cast<lua_Integer>(entity.generation));
    lua_setfield(L, -2, "__entity_generation");

    const auto closure = [&](lua_CFunction fn, const char* name) {
        lua_pushlightuserdata(L, scene);
        lua_pushinteger(L, static_cast<lua_Integer>(entity.index));
        lua_pushinteger(L, static_cast<lua_Integer>(entity.generation));
        lua_pushcclosure(L, fn, 3);
        lua_setfield(L, -2, name);
    };
    closure(apiGetPosition, "get_position");
    closure(apiSetPosition, "set_position");
    closure(apiTranslate, "translate");
    closure(apiGetScale, "get_scale");
    closure(apiSetScale, "set_scale");
    closure(apiRotateY, "rotate_y");
    closure(apiGetRotationY, "get_rotation_y");
    closure(apiSetVisible, "set_visible");
    closure(apiName, "name");
}

} // namespace

ScriptEngine::~ScriptEngine() { shutdown(); }

bool ScriptEngine::init(Scene& scene) {
    m_scene = &scene;
    if (!m_lua.open()) {
        m_lastError = "could not create the Lua state";
        return false;
    }
    bindGlobalApi();
    return true;
}

void ScriptEngine::shutdown() {
    if (m_lua.valid()) {
        for (const Instance& instance : m_instances) {
            if (instance.startRef >= 0) luaL_unref(m_lua.raw(), LUA_REGISTRYINDEX, instance.startRef);
            if (instance.updateRef >= 0)
                luaL_unref(m_lua.raw(), LUA_REGISTRYINDEX, instance.updateRef);
        }
    }
    m_instances.clear();
    m_lua.close();
    m_scene = nullptr;
}

void ScriptEngine::bindGlobalApi() {
    lua_State* L = m_lua.raw();
    lua_newtable(L);
    const auto global = [&](lua_CFunction fn, const char* name) {
        lua_pushlightuserdata(L, m_scene);
        lua_pushcclosure(L, fn, 1);
        lua_setfield(L, -2, name);
    };
    global(apiLog, "log");
    global(apiWarn, "warn");
    global(apiError, "error");
    global(apiFind, "find");
    global(apiSpawn, "spawn");
    global(apiDestroy, "destroy");
    lua_setglobal(L, "phx");
}

void ScriptEngine::reportLuaError() {
    lua_State* L = m_lua.raw();
    const char* message = lua_tostring(L, -1);
    m_lastError = message ? message : "unknown Lua error";
    PHX_ERROR("Lua", m_lastError);
    lua_pop(L, 1);
}

bool ScriptEngine::attach(Entity entity, const std::string& path) {
    const auto source = fs::readText(path);
    if (!source) {
        m_lastError = "cannot read script '" + path + "'";
        return false;
    }
    return attachSource(entity, *source, path);
}

bool ScriptEngine::attachSource(Entity entity, std::string_view source,
                                const std::string& name) {
    if (!pushInstanceEnvironment(entity, source, name)) return false;
    lua_State* L = m_lua.raw();

    Instance instance;
    instance.entity = entity;
    instance.name = name;

    lua_getfield(L, -1, "on_start");
    if (lua_isfunction(L, -1))
        instance.startRef = luaL_ref(L, LUA_REGISTRYINDEX);
    else
        lua_pop(L, 1);
    lua_getfield(L, -1, "on_update");
    if (lua_isfunction(L, -1))
        instance.updateRef = luaL_ref(L, LUA_REGISTRYINDEX);
    else
        lua_pop(L, 1);

    lua_pop(L, 1); // environment table
    m_instances.push_back(std::move(instance));
    return true;
}

bool ScriptEngine::pushInstanceEnvironment(Entity entity, std::string_view source,
                                           const std::string& name) {
    lua_State* L = m_lua.raw();

    // Environment table: __index falls back to the global table.
    lua_newtable(L);
    lua_newtable(L);
    lua_pushglobaltable(L);
    lua_setfield(L, -2, "__index");
    lua_setmetatable(L, -2);

    pushEntityTable(L, m_scene, entity);
    lua_setfield(L, -2, "entity");

    if (luaL_loadbuffer(L, source.data(), source.size(), name.c_str()) != LUA_OK) {
        reportLuaError();
        lua_pop(L, 1); // environment
        return false;
    }
    lua_pushvalue(L, -2);    // environment
    lua_setupvalue(L, -2, 1); // chunk's _ENV
    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
        reportLuaError();
        lua_pop(L, 1);
        return false;
    }
    return true; // environment left on the stack
}

bool ScriptEngine::runString(std::string_view code, const std::string& name) {
    std::string error;
    if (!m_lua.runString(code, name, &error)) {
        m_lastError = error;
        return false;
    }
    return true;
}

void ScriptEngine::start() {
    lua_State* L = m_lua.raw();
    if (!L) return;
    for (Instance& instance : m_instances) {
        if (instance.started) continue;
        instance.started = true;
        if (instance.startRef < 0) continue;
        lua_rawgeti(L, LUA_REGISTRYINDEX, instance.startRef);
        if (lua_pcall(L, 0, 0, 0) != LUA_OK) reportLuaError();
    }
}

void ScriptEngine::update(f32 deltaSeconds) {
    lua_State* L = m_lua.raw();
    if (!L || !m_scene) return;
    start();

    for (usize i = 0; i < m_instances.size();) {
        Instance& instance = m_instances[i];
        if (!m_scene->world().alive(instance.entity)) {
            if (instance.startRef >= 0) luaL_unref(L, LUA_REGISTRYINDEX, instance.startRef);
            if (instance.updateRef >= 0) luaL_unref(L, LUA_REGISTRYINDEX, instance.updateRef);
            m_instances.erase(m_instances.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        if (instance.updateRef >= 0) {
            lua_rawgeti(L, LUA_REGISTRYINDEX, instance.updateRef);
            lua_pushnumber(L, static_cast<lua_Number>(deltaSeconds));
            if (lua_pcall(L, 1, 0, 0) != LUA_OK) reportLuaError();
        }
        ++i;
    }
}

} // namespace phx
