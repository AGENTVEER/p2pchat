// ============================================================
// network/io_context_pool.cpp
// Boost.Asio io_context pool implementation
// ============================================================

#include "network/io_context_pool.hpp"

#include <stdexcept>

namespace p2p::network {

IoContextPool::IoContextPool(std::size_t threads) {
    if (threads == 0) {
        threads = std::max(2u, std::thread::hardware_concurrency());
    }

    contexts_.reserve(threads);
    guards_.reserve(threads);

    for (std::size_t i = 0; i < threads; ++i) {
        auto ctx = std::make_unique<IoCtx>();
        guards_.push_back(std::make_unique<WorkGuard>(ctx->get_executor()));
        contexts_.push_back(std::move(ctx));
    }
}

IoContextPool::~IoContextPool() {
    stop();
}

void IoContextPool::run() {
    threads_.reserve(contexts_.size());
    for (auto& ctx : contexts_) {
        threads_.emplace_back([&ctx]() {
            ctx->run();
        });
    }
}

void IoContextPool::stop() {
    // Release all work guards so io_context::run() can return
    guards_.clear();

    for (auto& ctx : contexts_) {
        ctx->stop();
    }

    for (auto& t : threads_) {
        if (t.joinable()) t.join();
    }
    threads_.clear();
}

IoContextPool::IoCtx& IoContextPool::next_context() {
    std::size_t idx = next_idx_.fetch_add(1, std::memory_order_relaxed)
                      % contexts_.size();
    return *contexts_[idx];
}

boost::asio::strand<IoContextPool::IoCtx::executor_type>
IoContextPool::make_strand() {
    return boost::asio::make_strand(next_context());
}

} // namespace p2p::network
