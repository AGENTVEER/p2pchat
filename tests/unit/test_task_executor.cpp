// tests/unit/test_task_executor.cpp

#include <gtest/gtest.h>
#include "p2p/application/events/TaskExecutor.hpp"

#include <atomic>
#include <chrono>
#include <mutex>
#include <vector>

namespace p2p::tests {

TEST(TaskExecutor, RunsSubmittedTasks) {
    TaskExecutor exec{4};
    std::atomic<int> count{0};

    for (int i = 0; i < 100; ++i) {
        exec.submit([&count] { count.fetch_add(1, std::memory_order_relaxed); });
    }

    exec.shutdown();
    EXPECT_EQ(count.load(), 100);
}

TEST(TaskExecutor, HandlesThrownExceptionsGracefully) {
    TaskExecutor exec{2};
    std::atomic<int> count{0};

    exec.submit([] { throw std::runtime_error("test exception"); });
    exec.submit([&count] { count.fetch_add(1); });

    exec.shutdown();
    EXPECT_EQ(count.load(), 1);
}

TEST(TaskExecutor, ShutdownIdempotent) {
    TaskExecutor exec{2};
    exec.shutdown();
    exec.shutdown(); // Should not crash
}

TEST(TaskExecutor, TasksRunConcurrently) {
    TaskExecutor exec{4};
    std::atomic<int> concurrentPeak{0};
    std::atomic<int> running{0};
    std::mutex m;

    for (int i = 0; i < 8; ++i) {
        exec.submit([&] {
            int cur = running.fetch_add(1) + 1;
            int prev = concurrentPeak.load();
            while (cur > prev) {
                concurrentPeak.compare_exchange_weak(prev, cur);
                prev = concurrentPeak.load();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds{20});
            running.fetch_sub(1);
        });
    }

    exec.shutdown();
    EXPECT_GT(concurrentPeak.load(), 1); // at least 2 ran in parallel
}

}  // namespace p2p::tests
