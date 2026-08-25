// src/p2p/composition/NodeRuntime.cpp

#include "p2p/composition/NodeRuntime.hpp"

#include <spdlog/spdlog.h>

namespace p2p {

NodeRuntime::NodeRuntime(NodeConfig config) noexcept
    : config_{std::move(config)} {}

NodeRuntime::~NodeRuntime() {
    stop();
}

Result<void> NodeRuntime::start() {
    if (running_.exchange(true)) {
        return {}; // already running
    }

    // Build all components
    auto buildRes = NodeBuilder{}.withConfig(config_).build();
    if (!buildRes.has_value()) {
        running_ = false;
        return std::unexpected(buildRes.error());
    }
    components_ = std::move(*buildRes);

    // Start listening for inbound TCP connections
    auto listenRes = components_.connectionManager->startListening(config_.listenPort, Transport::TCP);
    if (!listenRes.has_value()) {
        spdlog::warn("NodeRuntime: TCP listener failed to start on port {}: {}",
                     config_.listenPort, listenRes.error().message);
    } else {
        spdlog::info("NodeRuntime: listening on port {}", config_.listenPort);
    }

    // Keep Asio io_context alive
    ioWork_ = std::make_unique<boost::asio::io_context::work>(ioCtx_);

    std::uint32_t ioThreads = std::max(1u, config_.threadCount / 2);
    ioThreads_.reserve(ioThreads);
    for (std::uint32_t i = 0; i < ioThreads; ++i) {
        ioThreads_.emplace_back([this] {
            ioCtx_.run();
        });
    }

    spdlog::info("NodeRuntime: started ({} IO threads)", ioThreads);
    return {};
}

void NodeRuntime::stop() {
    if (!running_.exchange(false)) return;

    spdlog::info("NodeRuntime: shutting down");

    if (components_.connectionManager) {
        components_.connectionManager->stop();
    }

    if (components_.executor) {
        components_.executor->shutdown();
    }

    // Stop Asio
    ioWork_.reset();
    ioCtx_.stop();

    for (auto& t : ioThreads_) {
        if (t.joinable()) t.join();
    }
    ioThreads_.clear();

    spdlog::info("NodeRuntime: stopped");
}

}  // namespace p2p
