// src/p2p/application/events/TaskExecutor.cpp

#include "p2p/application/events/TaskExecutor.hpp"

namespace p2p {

TaskExecutor::TaskExecutor(std::uint32_t threadCount) {
    if (threadCount == 0) threadCount = 1;
    workers_.reserve(threadCount);

    for (std::uint32_t i = 0; i < threadCount; ++i) {
        workers_.emplace_back([this] {
            while (true) {
                std::function<void()> task;
                {
                    std::unique_lock lock(mutex_);
                    cv_.wait(lock, [this] { return stopping_ || !tasks_.empty(); });

                    if (stopping_ && tasks_.empty()) {
                        break;
                    }

                    task = std::move(tasks_.front());
                    tasks_.pop();
                }

                if (task) {
                    try {
                        task();
                    } catch (...) {
                        // Exception isolation: prevent worker thread termination
                    }
                }
            }
        });
    }
}

TaskExecutor::~TaskExecutor() {
    shutdown();
}

void TaskExecutor::submit(std::function<void()> task) {
    {
        std::lock_guard lock(mutex_);
        if (stopping_) return;
        tasks_.push(std::move(task));
    }
    cv_.notify_one();
}

void TaskExecutor::shutdown() {
    {
        std::lock_guard lock(mutex_);
        if (stopping_) return;
        stopping_ = true;
    }
    cv_.notify_all();

    for (auto& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
    workers_.clear();
}

}  // namespace p2p
