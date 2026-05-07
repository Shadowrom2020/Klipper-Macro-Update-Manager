// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "core/Models.h"
#include "persistence/Database.h"
#include <QString>
#include <optional>
#include <utility>

namespace kmm {

/// Token lifecycle manager. Mirrors GitHubAuthManager in Python.
/// Token is stored in the OS keyring; metadata (username, target_repo) in SQLite.
class GitHubAuthManager {
  public:
    static constexpr const char* DEFAULT_TARGET_REPO = "Shadowrom2020/FreeDi-Macro-Updates";
    static constexpr const char* TOKEN_KEY_PREFIX = "github-access-token";

    explicit GitHubAuthManager(Database& db);

    // ── Token storage ─────────────────────────────────────────────────────────
    /// Validate a PAT, then store it + user identity.
    /// Returns {userId, username}.
    std::pair<int, QString> storePersonalAccessToken(const QString& token,
                                                     const QString& targetRepo = {});

    /// Replace the current token.
    std::pair<int, QString> updatePersonalAccessToken(const QString& token,
                                                      const QString& targetRepo = {});

    /// Returns {token, username} if a valid entry exists, else nullopt.
    std::optional<std::pair<QString, QString>> getStoredToken();

    bool isAuthenticated();

    // ── Target repo ───────────────────────────────────────────────────────────
    QString getTargetRepo();
    void setTargetRepo(const QString& repo);

    // ── Token validation (network call) ───────────────────────────────────────
    /// Returns {userId, username}. Throws std::runtime_error on bad token.
    std::pair<int, QString> validateToken(const QString& token);

  private:
    static QString keyringKey(const QString& username);
    void storeToken(const QString& token, int userId, const QString& username, bool nonExpiring,
                    const QString& targetRepo);

    Database& m_db;
};

} // namespace kmm
