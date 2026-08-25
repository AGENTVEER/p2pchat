#pragma once

// src/p2p/infrastructure/networking/ice/ICEStateMachine.hpp

#include "p2p/domain/ice/ICECandidate.hpp"

namespace p2p {

class ICEStateMachine {
public:
    explicit ICEStateMachine(ICERole role = ICERole::CONTROLLING) noexcept
        : role_{role}, current_{ICEAgentState::NEW} {}

    void transition(ICEEvent event) noexcept;
    [[nodiscard]] ICEAgentState state() const noexcept { return current_; }
    [[nodiscard]] ICERole       role() const noexcept { return role_; }

private:
    ICERole       role_{ICERole::CONTROLLING};
    ICEAgentState current_{ICEAgentState::NEW};
};

}  // namespace p2p
