#pragma once

#include "phoenix/core/Types.hpp"
#include "phoenix/scene/Scene.hpp"
#include "phoenix/scripting/LuaState.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace phx {

// Lua scripting for entities.
//
// Every attached script runs in its own environment table (with _G as its
// metatable fallback), so two entities can use the same script file without
// clobbering globals. Scripts receive an `entity` table bound to their owner
// and can use the global `phx` table:
//
//   function on_start()
//       entity.set_position(0, 1, 0)
//   end
//   function on_update(dt)
//       entity.translate(0, 0, dt)
//   end
//
// The `phx` table exposes log/warn/error, find(name), spawn(name) and math/time.
class ScriptEngine {
public:
    ScriptEngine() = default;
    ~ScriptEngine();
    ScriptEngine(const ScriptEngine&) = delete;
    ScriptEngine& operator=(const ScriptEngine&) = delete;

    bool init(Scene& scene);
    void shutdown();

    // Registers an entity script; on_start/on_update are captured from the
    // script environment.
    bool attach(Entity entity, const std::string& path);
    bool attachSource(Entity entity, std::string_view source, const std::string& name);

    // Runs code in the global environment (editor console, tests).
    bool runString(std::string_view code, const std::string& name = "console");

    void start();
    void update(f32 deltaSeconds);

    [[nodiscard]] usize instanceCount() const { return m_instances.size(); }
    [[nodiscard]] const std::string& lastError() const { return m_lastError; }
    [[nodiscard]] lua_State* state() const { return m_lua.raw(); }
    [[nodiscard]] Scene* scene() const { return m_scene; }

private:
    struct Instance {
        Entity entity;
        std::string name;
        int startRef = -1;
        int updateRef = -1;
        bool started = false;
    };

    bool pushInstanceEnvironment(Entity entity, std::string_view source,
                                 const std::string& name);
    void bindGlobalApi();
    void reportLuaError();

    LuaState m_lua;
    Scene* m_scene = nullptr;
    std::vector<Instance> m_instances;
    std::string m_lastError;
};

} // namespace phx
