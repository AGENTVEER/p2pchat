// src/p2p/infrastructure/networking/ice/ICEStateMachine.cpp

#include "p2p/infrastructure/networking/ice/ICEStateMachine.hpp"

namespace p2p {

void ICEStateMachine::transition(ICEEvent event) noexcept {
    switch (current_) {
        case ICEAgentState::NEW:
            if (event == ICEEvent::START_GATHERING) current_ = ICEAgentState::GATHERING;
            else if (event == ICEEvent::CLOSE)      current_ = ICEAgentState::CLOSED;
            break;
        case ICEAgentState::GATHERING:
            if (event == ICEEvent::GATHERING_COMPLETE || event == ICEEvent::CHECKING_STARTED)
                current_ = ICEAgentState::CHECKING;
            else if (event == ICEEvent::ALL_FAILED) current_ = ICEAgentState::FAILED;
            else if (event == ICEEvent::CLOSE)      current_ = ICEAgentState::CLOSED;
            break;
        case ICEAgentState::CHECKING:
            if (event == ICEEvent::PAIR_SUCCEEDED)  current_ = ICEAgentState::CONNECTED;
            else if (event == ICEEvent::ALL_FAILED) current_ = ICEAgentState::FAILED;
            else if (event == ICEEvent::CLOSE)      current_ = ICEAgentState::CLOSED;
            break;
        case ICEAgentState::CONNECTED:
            if (event == ICEEvent::PAIR_SUCCEEDED)  current_ = ICEAgentState::COMPLETED;
            else if (event == ICEEvent::ALL_FAILED) current_ = ICEAgentState::FAILED;
            else if (event == ICEEvent::CLOSE)      current_ = ICEAgentState::CLOSED;
            break;
        case ICEAgentState::COMPLETED:
            if (event == ICEEvent::CLOSE)           current_ = ICEAgentState::CLOSED;
            break;
        case ICEAgentState::FAILED:
            if (event == ICEEvent::CLOSE)           current_ = ICEAgentState::CLOSED;
            break;
        case ICEAgentState::CLOSED:
            break;
    }
}

}  // namespace p2p
