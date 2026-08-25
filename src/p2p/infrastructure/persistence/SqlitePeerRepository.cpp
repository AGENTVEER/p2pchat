// src/p2p/infrastructure/persistence/SqlitePeerRepository.cpp

#include "p2p/infrastructure/persistence/SqlitePeerRepository.hpp"
#include "p2p/common/Error.hpp"

#include <nlohmann/json.hpp>
#include <sqlite3.h>

namespace p2p {

namespace {

std::string endpointsToJson(const std::vector<PeerEndpoint>& endpoints) {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& ep : endpoints) {
        std::string tr = "TCP";
        if (ep.transport == Transport::UDP) tr = "UDP";
        else if (ep.transport == Transport::QUIC) tr = "QUIC";
        arr.push_back({
            {"address", ep.address},
            {"port", ep.port},
            {"transport", tr}
        });
    }
    return arr.dump();
}

std::vector<PeerEndpoint> jsonToEndpoints(const std::string& str) {
    std::vector<PeerEndpoint> res;
    try {
        auto arr = nlohmann::json::parse(str);
        if (arr.is_array()) {
            for (const auto& item : arr) {
                std::string addr = item.value("address", "");
                std::uint16_t port = item.value("port", static_cast<std::uint16_t>(0));
                std::string trStr = item.value("transport", "TCP");
                Transport tr = Transport::TCP;
                if (trStr == "UDP") tr = Transport::UDP;
                else if (trStr == "QUIC") tr = Transport::QUIC;
                res.emplace_back(addr, port, tr);
            }
        }
    } catch (...) {}
    return res;
}

PeerRecord parsePeerRow(sqlite3_stmt* raw) {
    PeerRecord rec;
    const auto* peerIdBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 0));
    std::copy_n(peerIdBlob, 20, rec.peerId.value.begin());

    const auto* pubKeyBlob = static_cast<const std::byte*>(sqlite3_column_blob(raw, 1));
    std::copy_n(pubKeyBlob, 32, rec.publicKey.value.begin());

    const auto* aliasText = reinterpret_cast<const char*>(sqlite3_column_text(raw, 2));
    if (aliasText) rec.alias = aliasText;

    const auto* epText = reinterpret_cast<const char*>(sqlite3_column_text(raw, 3));
    if (epText) rec.endpoints = jsonToEndpoints(epText);

    rec.lastSeen = Timestamp{sqlite3_column_int64(raw, 4)};
    rec.failCount = sqlite3_column_int(raw, 5);
    return rec;
}

}  // namespace

Result<void> SqlitePeerRepository::save(const PeerRecord& rec) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "INSERT OR REPLACE INTO peers (peer_id, public_key, alias, endpoints, last_seen, fail_count) "
        "VALUES (?, ?, ?, ?, ?, ?);"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto& stmt = *stmtRes;
    (void)stmt.bindBlob(1, rec.peerId.value.data(), rec.peerId.value.size());
    (void)stmt.bindBlob(2, rec.publicKey.value.data(), rec.publicKey.value.size());
    (void)stmt.bindText(3, rec.alias);
    (void)stmt.bindText(4, endpointsToJson(rec.endpoints));
    (void)stmt.bindInt64(5, rec.lastSeen.epochMs);
    (void)stmt.bindInt(6, rec.failCount);

    auto stepRes = stmt.step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<PeerRecord> SqlitePeerRepository::getById(const PeerId& id) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "SELECT peer_id, public_key, alias, endpoints, last_seen, fail_count FROM peers WHERE peer_id = ?;"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto& stmt = *stmtRes;
    (void)stmt.bindBlob(1, id.value.data(), id.value.size());

    auto stepRes = stmt.step();
    if (!stepRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stepRes.error());
    }

    if (!*stepRes) {
        pool_->release(std::move(conn));
        return std::unexpected(Error::make(ErrorCode::NotFound, "Peer not found: " + id.toHex()));
    }

    PeerRecord rec = parsePeerRow(stmt.get());
    pool_->release(std::move(conn));
    return rec;
}

Result<std::vector<PeerRecord>> SqlitePeerRepository::listAll() {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare(
        "SELECT peer_id, public_key, alias, endpoints, last_seen, fail_count FROM peers ORDER BY last_seen DESC;"
    );
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    std::vector<PeerRecord> list;
    auto& stmt = *stmtRes;
    while (true) {
        auto stepRes = stmt.step();
        if (!stepRes.has_value()) {
            pool_->release(std::move(conn));
            return std::unexpected(stepRes.error());
        }
        if (!*stepRes) break;
        list.push_back(parsePeerRow(stmt.get()));
    }

    pool_->release(std::move(conn));
    return list;
}

Result<void> SqlitePeerRepository::deleteById(const PeerId& id) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("DELETE FROM peers WHERE peer_id = ?;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindBlob(1, id.value.data(), id.value.size());
    auto stepRes = stmtRes->step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<void> SqlitePeerRepository::incrementFailCount(const PeerId& id) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("UPDATE peers SET fail_count = fail_count + 1 WHERE peer_id = ?;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindBlob(1, id.value.data(), id.value.size());
    auto stepRes = stmtRes->step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<void> SqlitePeerRepository::resetFailCount(const PeerId& id) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("UPDATE peers SET fail_count = 0, last_seen = ? WHERE peer_id = ?;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindInt64(1, Timestamp::now().epochMs);
    (void)stmtRes->bindBlob(2, id.value.data(), id.value.size());
    auto stepRes = stmtRes->step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<int> SqlitePeerRepository::deleteStale(std::int64_t olderThanMs) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("DELETE FROM peers WHERE last_seen < ?;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindInt64(1, olderThanMs);
    auto stepRes = stmtRes->step();
    int changes = sqlite3_changes(conn->get());
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return changes;
}

}  // namespace p2p
