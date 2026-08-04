#pragma once

// ============================================================
// nat/nat_traversal.hpp
// ICE-inspired NAT traversal:
//   - Candidate gathering (host, server-reflexive, relay)
//   - UDP hole punching
//   - Connectivity checks (STUN Binding Request pairs)
//   - Candidate prioritization (RFC 5245)
//   - TURN relay fallback
//   - Keepalive on established paths
// ============================================================

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include <boost/asio/awaitable.hpp>
#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/udp.hpp>
#include <boost/asio/steady_timer.hpp>

#include "common/types.hpp"
#include "common/config.hpp"
#include "nat/stun_client.hpp"

namespace p2p::nat {

// ── Candidate type ────────────────────────────────────────────
enum class CandidateType : uint8_t {
    Host             = 0,   // directly reachable
    ServerReflexive  = 1,   // STUN-discovered external address
    Relay            = 2,   // TURN relay
    PeerReflexive    = 3    // discovered during connectivity check
};

std::string_view to_string(CandidateType t) noexcept;

// ── ICE candidate ─────────────────────────────────────────────
struct IceCandidate {
    CandidateType  type;
    std::string    foundation;    // uniquely identifies this candidate
    std::string    ip;
    uint16_t       port{0};
    uint32_t       priority{0};  // RFC 5245 priority formula
    std::string    transport{"UDP"};
    std::string    related_addr; // for srflx/relay: base address

    // Compute priority per RFC 5245 §4.1.2.1
    static uint32_t compute_priority(CandidateType type,
                                     uint16_t component,
                                     uint16_t local_pref);
};

// ── Candidate pair ────────────────────────────────────────────
enum class PairState : uint8_t {
    Waiting    = 0,
    InProgress = 1,
    Succeeded  = 2,
    Failed     = 3,
    Frozen     = 4
};

struct CandidatePair {
    IceCandidate local;
    IceCandidate remote;
    PairState    state{PairState::Frozen};
    uint64_t     pair_priority{0};
    bool         nominated{false};
};

// ── NAT traversal result ──────────────────────────────────────
struct TraversalResult {
    bool               success{false};
    std::string        local_ip;
    uint16_t           local_port{0};
    std::string        remote_ip;
    uint16_t           remote_port{0};
    CandidateType      path_type{CandidateType::Host};
    std::string        failure_reason;
};

// ── Callbacks ─────────────────────────────────────────────────
using OnTraversalDone = std::function<void(TraversalResult)>;

class NatTraversal {
public:
    NatTraversal(boost::asio::io_context& ioc,
                 const Config& cfg,
                 std::shared_ptr<spdlog::logger> logger);
    ~NatTraversal();

    // ── Candidate gathering ───────────────────────────────────
    // Returns all local candidates (host + srflx + relay if available)
    boost::asio::awaitable<std::vector<IceCandidate>> gather_candidates();

    // ── Connectivity check / hole punching ───────────────────
    // Given our candidates and the remote peer's candidates,
    // attempt to establish a direct UDP path.
    boost::asio::awaitable<TraversalResult> establish(
        const std::vector<IceCandidate>& local_candidates,
        const std::vector<IceCandidate>& remote_candidates,
        bool                             is_controlling);

    // ── Keepalive ─────────────────────────────────────────────
    void start_keepalive(const TraversalResult& path);
    void stop_keepalive();

    // ── External address (STUN) ───────────────────────────────
    [[nodiscard]] std::optional<MappedAddress> external_address() const;

private:
    // Gather host candidates from all network interfaces
    std::vector<IceCandidate> gather_host_candidates();

    // Gather server-reflexive candidate via STUN
    boost::asio::awaitable<std::optional<IceCandidate>>
    gather_srflx_candidate();

    // Gather relay candidate via TURN
    boost::asio::awaitable<std::optional<IceCandidate>>
    gather_relay_candidate();

    // Sort and pair candidates
    std::vector<CandidatePair> form_check_list(
        const std::vector<IceCandidate>& local,
        const std::vector<IceCandidate>& remote);

    // Run a connectivity check on one candidate pair
    boost::asio::awaitable<bool> check_pair(
        CandidatePair& pair,
        boost::asio::ip::udp::socket& sock);

    // UDP hole punch (simultaneous open)
    boost::asio::awaitable<bool> udp_hole_punch(
        const IceCandidate& local,
        const IceCandidate& remote,
        boost::asio::ip::udp::socket& sock);

    boost::asio::io_context&        ioc_;
    const Config&                   cfg_;
    std::shared_ptr<spdlog::logger> logger_;

    std::optional<MappedAddress>    external_addr_;
    boost::asio::steady_timer       keepalive_timer_;
    std::optional<boost::asio::ip::udp::endpoint> keepalive_target_;
    std::unique_ptr<boost::asio::ip::udp::socket> keepalive_sock_;
    std::atomic<bool>               keepalive_running_{false};
};

} // namespace p2p::nat
