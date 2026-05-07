// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <QByteArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QString>
#include <QUrl>
#include <functional>
#include <optional>
#include <stdexcept>

namespace kmm {

/// Thin synchronous wrapper around QNetworkAccessManager for GitHub REST API calls.
/// All methods block (event-loop spin) until the reply is finished.
/// Call from a non-GUI thread or use GitHubAuthManager / PRWorkflow worker threads.
class GitHubClient {
  public:
    static constexpr const char* API_BASE = "https://api.github.com";
    static constexpr int TIMEOUT_MS = 15000;

    explicit GitHubClient(const QString& token);

    /// HTTP GET. Throws std::runtime_error on network failure or non-2xx status.
    QByteArray get(const QString& path);

    /// HTTP POST with JSON body. Returns response body.
    QByteArray post(const QString& path, const QJsonDocument& body);

    /// HTTP PUT with JSON body. Returns response body.
    QByteArray put(const QString& path, const QJsonDocument& body);

    /// HTTP PATCH with JSON body. Returns response body.
    QByteArray patch(const QString& path, const QJsonDocument& body);

    /// Sanitize a raw string into a valid Git branch name
    /// (mirrors GitHubManager.sanitize_branch_name).
    static QString sanitizeBranchName(const QString& name);

  private:
    QByteArray send(const QString& method, const QString& path,
                    const std::optional<QJsonDocument>& body = std::nullopt);

    QNetworkRequest makeRequest(const QString& path) const;
    void checkStatus(QNetworkReply* reply) const;

    QString m_token;
    // QNetworkAccessManager must live on the thread that creates it; callers are
    // responsible for constructing GitHubClient on the correct thread.
    QNetworkAccessManager m_nam;
};

} // namespace kmm
