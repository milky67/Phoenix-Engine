#include "TestHarness.hpp"

#include "phoenix/ecs/ECS.hpp"

using namespace phx;

struct Position {
    f32 x = 0, y = 0;
};
struct Velocity {
    f32 dx = 0, dy = 0;
};
struct Health {
    int hp = 100;
};

TEST_CASE("ecs/create and destroy") {
    World world;
    const Entity a = world.create();
    const Entity b = world.create();
    CHECK(world.alive(a));
    CHECK(world.alive(b));
    CHECK(a != b);
    CHECK_EQ(world.entityCount(), usize{2});

    world.destroy(a);
    CHECK(!world.alive(a));
    CHECK(world.alive(b));
    CHECK_EQ(world.entityCount(), usize{1});
}

TEST_CASE("ecs/generation reuse invalidates stale entity") {
    World world;
    const Entity a = world.create();
    world.destroy(a);
    const Entity b = world.create(); // reuses index
    CHECK_EQ(a.index, b.index);
    CHECK(a.generation != b.generation);
    CHECK(!world.alive(a));
    CHECK(world.alive(b));
}

TEST_CASE("ecs/components add get remove") {
    World world;
    const Entity e = world.create();
    world.add<Position>(e, Position{1, 2});
    CHECK(world.has<Position>(e));
    CHECK(world.get<Position>(e) != nullptr);
    CHECK_NEAR(world.get<Position>(e)->x, 1.0f, 1e-6f);

    world.add<Health>(e);
    CHECK_EQ(world.get<Health>(e)->hp, 100);
    CHECK_EQ(world.componentCount<Position>(), usize{1});

    CHECK(world.remove<Position>(e));
    CHECK(!world.has<Position>(e));
    CHECK(!world.remove<Position>(e));
    CHECK(world.has<Health>(e));
}

TEST_CASE("ecs/destroy removes components") {
    World world;
    const Entity e = world.create();
    world.add<Position>(e);
    world.add<Velocity>(e);
    world.destroy(e);
    CHECK_EQ(world.componentCount<Position>(), usize{0});
    CHECK_EQ(world.componentCount<Velocity>(), usize{0});
}

TEST_CASE("ecs/each with multiple components") {
    World world;
    for (int i = 0; i < 10; ++i) {
        const Entity e = world.create();
        world.add<Position>(e, Position{static_cast<f32>(i), 0});
        if (i % 2 == 0) world.add<Velocity>(e, Velocity{1, 0});
    }

    usize visited = 0;
    world.each<Position, Velocity>([&](Entity, Position& p, Velocity& v) {
        p.x += v.dx;
        ++visited;
    });
    CHECK_EQ(visited, usize{5});

    usize total = 0;
    world.each<Position>([&](Entity, Position&) { ++total; });
    CHECK_EQ(total, usize{10});
}

TEST_CASE("ecs/type erased access") {
    World world;
    const Entity e = world.create();
    world.add<Health>(e);
    CHECK(world.hasComponentByTypeId(e, typeId<Health>()));
    CHECK(world.componentByTypeId(e, typeId<Health>()) != nullptr);
    CHECK(world.removeComponentByTypeId(e, typeId<Health>()));
    CHECK(!world.hasComponentByTypeId(e, typeId<Health>()));
}
