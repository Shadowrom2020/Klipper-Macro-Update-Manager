// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <QDateTime>
#include <QString>
#include <QStringList>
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
    /// Lowest FreeDi version the text works with ("3.00"); empty for any.
    QString minFreedi;
    /// Position in the project tree (within its category) and in the manifest.
    int sortOrder{0};
    /// State of the macro in the repository as last synced or published. Needed to carry
    /// previous_checksums and to give a changed text a new version, also for a ZIP export.
    QString publishedChecksum;
    QString publishedVersion;
    QStringList previousChecksums;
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
    /// "gcode_macro" or "delayed_gcode" (field "type").
    QString type{"gcode_macro"};
    QString minFreedi;
    QString checksum;
    /// Earlier official checksums. hasPreviousChecksums tells "empty list" from "no field":
    /// the updater only trusts the list when the field is present.
    QStringList previousChecksums;
    bool hasPreviousChecksums{false};
};

struct Manifest {
    QString manifestVersion{"2"};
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
