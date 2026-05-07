// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "github/GitHubAuthManager.h"
#include "github/GitHubClient.h"
#include "platform/Keyring.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <sqlite3.h>
#include <stdexcept>

namespace kmm {

// ── helpers ───────────────────────────────────────────────────────────────────
static void execDb(sqlite3* db, const QString& sql) {
    char* err = nullptr;
    sqlite3_exec(db, sql.toUtf8().constData(), nullptr, nullptr, &err);
    if (err) {
        std::string msg(err);
        sqlite3_free(err);
        throw std::runtime_error(msg);
    }
}

static sqlite3_stmt* prepDb(sqlite3* db, const char* sql) {
    sqlite3_stmt* s = nullptr;
    sqlite3_prepare_v2(db, sql, -1, &s, nullptr);
    return s;
}

static QString colTxt(sqlite3_stmt* s, int col) {
    const unsigned char* t = sqlite3_column_text(s, col);
    return t ? QString::fromUtf8(reinterpret_cast<const char*>(t)) : QString{};
}

// ── ctor ──────────────────────────────────────────────────────────────────────
GitHubAuthManager::GitHubAuthManager(Database& db) : m_db(db) {}

QString GitHubAuthManager::keyringKey(const QString& username) {
    return QString("%1:%2").arg(TOKEN_KEY_PREFIX).arg(username);
}

// ── validateToken ─────────────────────────────────────────────────────────────
std::pair<int, QString> GitHubAuthManager::validateToken(const QString& token) {
    // Construct a temporary client just for the validation call.
    GitHubClient client(token);
    QByteArray body = client.get("/user");
    QJsonDocument doc = QJsonDocument::fromJson(body);
    if (doc.isNull() || !doc.isObject())
        throw std::runtime_error("Failed to read GitHub user information");

    QJsonObject obj = doc.object();
    int userId = obj["id"].toInt();
    QString username = obj["login"].toString();
    if (userId == 0 || username.isEmpty())
        throw std::runtime_error("Failed to read GitHub user identity");
    return {userId, username};
}

// ── storeToken (private) ──────────────────────────────────────────────────────
void GitHubAuthManager::storeToken(const QString& token, int userId, const QString& username,
                                   bool /*nonExpiring*/, const QString& targetRepo) {
    // 1. Remove old secrets for any previous username.
    auto* listStmt = prepDb(m_db.handle(), "SELECT username FROM github_state");
    QStringList oldNames;
    while (sqlite3_step(listStmt) == SQLITE_ROW) {
        QString n = colTxt(listStmt, 0);
        if (!n.isEmpty() && n != username)
            oldNames.append(n);
    }
    sqlite3_finalize(listStmt);
    for (const auto& n : oldNames)
        Keyring::deletePassword(keyringKey(n));

    // 2. Store the new token in the OS keyring.
    Keyring::setPassword(keyringKey(username), token);

    // 3. Persist metadata (not the token itself) in SQLite.
    QString repoToStore = targetRepo.isEmpty() ? getTargetRepo() : targetRepo;
    execDb(m_db.handle(), "DELETE FROM github_state");
    auto* ins = prepDb(
        m_db.handle(),
        "INSERT OR REPLACE INTO github_state"
        " (user_id, username, access_token, target_repo, token_expires_at, last_authenticated)"
        " VALUES (?,?,NULL,?,NULL,CURRENT_TIMESTAMP)");
    sqlite3_bind_int(ins, 1, userId);
    sqlite3_bind_text(ins, 2, username.toUtf8().constData(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(ins, 3, repoToStore.toUtf8().constData(), -1, SQLITE_TRANSIENT);
    sqlite3_step(ins);
    sqlite3_finalize(ins);
}

// ── public API ────────────────────────────────────────────────────────────────
std::pair<int, QString> GitHubAuthManager::storePersonalAccessToken(const QString& token,
                                                                    const QString& targetRepo) {
    auto [userId, username] = validateToken(token);
    storeToken(token, userId, username, true, targetRepo);
    return {userId, username};
}

std::pair<int, QString> GitHubAuthManager::updatePersonalAccessToken(const QString& token,
                                                                     const QString& targetRepo) {
    QString repo = targetRepo.isEmpty() ? getTargetRepo() : targetRepo;
    return storePersonalAccessToken(token, repo);
}

std::optional<std::pair<QString, QString>> GitHubAuthManager::getStoredToken() {
    auto* stmt = prepDb(m_db.handle(), "SELECT username FROM github_state LIMIT 1");
    QString username;
    if (sqlite3_step(stmt) == SQLITE_ROW)
        username = colTxt(stmt, 0);
    sqlite3_finalize(stmt);
    if (username.isEmpty())
        return std::nullopt;

    auto pw = Keyring::getPassword(keyringKey(username));
    if (!pw)
        return std::nullopt;
    return std::make_pair(*pw, username);
}

bool GitHubAuthManager::isAuthenticated() {
    return getStoredToken().has_value();
}

QString GitHubAuthManager::getTargetRepo() {
    auto* stmt = prepDb(m_db.handle(), "SELECT target_repo FROM github_state LIMIT 1");
    QString repo;
    if (sqlite3_step(stmt) == SQLITE_ROW)
        repo = colTxt(stmt, 0);
    sqlite3_finalize(stmt);
    return repo.isEmpty() ? DEFAULT_TARGET_REPO : repo;
}

void GitHubAuthManager::setTargetRepo(const QString& repo) {
    auto* stmt = prepDb(m_db.handle(), "UPDATE github_state SET target_repo=?");
    sqlite3_bind_text(stmt, 1, repo.toUtf8().constData(), -1, SQLITE_TRANSIENT);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

} // namespace kmm
