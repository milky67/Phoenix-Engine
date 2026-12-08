#include "TestHarness.hpp"

#include "phoenix/core/Scheduler.hpp"
#include "phoenix/events/Event.hpp"
#include "phoenix/memory/HandlePool.hpp"

using namespace phx;

TEST_CASE("scheduler/fixed timestep accumulation") {
    Scheduler scheduler;
    scheduler.setFixedTimestep(0.01f);
    int fixedSteps = 0;
    int updates = 0;
    int renders = 0;
    scheduler.addCallback(FramePhase::FixedUpdate, [&](f32 dt) {
        ++fixedSteps;
        CHECK_NEAR(dt, 0.01f, 1e-6f);
    });
    scheduler.addCallback(FramePhase::Update, [&](f32) { ++updates; });
    scheduler.addCallback(FramePhase::Render, [&](f32) { ++renders; });

    scheduler.tick(0.05f);
    CHECK_EQ(fixedSteps, 5);
    CHECK_EQ(updates, 1);
    CHECK_EQ(renders, 1);
    CHECK_EQ(scheduler.frameCount(), u64{1});

    // Leftover time carries over to the next tick.
    scheduler.tick(0.005f);
    CHECK_EQ(fixedSteps, 5);
    scheduler.tick(0.005f);
    CHECK_EQ(fixedSteps, 6);
}

TEST_CASE("scheduler/priority ordering") {
    Scheduler scheduler;
    std::vector<int> order;
    scheduler.addCallback(FramePhase::Update, [&](f32) { order.push_back(1); }, 0);
    scheduler.addCallback(FramePhase::Update, [&](f32) { order.push_back(2); }, 10);
    scheduler.addCallback(FramePhase::Update, [&](f32) { order.push_back(3); }, 5);
    scheduler.run(FramePhase::Update, 0.016f);
    CHECK_EQ(order.size(), usize{3});
    CHECK_EQ(order[0], 2);
    CHECK_EQ(order[1], 3);
    CHECK_EQ(order[2], 1);
}

TEST_CASE("handle pool/create destroy and stale handles") {
    HandlePool<int> pool;
    auto a = pool.create(42);
    auto b = pool.create(7);
    CHECK_EQ(pool.size(), usize{2});
    CHECK(pool.get(a) != nullptr);
    CHECK_EQ(*pool.get(a), 42);

    CHECK(pool.destroy(a));
    CHECK(pool.get(a) == nullptr);
    CHECK(pool.get(b) != nullptr);

    auto c = pool.create(99); // reuses a's slot with a new generation
    CHECK_EQ(c.index, a.index);
    CHECK(c.generation != a.generation);
    CHECK(pool.get(a) == nullptr);
    CHECK_EQ(*pool.get(c), 99);
    CHECK_EQ(pool.size(), usize{2});

    CHECK(!pool.destroy(a)); // stale handle cannot destroy
    pool.clear();
    CHECK_EQ(pool.size(), usize{0});
}

TEST_CASE("handle pool/iteration") {
    HandlePool<int> pool;
    for (int i = 0; i < 5; ++i) pool.create(i);
    int sum = 0;
    pool.each([&](auto, int& value) { sum += value; });
    CHECK_EQ(sum, 10);
}

TEST_CASE("event/bus subscribe emit unsubscribe") {
    struct Ping : TypedEvent<Ping> {
        explicit Ping(int v = 0) : value(v) {}
        int value = 0;
    };
    struct Other : TypedEvent<Other> {};

    EventBus bus;
    int received = 0;
    const auto id = bus.subscribe<Ping>([&](const Ping& e) {
        received += e.value;
        return false;
    });
    int others = 0;
    bus.subscribe<Other>([&](const Other&) {
        ++others;
        return false;
    });

    bus.emit(Ping{2});
    bus.emit(Ping{3});
    bus.emit(Other{});
    CHECK_EQ(received, 5);
    CHECK_EQ(others, 1);

    CHECK(bus.unsubscribe(id));
    bus.emit(Ping{100});
    CHECK_EQ(received, 5);
}

TEST_CASE("event/consumed events stop propagation") {
    struct Stop : TypedEvent<Stop> {};
    EventBus bus;
    int later = 0;
    bus.subscribe<Stop>([](const Stop&) { return true; });
    bus.subscribe<Stop>([&](const Stop&) {
        ++later;
        return false;
    });
    CHECK(bus.emit(Stop{}));
    CHECK_EQ(later, 0);
}

TEST_CASE("event/polymorphic dispatch") {
    struct Base : TypedEvent<Base> {};
    struct Derived : Base {};
    EventBus bus;
    int baseCalls = 0;
    bus.subscribe<Base>([&](const Base&) {
        ++baseCalls;
        return false;
    });
    // Derived carries Base's type id through the typed event base.
    const Derived d;
    bus.emit(static_cast<const Event&>(d));
    CHECK_EQ(baseCalls, 1);
}
