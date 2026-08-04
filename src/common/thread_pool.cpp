// ============================================================
// common/thread_pool.cpp
// ThreadPool implementation
// ============================================================

#include "common/thread_pool.hpp"

namespace p2p {

ThreadPool::ThreadPool(std::size_t threads) {
    if (threads == 0) {
        threads = std::max(1u, std::thread::hardware_concurrency());
    }
    workers_.reserve(threads);
    for (std::size_t i = 0; i < threads; ++i) {
        workers_.emplace_back([this] { worker_loop(); });
    }
}

ThreadPool::~ThreadPool() {
    stop();
}

void ThreadPool::post(Task t) {
    {
        std::unique_lock lock{mutex_};
        if (stop_) return;
        queue_.emplace(std::move(t));
    }
    cv_.notify_one();
}

std::size_t ThreadPool::pending() const {
    std::unique_lock lock{mutex_};
    return queue_.size();
}

void ThreadPool::stop() {
    {
        std::unique_lock lock{mutex_};
        stop_ = true;
    }
    cv_.notify_all();
    for (auto& w : workers_) {
        if (w.joinable()) w.join();
    }
    workers_.clear();
}

void ThreadPool::worker_loop() {
    while (true) {
        Task task;
        {
            std::unique_lock lock{mutex_};
            cv_.wait(lock, [this] { return stop_ || !queue_.empty(); });

            if (stop_ && queue_.empty()) return;

            task = std::move(queue_.front());
            queue_.pop();
        }
        task();
    }
}

} // namespace p2p
