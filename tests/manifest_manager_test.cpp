// SPDX-FileCopyrightText: 2024-2026 Juergen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/ManifestManager.h"

#include <algorithm>
#include <QTemporaryDir>
#include <QtTest/QtTest>

namespace {

class ManifestManagerTest : public QObject {
    Q_OBJECT

  private slots:
    void createManifest_buildsEntries();
    void updateManifest_mergesByMacroName();
    void toJson_omitsEmptyOptionalFields();
    void fromJson_rejectsInvalidJson();
    void saveAndLoad_roundTrips();
};

void ManifestManagerTest::createManifest_buildsEntries() {
    kmm::Macro m;
    m.macroName = "PRINT_START";
    m.version = "2.0.0";
    m.sourceFile = "macros.cfg";
    m.category = "Printing";

    const auto manifest = kmm::ManifestManager::createManifest("ACME", "ModelX", {m});

    QCOMPARE(manifest.vendor, QString("ACME"));
    QCOMPARE(manifest.model, QString("ModelX"));
    QCOMPARE(manifest.manifestVersion, QString("1"));
    QCOMPARE(manifest.macros.size(), 1);
    QCOMPARE(manifest.macros[0].file, QString("ACME/ModelX/PRINT_START.macro"));
}

void ManifestManagerTest::updateManifest_mergesByMacroName() {
    kmm::Manifest existing;
    existing.vendor = "Old";
    existing.model = "OldModel";

    kmm::ManifestEntry oldEntry;
    oldEntry.macroName = "PRINT_START";
    oldEntry.version = "1.0.0";
    oldEntry.sourceFile = "macros.cfg";
    oldEntry.file = "Old/OldModel/PRINT_START.macro";
    existing.macros.append(oldEntry);

    kmm::Macro updated;
    updated.macroName = "PRINT_START";
    updated.version = "2.0.0";

    kmm::Macro added;
    added.macroName = "PRINT_END";

    const auto merged = kmm::ManifestManager::updateManifest(existing, {updated, added}, "ACME",
                                                             "ModelX");

    QCOMPARE(merged.macros.size(), 2);
    QVERIFY(std::any_of(merged.macros.begin(), merged.macros.end(), [](const kmm::ManifestEntry& e) {
        return e.macroName == "PRINT_START" && e.version == "2.0.0";
    }));
    QVERIFY(std::any_of(merged.macros.begin(), merged.macros.end(), [](const kmm::ManifestEntry& e) {
        return e.macroName == "PRINT_END";
    }));
}

void ManifestManagerTest::toJson_omitsEmptyOptionalFields() {
    kmm::Manifest manifest;
    manifest.manifestVersion = "1";
    manifest.vendor = "ACME";
    manifest.model = "ModelX";
    manifest.updated = QDateTime::fromString("2026-01-02T03:04:05Z", Qt::ISODate);

    kmm::ManifestEntry entry;
    entry.macroName = "PRINT_START";
    entry.file = "ACME/ModelX/PRINT_START.macro";
    entry.category = "";
    entry.description = "";
    manifest.macros.append(entry);

    const auto json = QString::fromUtf8(kmm::ManifestManager::toJson(manifest));

    QVERIFY(json.contains("\"macro_name\": \"PRINT_START\""));
    QVERIFY(!json.contains("\"category\""));
    QVERIFY(!json.contains("\"description\""));
}

void ManifestManagerTest::fromJson_rejectsInvalidJson() {
    const auto parsed = kmm::ManifestManager::fromJson("not-json");

    QVERIFY(!parsed.has_value());
}

void ManifestManagerTest::saveAndLoad_roundTrips() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    kmm::Manifest manifest;
    manifest.manifestVersion = "1";
    manifest.vendor = "ACME";
    manifest.model = "ModelX";
    manifest.updated = QDateTime::currentDateTimeUtc();

    kmm::ManifestEntry entry;
    entry.macroName = "PRINT_START";
    entry.version = "1.2.3";
    entry.sourceFile = "macros.cfg";
    entry.file = "ACME/ModelX/PRINT_START.macro";
    entry.category = "Printing";
    entry.description = "Demo";
    manifest.macros.append(entry);

    const QString filePath = dir.filePath("manifest.json");
    QVERIFY(kmm::ManifestManager::saveToFile(manifest, filePath));

    const auto loaded = kmm::ManifestManager::loadFromFile(filePath);
    QVERIFY(loaded.has_value());
    QCOMPARE(loaded->vendor, QString("ACME"));
    QCOMPARE(loaded->model, QString("ModelX"));
    QCOMPARE(loaded->macros.size(), 1);
    QCOMPARE(loaded->macros[0].macroName, QString("PRINT_START"));
}

} // namespace

QTEST_MAIN(ManifestManagerTest)
#include "manifest_manager_test.moc"
