// src/p2p/infrastructure/persistence/SqliteProfileRepository.cpp

#include "p2p/infrastructure/persistence/SqliteProfileRepository.hpp"
#include "p2p/common/Error.hpp"

#include <sqlite3.h>

namespace p2p {

Result<void> SqliteProfileRepository::save(const IdentityProfile& profile) {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("INSERT OR REPLACE INTO profile (id, alias) VALUES (1, ?);");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    (void)stmtRes->bindText(1, profile.alias);
    auto stepRes = stmtRes->step();
    pool_->release(std::move(conn));
    if (!stepRes.has_value()) return std::unexpected(stepRes.error());
    return {};
}

Result<IdentityProfile> SqliteProfileRepository::load() {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return std::unexpected(connRes.error());
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("SELECT alias FROM profile WHERE id = 1;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stmtRes.error());
    }

    auto stepRes = stmtRes->step();
    if (!stepRes.has_value()) {
        pool_->release(std::move(conn));
        return std::unexpected(stepRes.error());
    }

    if (!*stepRes) {
        pool_->release(std::move(conn));
        return std::unexpected(Error::make(ErrorCode::NotFound, "No profile found"));
    }

    const auto* aliasText = reinterpret_cast<const char*>(sqlite3_column_text(stmtRes->get(), 0));
    std::string alias = aliasText ? aliasText : "";

    pool_->release(std::move(conn));
    return IdentityProfile{alias};
}

bool SqliteProfileRepository::exists() {
    auto connRes = pool_->acquire();
    if (!connRes.has_value()) return false;
    auto conn = std::move(*connRes);

    auto stmtRes = conn->prepare("SELECT 1 FROM profile WHERE id = 1;");
    if (!stmtRes.has_value()) {
        pool_->release(std::move(conn));
        return false;
    }

    auto stepRes = stmtRes->step();
    pool_->release(std::move(conn));
    return stepRes.has_value() && *stepRes;
}

}  // namespace p2p
