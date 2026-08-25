#pragma once

// include/p2p/domain/ice/ICECandidate.hpp

#include <cstdint>
#include <string>
#include <string_view>

namespace p2p {

enum class CandidateType : std::uint8_t {
    HOST             = 0,
    SERVER_REFLEXIVE = 1,
    PEER_REFLEXIVE   = 2,
    RELAYED          = 3,
};

enum class ICERole : std::uint8_t {
    CONTROLLING = 0,
    CONTROLLED  = 1,
};

enum class CandidatePairState : std::uint8_t {
    FROZEN      = 0,
    WAITING     = 1,
    IN_PROGRESS = 2,
    SUCCEEDED   = 3,
    FAILED      = 4,
};

enum class ICEAgentState : std::uint8_t {
    NEW        = 0,
    GATHERING  = 1,
    CHECKING   = 2,
    CONNECTED  = 3,
    COMPLETED  = 4,
    FAILED     = 5,
    CLOSED     = 6,
};

enum class ICEEvent : std::uint8_t {
    START_GATHERING    = 0,
    GATHERING_COMPLETE = 1,
    CHECKING_STARTED   = 2,
    PAIR_SUCCEEDED     = 3,
    ALL_FAILED         = 4,
    CLOSE              = 5,
};

struct ICECandidate {
    std::string   address;
    std::uint16_t port{0};
    CandidateType type{CandidateType::HOST};
    std::string   transport{"TCP"};
    std::uint32_t priority{0};
    std::string   foundation;

    ICECandidate() noexcept = default;
    ICECandidate(std::string addr, std::uint16_t p, CandidateType t, std::string tr = "TCP", std::uint32_t prio = 0, std::string f = "")
        : address{std::move(addr)}, port{p}, type{t}, transport{std::move(tr)}, priority{prio}, foundation{std::move(f)} {}

    bool operator==(const ICECandidate&) const noexcept = default;
};

struct ICECandidatePair {
    ICECandidate       localCandidate;
    ICECandidate       remoteCandidate;
    CandidatePairState state{CandidatePairState::FROZEN};
    std::uint64_t      priority{0};
    bool               nominated{false};

    ICECandidatePair() noexcept = default;
    ICECandidatePair(ICECandidate l, ICECandidate r, std::uint64_t prio = 0)
        : localCandidate{std::move(l)}, remoteCandidate{std::move(r)}, priority{prio} {}

    bool operator==(const ICECandidatePair&) const noexcept = default;
};

}  // namespace p2p
