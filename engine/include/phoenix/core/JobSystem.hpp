#pragma once

#include "phoenix/core/Types.hpp"

#include <future>
#include <type_traits>

namespace phx {

// Simple thread pool used for asynchronous asset loading and background work.
class JobSystem {
public:
    // threadCount == 0 -> std::thread::hardware_concurrency().
    explicit JobSystem(u32 threadCount = 0);
    ~JobSystem();

    JobSystem(const JobSystem&) = delete;
    JobSystem& operator=(const JobSystem&) = delete;

    template <class Fn>
    auto submit(Fn&& fn) -> std::future<std::invoke_result_t<std::decay_t<Fn>>> {
        using Result = std::invoke_result_t<std::decay_t<Fn>>;
        auto task = std::make_shared<std::packaged_task<Result()>>(std::forward<Fn>(fn));
        std::future<Result> future = task->get_future();
        enqueue([task]() { (*task)(); });
        return future;
    }

    // Blocks until the queue is empty and all workers idle.
    void waitIdle();

    [[nodiscard]] u32 threadCount() const { return m_threadCount; }

private:
    void enqueue(std::function<void()> job);
    void workerLoop();

    struct Impl;
    Impl* m_impl = nullptr;
    u32 m_threadCount = 0;
};

} // namespace phx
