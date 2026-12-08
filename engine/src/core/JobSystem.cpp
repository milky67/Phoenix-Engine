#include "phoenix/core/JobSystem.hpp"

#include "phoenix/core/Log.hpp"

#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace phx {

struct JobSystem::Impl {
    std::mutex mutex;
    std::condition_variable cv;
    std::condition_variable idleCv;
    std::deque<std::function<void()>> queue;
    std::vector<std::thread> workers;
    bool stop = false;
    u32 active = 0;
};

JobSystem::JobSystem(u32 threadCount) {
    u32 count = threadCount;
    if (count == 0) count = std::thread::hardware_concurrency();
    count = count == 0 ? 1 : count;
    m_threadCount = count;
    m_impl = new Impl();
    m_impl->workers.reserve(count);
    for (u32 i = 0; i < count; ++i) m_impl->workers.emplace_back([this] { workerLoop(); });
}

JobSystem::~JobSystem() {
    {
        std::lock_guard lock(m_impl->mutex);
        m_impl->stop = true;
    }
    m_impl->cv.notify_all();
    for (auto& worker : m_impl->workers)
        if (worker.joinable()) worker.join();
    delete m_impl;
}

void JobSystem::enqueue(std::function<void()> job) {
    {
        std::lock_guard lock(m_impl->mutex);
        m_impl->queue.push_back(std::move(job));
    }
    m_impl->cv.notify_one();
}

void JobSystem::workerLoop() {
    while (true) {
        std::function<void()> job;
        {
            std::unique_lock lock(m_impl->mutex);
            m_impl->cv.wait(lock, [this] { return m_impl->stop || !m_impl->queue.empty(); });
            if (m_impl->stop && m_impl->queue.empty()) return;
            job = std::move(m_impl->queue.front());
            m_impl->queue.pop_front();
            ++m_impl->active;
        }
        job();
        {
            std::lock_guard lock(m_impl->mutex);
            --m_impl->active;
            if (m_impl->queue.empty() && m_impl->active == 0) m_impl->idleCv.notify_all();
        }
    }
}

void JobSystem::waitIdle() {
    std::unique_lock lock(m_impl->mutex);
    m_impl->idleCv.wait(lock, [this] { return m_impl->queue.empty() && m_impl->active == 0; });
}

} // namespace phx
