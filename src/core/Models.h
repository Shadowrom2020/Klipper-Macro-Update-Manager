// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <QDateTime>
#include <QString>
#include <optional>

namespace kmm {

// ── Project ──────────────────────────────────────────────────────────────────
struct Project {
    int id{0};
    QString name;
    QString description;
    QString vendor;
    QString model;
    QDateTime createdAt;
    QDateTime lastModified;
};

// ── Macro ────────────────────────────────────────────────────────────────────
struct Macro {
    int id{0};
    int projectId{0};
    QString macroName;
    QString gcodeContent;
    QString sourceFile{"macros.cfg"};
    QString category;
    QString description;
    QString version{"1.0.0"};
    QDateTime createdAt;
    QDateTime modifiedAt;
};

// ── ValidationError ──────────────────────────────────────────────────────────
enum class ValidationSeverity { Error, Warning, Info };

struct ValidationError {
    QString ruleId;
    ValidationSeverity severity{ValidationSeverity::Error};
    QString message;
    std::optional<int> lineNumber;
};

// ── MacroTemplate ────────────────────────────────────────────────────────────
struct MacroTemplate {
    QString name;
    QString category;
    QString description;
    QString gcodeContent;
    QStringList tags;
};

// ── ManifestEntry ────────────────────────────────────────────────────────────
struct ManifestEntry {
    QString macroName;
    QString version{"1.0.0"};
    QString sourceFile{"macros.cfg"};
    QString file;
    QString category;
    QString description;
};

struct Manifest {
    QString manifestVersion{"1"};
    QString vendor;
    QString model;
    QDateTime updated;
    QList<ManifestEntry> macros;
};

// ── GitHub state ─────────────────────────────────────────────────────────────
struct GitHubState {
    int userId{0};
    QString username;
    QString targetRepo;
    QDateTime tokenExpiresAt;
    QDateTime lastAuthenticated;
};

// ── PR result ────────────────────────────────────────────────────────────────
struct PRResult {
    QString prUrl;
    int prNumber{0};
    QString branchName;
    bool isDraft{false};
};

} // namespace kmm
