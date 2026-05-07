// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "github/GitHubClient.h"

#include <QEventLoop>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTimer>
#include <stdexcept>

namespace kmm {

// ── ctor ──────────────────────────────────────────────────────────────────────
GitHubClient::GitHubClient(const QString& token) : m_token(token) {}

// ── helpers ───────────────────────────────────────────────────────────────────
QNetworkRequest GitHubClient::makeRequest(const QString& path) const {
    QUrl url(QString("%1%2").arg(API_BASE).arg(path));
    QNetworkRequest req(url);
    req.setRawHeader("Authorization", ("Bearer " + m_token).toUtf8());
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setRawHeader("X-GitHub-Api-Version", "2022-11-28");
    req.setRawHeader("User-Agent", "klipper-macro-manager/1.0");
    req.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
    return req;
}

void GitHubClient::checkStatus(QNetworkReply* reply) const {
    int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status < 200 || status >= 300) {
        QString body = QString::fromUtf8(reply->readAll()).left(512);
        throw std::runtime_error(
            QString("GitHub API error %1: %2").arg(status).arg(body).toStdString());
    }
}

QByteArray GitHubClient::send(const QString& method, const QString& path,
                              const std::optional<QJsonDocument>& body) {
    QNetworkRequest req = makeRequest(path);
    QNetworkReply* reply = nullptr;

    if (body) {
        QByteArray data = body->toJson(QJsonDocument::Compact);
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        if (method == "POST")
            reply = m_nam.post(req, data);
        else if (method == "PUT")
            reply = m_nam.put(req, data);
        else if (method == "PATCH")
            reply = m_nam.sendCustomRequest(req, "PATCH", data);
        else
            reply = m_nam.post(req, data);
    } else {
        reply = m_nam.get(req);
    }

    // Spin the event loop with a timeout.
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    QObject::connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    timeout.start(TIMEOUT_MS);
    loop.exec();

    if (!reply->isFinished()) {
        reply->abort();
        reply->deleteLater();
        throw std::runtime_error("GitHub API request timed out");
    }

    if (reply->error() != QNetworkReply::NoError) {
        std::string msg = reply->errorString().toStdString();
        reply->deleteLater();
        throw std::runtime_error("GitHub network error: " + msg);
    }

    checkStatus(reply);
    QByteArray data = reply->readAll();
    reply->deleteLater();
    return data;
}

QByteArray GitHubClient::get(const QString& path) {
    return send("GET", path);
}
QByteArray GitHubClient::post(const QString& path, const QJsonDocument& body) {
    return send("POST", path, body);
}
QByteArray GitHubClient::put(const QString& path, const QJsonDocument& body) {
    return send("PUT", path, body);
}
QByteArray GitHubClient::patch(const QString& path, const QJsonDocument& body) {
    return send("PATCH", path, body);
}

// ── sanitizeBranchName ────────────────────────────────────────────────────────
QString GitHubClient::sanitizeBranchName(const QString& name) {
    QString s = name.toLower();
    // Replace invalid chars with hyphens.
    s.replace(QRegularExpression(R"([\s\/@{}\^~\?\*\[\]\\|]+)"), "-");
    // Strip leading/trailing hyphens, dots, slashes.
    s.replace(QRegularExpression(R"(^[-./]+)"), "");
    s.replace(QRegularExpression(R"([-./]+$)"), "");
    // Collapse consecutive hyphens.
    s.replace(QRegularExpression("-+"), "-");
    if (s.isEmpty())
        s = "branch";
    return s;
}

} // namespace kmm
