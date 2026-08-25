#pragma once

// src/p2p/composition/NodeRuntime.hpp

#include "p2p/composition/NodeBuilder.hpp"
#include "p2p/common/Result.hpp"

#include <atomic>
#include <thread>
#include <vector>

namespace p2p {

class NodeRuntime {
public:
    explicit NodeRuntime(NodeConfig config) noexcept;
    ~NodeRuntime();

    NodeRuntime(const NodeRuntime&) = delete;
    NodeRuntime& operator=(const NodeRuntime&) = delete;

    [[nodiscard]] Result<void> start();
    void                       stop();
    [[nodiscard]] bool         isRunning() const noexcept { return running_; }

    [[nodiscard]] NodeComponents& components() noexcept { return components_; }
    [[nodiscard]] const NodeComponents& components() const noexcept { return components_; }

private:
    NodeConfig      config_;
    NodeComponents  components_;
    std::atomic<bool> running_{false};

    boost::asio::io_context          ioCtx_;
    std::vector<std::thread>         ioThreads_;
    std::unique_ptr<boost::asio::io_context::work> ioWork_;
};

}  // namespace p2p
