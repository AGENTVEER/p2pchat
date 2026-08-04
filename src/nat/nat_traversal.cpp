// ============================================================
// nat/nat_traversal.cpp
// ICE-inspired NAT traversal implementation
// ============================================================

#include "nat/nat_traversal.hpp"

#include <algorithm>
#include <cstring>
#include <stdexcept>

#ifdef _WIN32
#  include <winsock2.h>
#  include <ws2tcpip.h>
#  include <iphlpapi.h>
#  pragma comment(lib, "iphlpapi.lib")
#else
#  include <arpa/inet.h>
#  include <ifaddrs.h>
#  include <net/if.h>
#  include <netinet/in.h>
#endif

#include <boost/asio/co_spawn.hpp>
#include <boost/asio/detached.hpp>
#include <boost/asio/steady_timer.hpp>
#include <boost/asio/use_awaitable.hpp>

#include <spdlog/spdlog.h>
#include "common/config.hpp"

namespace p2p::nat {

using boost::asio::awaitable;
using boost::asio::use_awaitable;
namespace asio = boost::asio;
using udp      = asio::ip::udp;

std::string_view to_string(CandidateType t) noexcept {
    switch (t) {
        case CandidateType::Host:            return "host";
        case CandidateType::ServerReflexive: return "srflx";
        case CandidateType::Relay:           return "relay";
        case CandidateType::PeerReflexive:   return "prflx";
    }
    return "unknown";
}

// ── RFC 5245 priority formula ─────────────────────────────────
// priority = 2^24 × type_pref + 2^8 × local_pref + (256 - component_id)

uint32_t IceCandidate::compute_priority(CandidateType type,
                                         uint16_t       component,
                                         uint16_t       local_pref)
{
    uint32_t type_pref = 0;
    switch (type) {
        case CandidateType::Host:            type_pref = 126; break;
        case CandidateType::PeerReflexive:   type_pref = 110; break;
        case CandidateType::ServerReflexive: type_pref =  100; break;
        case CandidateType::Relay:           type_pref =  0;  break;
    }
    return (type_pref << 24)
         | (static_cast<uint32_t>(local_pref) << 8)
         | (256u - component);
}

// ── Constructor ───────────────────────────────────────────────

NatTraversal::NatTraversal(asio::io_context& ioc,
                           const Config&      cfg,
                           std::shared_ptr<spdlog::logger> logger)
    : ioc_(ioc)
    , cfg_(cfg)
    , logger_(std::move(logger))
    , keepalive_timer_(ioc)
{}

NatTraversal::~NatTraversal() {
    stop_keepalive();
}

// ── Gather host candidates ────────────────────────────────────

std::vector<IceCandidate> NatTraversal::gather_host_candidates() {
    std::vector<IceCandidate> candidates;
    uint16_t local_pref = 65535;

#ifdef _WIN32
    // Windows: use GetAdaptersAddresses
    ULONG buf_len = 15000;
    std::vector<uint8_t> buf(buf_len);
    PIP_ADAPTER_ADDRESSES addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());

    DWORD ret = GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST |
        GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
        nullptr, addrs, &buf_len);

    if (ret == ERROR_BUFFER_OVERFLOW) {
        buf.resize(buf_len);
        addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
        ret = GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST |
            GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
            nullptr, addrs, &buf_len);
    }

    if (ret == NO_ERROR) {
        for (auto* a = addrs; a; a = a->Next) {
            for (auto* ua = a->FirstUnicastAddress; ua; ua = ua->Next) {
                if (ua->Address.lpSockaddr->sa_family == AF_INET) {
                    auto* sin = reinterpret_cast<sockaddr_in*>(ua->Address.lpSockaddr);
                    char ip_str[INET_ADDRSTRLEN];
                    inet_ntop(AF_INET, &sin->sin_addr, ip_str, sizeof(ip_str));

                    std::string ip(ip_str);
                    if (ip == "127.0.0.1") continue;

                    IceCandidate c;
                    c.type      = CandidateType::Host;
                    c.ip        = ip;
                    c.port      = cfg_.udp_port;
                    c.priority  = IceCandidate::compute_priority(
                        CandidateType::Host, 1, local_pref--);
                    c.foundation = "host-" + ip;
                    candidates.push_back(c);
                }
            }
        }
    }
#else
    // POSIX: use getifaddrs
    struct ifaddrs* ifap = nullptr;
    if (getifaddrs(&ifap) != 0) {
        logger_->error("gather_host_candidates: getifaddrs failed");
        return candidates;
    }

    for (auto* ifa = ifap; ifa; ifa = ifa->ifa_next) {
        if (!ifa->ifa_addr) continue;
        if (ifa->ifa_addr->sa_family != AF_INET) continue;
        if (!(ifa->ifa_flags & IFF_UP)) continue;
        if (ifa->ifa_flags & IFF_LOOPBACK) continue;

        auto* sin = reinterpret_cast<sockaddr_in*>(ifa->ifa_addr);
        char ip_str[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &sin->sin_addr, ip_str, sizeof(ip_str));

        IceCandidate c;
        c.type      = CandidateType::Host;
        c.ip        = ip_str;
        c.port      = cfg_.udp_port;
        c.priority  = IceCandidate::compute_priority(
            CandidateType::Host, 1, local_pref--);
        c.foundation = std::string("host-") + ifa->ifa_name;
        candidates.push_back(c);
    }
    freeifaddrs(ifap);
#endif

    return candidates;
}

// ── Gather STUN server-reflexive candidate ────────────────────

awaitable<std::optional<IceCandidate>>
NatTraversal::gather_srflx_candidate() {
    if (cfg_.stun_server.empty()) co_return std::nullopt;

    StunClient stun(ioc_, cfg_.stun_server, cfg_.stun_port, logger_);
    auto mapped = co_await stun.discover();

    if (!mapped) {
        logger_->warn("NatTraversal: STUN discover failed");
        co_return std::nullopt;
    }

    external_addr_ = mapped;

    IceCandidate c;
    c.type      = CandidateType::ServerReflexive;
    c.ip        = mapped->ip;
    c.port      = mapped->port;
    c.priority  = IceCandidate::compute_priority(
        CandidateType::ServerReflexive, 1, 65535);
    c.foundation = "srflx-" + mapped->ip;
    c.related_addr = cfg_.listen_host + ":" + std::to_string(cfg_.udp_port);
    co_return c;
}

// ── Gather relay candidate (TURN) ────────────────────────────

awaitable<std::optional<IceCandidate>>
NatTraversal::gather_relay_candidate() {
    if (cfg_.turn_server.empty()) co_return std::nullopt;

    // Full TURN Allocate Request is complex; simplified version:
    // In production this would implement RFC 5766 TURN protocol
    logger_->info("NatTraversal: TURN relay not yet fully implemented; skipping");
    co_return std::nullopt;
}

// ── Gather all candidates ─────────────────────────────────────

awaitable<std::vector<IceCandidate>> NatTraversal::gather_candidates() {
    std::vector<IceCandidate> candidates;

    // 1. Host candidates
    auto host = gather_host_candidates();
    candidates.insert(candidates.end(), host.begin(), host.end());

    // 2. Server-reflexive (STUN)
    auto srflx = co_await gather_srflx_candidate();
    if (srflx) candidates.push_back(*srflx);

    // 3. Relay (TURN)
    auto relay = co_await gather_relay_candidate();
    if (relay) candidates.push_back(*relay);

    logger_->info("NatTraversal: gathered {} candidates", candidates.size());
    for (auto& c : candidates) {
        logger_->debug("  candidate: type={} {}:{} prio={}",
                       to_string(c.type), c.ip, c.port, c.priority);
    }

    co_return candidates;
}

// ── Form candidate pair list ──────────────────────────────────

std::vector<CandidatePair> NatTraversal::form_check_list(
    const std::vector<IceCandidate>& local,
    const std::vector<IceCandidate>& remote)
{
    std::vector<CandidatePair> pairs;
    for (auto& l : local) {
        for (auto& r : remote) {
            if (l.transport != r.transport) continue;

            CandidatePair pair;
            pair.local   = l;
            pair.remote  = r;
            // RFC 5245 pair priority: G = controlling, D = controlled
            uint64_t g = l.priority;
            uint64_t d = r.priority;
            pair.pair_priority = (std::min(g, d) << 32)
                               + 2 * std::max(g, d)
                               + (g > d ? 1 : 0);
            pair.state = PairState::Frozen;
            pairs.push_back(pair);
        }
    }

    std::sort(pairs.begin(), pairs.end(),
        [](const CandidatePair& a, const CandidatePair& b) {
            return a.pair_priority > b.pair_priority;
        });

    // Unfreeze first pair in each foundation
    for (auto& p : pairs) {
        if (p.state == PairState::Frozen) {
            p.state = PairState::Waiting;
            break;
        }
    }

    return pairs;
}

// ── UDP hole punch ────────────────────────────────────────────

awaitable<bool> NatTraversal::udp_hole_punch(
    const IceCandidate& local,
    const IceCandidate& remote,
    udp::socket& sock)
{
    udp::endpoint target(asio::ip::make_address(remote.ip), remote.port);

    // Send 5 hole-punch packets
    static const uint8_t PUNCH_PAYLOAD[] = { 'H', 'O', 'L', 'E' };
    for (int i = 0; i < 5; ++i) {
        boost::system::error_code ec;
        sock.send_to(asio::buffer(PUNCH_PAYLOAD), target, 0, ec);

        asio::steady_timer delay(ioc_);
        delay.expires_after(std::chrono::milliseconds{100});
        co_await delay.async_wait(use_awaitable);
    }

    // Listen for a response for 2 seconds
    uint8_t buf[64]{};
    udp::endpoint recv_ep;

    for (int attempt = 0; attempt < 20; ++attempt) {
        boost::system::error_code ec;
        std::size_t n = sock.receive_from(asio::buffer(buf), recv_ep, 0, ec);
        if (!ec && n >= 4) {
            if (recv_ep.address().to_string() == remote.ip) {
                logger_->info("NatTraversal: UDP hole punch succeeded: {}:{}",
                              remote.ip, remote.port);
                co_return true;
            }
        }
        asio::steady_timer t(ioc_);
        t.expires_after(std::chrono::milliseconds{100});
        co_await t.async_wait(use_awaitable);
    }
    co_return false;
}

// ── Connectivity check on one pair ───────────────────────────

awaitable<bool> NatTraversal::check_pair(CandidatePair& pair,
                                          udp::socket& sock)
{
    pair.state = PairState::InProgress;
    bool ok = co_await udp_hole_punch(pair.local, pair.remote, sock);
    pair.state = ok ? PairState::Succeeded : PairState::Failed;
    co_return ok;
}

// ── Establish a connection ────────────────────────────────────

awaitable<TraversalResult> NatTraversal::establish(
    const std::vector<IceCandidate>& local_candidates,
    const std::vector<IceCandidate>& remote_candidates,
    bool is_controlling)
{
    TraversalResult result;

    auto check_list = form_check_list(local_candidates, remote_candidates);

    udp::socket sock(ioc_, udp::v4());
    sock.non_blocking(true);

    for (auto& pair : check_list) {
        bool ok = co_await check_pair(const_cast<CandidatePair&>(pair), sock);
        if (ok) {
            result.success     = true;
            result.local_ip    = pair.local.ip;
            result.local_port  = pair.local.port;
            result.remote_ip   = pair.remote.ip;
            result.remote_port = pair.remote.port;
            result.path_type   = pair.remote.type;
            logger_->info("NatTraversal: path established {}:{} → {}:{} ({})",
                          result.local_ip, result.local_port,
                          result.remote_ip, result.remote_port,
                          to_string(result.path_type));
            co_return result;
        }
    }

    result.failure_reason = "All candidate pairs failed";
    logger_->warn("NatTraversal: all candidate pairs failed");
    co_return result;
}

// ── Keepalive ─────────────────────────────────────────────────

void NatTraversal::start_keepalive(const TraversalResult& path) {
    if (!path.success) return;
    keepalive_running_ = true;

    keepalive_target_ = udp::endpoint(
        asio::ip::make_address(path.remote_ip), path.remote_port);
    keepalive_sock_ = std::make_unique<udp::socket>(ioc_, udp::v4());

    // Periodic keepalive packets
    auto send_keepalive = [this]() -> awaitable<void> {
        static const uint8_t KA[] = { 'K', 'A' };
        while (keepalive_running_) {
            keepalive_timer_.expires_after(std::chrono::seconds{15});
            co_await keepalive_timer_.async_wait(use_awaitable);
            if (!keepalive_running_) break;

            boost::system::error_code ec;
            keepalive_sock_->send_to(
                asio::buffer(KA), *keepalive_target_, 0, ec);
        }
    };

    asio::co_spawn(ioc_, send_keepalive(), asio::detached);
}

void NatTraversal::stop_keepalive() {
    keepalive_running_ = false;
    keepalive_timer_.cancel();
}

std::optional<MappedAddress> NatTraversal::external_address() const {
    return external_addr_;
}

} // namespace p2p::nat
