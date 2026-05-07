// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/ManifestManager.h"

#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

namespace kmm {

// ── conversion helpers ────────────────────────────────────────────────────────
static ManifestEntry entryFromMacro(const Macro& m, const QString& vendor, const QString& model) {
    ManifestEntry e;
    e.macroName = m.macroName;
    e.version = m.version.isEmpty() ? "1.0.0" : m.version;
    e.sourceFile = m.sourceFile.isEmpty() ? "macros.cfg" : m.sourceFile;
    e.file = QString("%1/%2/%3.macro").arg(vendor, model, m.macroName);
    e.category = m.category;
    e.description = m.description;
    return e;
}

// Escape a string value for JSON output.
static QString jsonStr(const QString& s) {
    QString out = s;
    out.replace('\\', "\\\\")
        .replace('"', "\\\"")
        .replace('\n', "\\n")
        .replace('\r', "\\r")
        .replace('\t', "\\t");
    return '"' + out + '"';
}

static ManifestEntry entryFromJson(const QJsonObject& obj) {
    ManifestEntry e;
    e.macroName = obj["macro_name"].toString();
    e.version = obj.value("version").toString("1.0.0");
    e.sourceFile = obj.value("source_file").toString("macros.cfg");
    e.file = obj.value("file").toString();
    e.category = obj.value("category").toString();
    e.description = obj.value("description").toString();
    return e;
}

// ── ManifestManager ───────────────────────────────────────────────────────────
Manifest ManifestManager::createManifest(const QString& vendor, const QString& model,
                                         const QList<Macro>& macros) {
    Manifest mf;
    mf.manifestVersion = MANIFEST_VERSION;
    mf.vendor = vendor;
    mf.model = model;
    mf.updated = QDateTime::currentDateTimeUtc();
    for (const auto& m : macros)
        mf.macros.append(entryFromMacro(m, vendor, model));
    return mf;
}

Manifest ManifestManager::updateManifest(const Manifest& existing, const QList<Macro>& newMacros,
                                         const QString& vendor, const QString& model) {
    // Build name → entry map from the existing manifest.
    QHash<QString, ManifestEntry> map;
    for (const auto& e : existing.macros)
        map[e.macroName] = e;

    for (const auto& m : newMacros)
        map[m.macroName] = entryFromMacro(m, vendor, model);

    Manifest updated = existing;
    updated.macros.clear();
    for (const auto& e : map)
        updated.macros.append(e);
    updated.updated = QDateTime::currentDateTimeUtc();
    return updated;
}

QByteArray ManifestManager::toJson(const Manifest& manifest) {
    // Produce output identical to the legacy Python implementation:
    //   json.dump(manifest, f, indent=2)
    // Key order is preserved (not alphabetical) and indentation is 2 spaces.

    // Timestamp: ISO 8601 with milliseconds padded to 6 digits to match Python's
    // datetime.isoformat() microsecond format, e.g. "2026-05-08T12:34:56.123000Z".
    const QString ts = manifest.updated.toUTC().toString("yyyy-MM-ddTHH:mm:ss.zzz") + "000Z";

    QString out;
    out += "{\n";
    out += "  \"manifest_version\": " + jsonStr(manifest.manifestVersion) + ",\n";
    out += "  \"vendor\": " + jsonStr(manifest.vendor) + ",\n";
    out += "  \"model\": " + jsonStr(manifest.model) + ",\n";
    out += "  \"updated\": \"" + ts + "\",\n";
    out += "  \"macros\": [\n";

    for (int i = 0; i < manifest.macros.size(); ++i) {
        const auto& e = manifest.macros[i];
        const bool last = (i == manifest.macros.size() - 1);

        // Build entry lines – match legacy field order exactly.
        QStringList lines;
        lines << "      \"macro_name\": " + jsonStr(e.macroName);
        lines << "      \"version\": " + jsonStr(e.version);
        lines << "      \"source_file\": " + jsonStr(e.sourceFile);
        lines << "      \"file\": " + jsonStr(e.file);
        if (!e.category.isEmpty())
            lines << "      \"category\": " + jsonStr(e.category);
        if (!e.description.isEmpty())
            lines << "      \"description\": " + jsonStr(e.description);

        out += "    {\n";
        for (int j = 0; j < lines.size(); ++j)
            out += lines[j] + (j < lines.size() - 1 ? ",\n" : "\n");
        out += last ? "    }\n" : "    },\n";
    }

    out += "  ]\n";
    out += "}";
    return out.toUtf8();
}

std::optional<Manifest> ManifestManager::fromJson(const QByteArray& data) {
    QJsonParseError err;
    auto doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return std::nullopt;

    QJsonObject root = doc.object();
    Manifest mf;
    mf.manifestVersion = root.value("manifest_version").toString(MANIFEST_VERSION);
    mf.vendor = root["vendor"].toString();
    mf.model = root["model"].toString();
    mf.updated = QDateTime::fromString(root["updated"].toString(), Qt::ISODate);

    for (const QJsonValue& v : root["macros"].toArray())
        mf.macros.append(entryFromJson(v.toObject()));

    return mf;
}

std::optional<Manifest> ManifestManager::loadFromFile(const QString& filePath) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly))
        return std::nullopt;
    return fromJson(f.readAll());
}

bool ManifestManager::saveToFile(const Manifest& manifest, const QString& filePath) {
    QFile f(filePath);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(toJson(manifest));
    return true;
}

} // namespace kmm
