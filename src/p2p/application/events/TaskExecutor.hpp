#pragma once

// src/p2p/application/events/TaskExecutor.hpp

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

namespace p2p {

/// Thread pool with bounded/unbounded work queue and clean shutdown lifecycle.
class TaskExecutor {
public:
    explicit TaskExecutor(std::uint32_t threadCount = 4);
    ~TaskExecutor();

    TaskExecutor(const TaskExecutor&) = delete;
    TaskExecutor& operator=(const TaskExecutor&) = delete;

    void submit(std::function<void()> task);
    void shutdown();

private:
    std::vector<std::thread>          workers_;
    std::queue<std::function<void()>> tasks_;
    std::mutex                        mutex_;
    std::condition_variable           cv_;
    bool                              stopping_{false};
};

}  // namespace p2p
