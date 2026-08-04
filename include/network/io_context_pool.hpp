#pragma once

// ============================================================
// network/io_context_pool.hpp
// A pool of Boost.Asio io_contexts for multi-threaded async I/O.
// Uses a round-robin strategy to distribute handlers across contexts.
// ============================================================

#include <atomic>
#include <cstddef>
#include <memory>
#include <thread>
#include <vector>

#include <boost/asio/io_context.hpp>
#include <boost/asio/executor_work_guard.hpp>
#include <boost/asio/strand.hpp>

namespace p2p::network {

class IoContextPool {
public:
    using IoCtx        = boost::asio::io_context;
    using WorkGuard    = boost::asio::executor_work_guard<IoCtx::executor_type>;

    // threads: number of io_contexts (default = hardware concurrency)
    explicit IoContextPool(std::size_t threads = 0);
    ~IoContextPool();

    // Non-copyable, non-movable
    IoContextPool(const IoContextPool&)            = delete;
    IoContextPool& operator=(const IoContextPool&) = delete;

    // Start all threads
    void run();

    // Signal stop and join all threads
    void stop();

    // Get the next io_context (round-robin)
    [[nodiscard]] IoCtx& next_context();

    // Get a strand on the next io_context
    [[nodiscard]] boost::asio::strand<IoCtx::executor_type> make_strand();

    [[nodiscard]] std::size_t size() const noexcept { return contexts_.size(); }

private:
    std::vector<std::unique_ptr<IoCtx>>      contexts_;
    std::vector<std::unique_ptr<WorkGuard>>  guards_;
    std::vector<std::thread>                 threads_;
    std::atomic<std::size_t>                 next_idx_{0};
};

} // namespace p2p::network
