// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "Models.h"
#include <QList>
#include <QString>
#include <optional>

namespace kmm {

class ManifestManager {
  public:
    /// 2: entries carry type, checksum_sha256, previous_checksums and min_freedi.
    static constexpr const char* MANIFEST_VERSION = "2";

    static Manifest createManifest(const QString& vendor, const QString& model,
                                   const QList<Macro>& macros);

    static Manifest updateManifest(const Manifest& existing, const QList<Macro>& newMacros,
                                   const QString& vendor, const QString& model);

    static std::optional<Manifest> loadFromFile(const QString& filePath);
    static bool saveToFile(const Manifest& manifest, const QString& filePath);

    /// Serialize to a compact JSON string (no trailing newline).
    static QByteArray toJson(const Manifest& manifest);

    /// Parse from a JSON byte array.
    static std::optional<Manifest> fromJson(const QByteArray& data);
};

} // namespace kmm
