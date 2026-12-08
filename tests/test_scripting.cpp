#include "TestHarness.hpp"

#include "phoenix/core/FileSystem.hpp"
#include "phoenix/scene/Scene.hpp"

#if PHX_HAS_LUA
#include "phoenix/scripting/ScriptEngine.hpp"

using namespace phx;

namespace {
std::string writeScript(const char* name, const std::string& source) {
    const std::string path = fs::join(fs::join(".", "test_output"), name);
    fs::writeText(path, source);
    return path;
}
} // namespace

TEST_CASE("scripting/lifecycle and entity api") {
    Scene scene;
    const Entity entity = scene.createEntity("Mover");
    ScriptEngine scripts;
    CHECK(scripts.init(scene));

    const std::string path = writeScript("mover.lua", R"(
        local startY = 0
        function on_start()
            entity.set_position(1, 2, 3)
            startY = 2
        end
        function on_update(dt)
            entity.translate(0, 0, dt * 10)
        end
    )");
    CHECK(scripts.attach(entity, path));
    CHECK_EQ(scripts.instanceCount(), usize{1});

    scripts.start();
    auto* transform = scene.world().get<TransformComponent>(entity);
    CHECK_NEAR(transform->local.position.x, 1.0f, 1e-5f);
    CHECK_NEAR(transform->local.position.y, 2.0f, 1e-5f);

    scripts.update(0.5f);
    // on_start placed the entity at z = 3, then update translated by 0.5 * 10.
    CHECK_NEAR(transform->local.position.z, 8.0f, 1e-5f);
}

TEST_CASE("scripting/syntax error is reported") {
    Scene scene;
    const Entity entity = scene.createEntity("Broken");
    ScriptEngine scripts;
    CHECK(scripts.init(scene));
    CHECK(!scripts.attachSource(entity, "function on_update( end", "broken.lua"));
    CHECK(!scripts.lastError().empty());
}

TEST_CASE("scripting/environments are isolated per entity") {
    Scene scene;
    const Entity first = scene.createEntity("First");
    const Entity second = scene.createEntity("Second");
    ScriptEngine scripts;
    CHECK(scripts.init(scene));

    const std::string path = writeScript("counter.lua", R"(
        counter = 0
        function on_update(dt)
            counter = counter + 1
            entity.translate(counter, 0, 0)
        end
    )");
    CHECK(scripts.attach(first, path));
    CHECK(scripts.attach(second, path));
    scripts.start();
    scripts.update(1.0f);
    scripts.update(1.0f);

    // Each instance has its own `counter`: both moved 1+2 = 3.
    CHECK_NEAR(scene.world().get<TransformComponent>(first)->local.position.x, 3.0f, 1e-5f);
    CHECK_NEAR(scene.world().get<TransformComponent>(second)->local.position.x, 3.0f, 1e-5f);
}

TEST_CASE("scripting/console api with phx.find") {
    Scene scene;
    const Entity cube = scene.createEntity("Cube");
    ScriptEngine scripts;
    CHECK(scripts.init(scene));

    CHECK(scripts.runString("local e = phx.find('Cube'); e.translate(2, 0, 0)"));
    CHECK_NEAR(scene.world().get<TransformComponent>(cube)->local.position.x, 2.0f, 1e-5f);

    CHECK(scripts.runString("local e = phx.spawn('Spawned'); e.set_position(0, 5, 0)"));
    const Entity spawned = scene.findByName("Spawned");
    CHECK(spawned.valid());
    CHECK_NEAR(scene.world().get<TransformComponent>(spawned)->local.position.y, 5.0f, 1e-5f);

    CHECK(!scripts.runString("error('boom')"));
    CHECK(!scripts.lastError().empty());
}

TEST_CASE("scripting/destroyed entities detach") {
    Scene scene;
    const Entity entity = scene.createEntity("Temp");
    ScriptEngine scripts;
    CHECK(scripts.init(scene));
    CHECK(scripts.attachSource(entity, "function on_update(dt) end", "temp.lua"));
    scripts.start();
    scene.destroyEntity(entity);
    scripts.update(0.1f);
    CHECK_EQ(scripts.instanceCount(), usize{0});
}

#endif // PHX_HAS_LUA
