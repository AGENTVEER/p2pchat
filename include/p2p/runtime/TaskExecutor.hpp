#pragma once

#include <boost/asio.hpp>
#include <memory>
#include <vector>
#include <thread>
#include <functional>

namespace p2p::runtime {

class TaskExecutor {
public:
    explicit TaskExecutor(uint32_t threadCount = 4)
        : threadCount_(threadCount),
          workGuard_(boost::asio::make_work_guard(ioContext_)) {
        for (uint32_t i = 0; i < threadCount_; ++i) {
            threads_.emplace_back([this]() {
                ioContext_.run();
            });
        }
    }

    ~TaskExecutor() {
        shutdown();
    }

    TaskExecutor(const TaskExecutor&) = delete;
    TaskExecutor& operator=(const TaskExecutor&) = delete;

    void submit(std::function<void()> task) {
        boost::asio::post(ioContext_, std::move(task));
    }

    void shutdown() {
        if (!isShutdown_.exchange(true)) {
            workGuard_.reset();
            ioContext_.stop();
            for (auto& t : threads_) {
                if (t.joinable()) {
                    t.join();
                }
            }
            threads_.clear();
        }
    }

    [[nodiscard]] boost::asio::io_context& ioContext() noexcept {
        return ioContext_;
    }

private:
    uint32_t threadCount_;
    boost::asio::io_context ioContext_;
    boost::asio::executor_work_guard<boost::asio::io_context::executor_type> workGuard_;
    std::vector<std::thread> threads_;
    std::atomic<bool> isShutdown_{false};
};

} // namespace p2p::runtime
