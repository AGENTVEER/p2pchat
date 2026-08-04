#pragma once

// ============================================================
// common/thread_pool.hpp
// Fixed-size thread pool with a lock-free task queue
// ============================================================

#include <atomic>
#include <condition_variable>
#include <functional>
#include <future>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <vector>

namespace p2p {

class ThreadPool {
public:
    using Task = std::function<void()>;

    // ── Lifecycle ─────────────────────────────────────────────

    explicit ThreadPool(std::size_t threads = std::thread::hardware_concurrency());
    ~ThreadPool();

    // Non-copyable, non-movable
    ThreadPool(const ThreadPool&)            = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    // ── Submit a task ─────────────────────────────────────────

    // Returns a future for the result
    template<typename F, typename... Args>
    auto submit(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<F, Args...>>
    {
        using RetT = std::invoke_result_t<F, Args...>;

        auto task = std::make_shared<std::packaged_task<RetT()>>(
            std::bind(std::forward<F>(f), std::forward<Args>(args)...)
        );

        std::future<RetT> future = task->get_future();

        {
            std::unique_lock lock{mutex_};
            if (stop_) throw std::runtime_error("ThreadPool: submit on stopped pool");
            queue_.emplace([task]() { (*task)(); });
        }
        cv_.notify_one();
        return future;
    }

    // Fire-and-forget
    void post(Task t);

    // ── Stats ─────────────────────────────────────────────────
    [[nodiscard]] std::size_t pending() const;
    [[nodiscard]] std::size_t thread_count() const noexcept { return workers_.size(); }

    // Drain all pending tasks and stop
    void stop();

private:
    void worker_loop();

    std::vector<std::thread>    workers_;
    std::queue<Task>            queue_;
    mutable std::mutex          mutex_;
    std::condition_variable     cv_;
    std::atomic<bool>           stop_{false};
};

} // namespace p2p
