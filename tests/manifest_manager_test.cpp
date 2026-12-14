// SPDX-FileCopyrightText: 2024-2026 Juergen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/MacroText.h"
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
    void createManifest_addsUpdaterFields();
    void createManifest_keepsVersionOfUnchangedPublishedMacro();
    void createManifest_bumpsVersionOfChangedPublishedMacro();
    void updateManifest_keepsOrder();
    void json_roundTripsUpdaterFields();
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
    QCOMPARE(manifest.manifestVersion, QString("2"));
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

void ManifestManagerTest::createManifest_addsUpdaterFields() {
    kmm::Macro m;
    m.macroName = "BOOT";
    m.gcodeContent = "# start\n[delayed_gcode BOOT]\ninitial_duration: 1\n";
    m.minFreedi = "3.00";

    const auto e = kmm::ManifestManager::createManifest("freedi", "x-max3", {m}).macros[0];

    QCOMPARE(e.type, QString("delayed_gcode"));
    QCOMPARE(e.minFreedi, QString("3.00"));
    QCOMPARE(e.checksum.size(), 64);
    QVERIFY(e.hasPreviousChecksums);
    QVERIFY(e.previousChecksums.isEmpty());
    QCOMPARE(e.file, QString("freedi/x-max3/BOOT.macro"));
}

void ManifestManagerTest::createManifest_keepsVersionOfUnchangedPublishedMacro() {
    kmm::Macro m;
    m.macroName = "A";
    m.gcodeContent = "[gcode_macro A]\ngcode:\n  G28\n";
    m.version = "2026-12-01";
    m.publishedChecksum = kmm::macro_text::checksum(m.gcodeContent); // repository = current text
    m.publishedVersion = "2026-12-01";
    m.previousChecksums = {"old"};

    const auto e = kmm::ManifestManager::createManifest("v", "m", {m}).macros[0];

    QCOMPARE(e.version, QString("2026-12-01"));
    QCOMPARE(e.previousChecksums, QStringList({"old"}));
}

void ManifestManagerTest::createManifest_bumpsVersionOfChangedPublishedMacro() {
    kmm::Macro m;
    m.macroName = "A";
    m.gcodeContent = "[gcode_macro A]\ngcode:\n  G28\n  G1 X1\n";
    m.version = "2026-12-01";
    m.publishedChecksum = "repo";
    m.publishedVersion = "2026-12-01";
    m.previousChecksums = {"old"};

    const auto e = kmm::ManifestManager::createManifest("v", "m", {m}).macros[0];

    QCOMPARE(e.version, QDateTime::currentDateTimeUtc().toString("yyyy-MM-dd"));
    QCOMPARE(e.previousChecksums, QStringList({"old", "repo"}));
}

void ManifestManagerTest::updateManifest_keepsOrder() {
    kmm::Manifest existing;
    for (const char* name : {"C", "A", "B"}) {
        kmm::ManifestEntry e;
        e.macroName = name;
        existing.macros.append(e);
    }
    kmm::Macro a;
    a.macroName = "A";
    kmm::Macro d;
    d.macroName = "D";

    const auto merged = kmm::ManifestManager::updateManifest(existing, {a, d}, "v", "m");

    QStringList names;
    for (const auto& e : merged.macros)
        names << e.macroName;
    QCOMPARE(names, QStringList({"C", "A", "B", "D"}));
}

void ManifestManagerTest::json_roundTripsUpdaterFields() {
    kmm::Manifest manifest;
    manifest.vendor = "freedi";
    manifest.model = "x-max3";
    manifest.updated = QDateTime::currentDateTimeUtc();
    kmm::ManifestEntry entry;
    entry.macroName = "BOOT";
    entry.type = "delayed_gcode";
    entry.minFreedi = "3.00";
    entry.checksum = "abc";
    entry.previousChecksums = {"x", "y"};
    entry.hasPreviousChecksums = true;
    manifest.macros.append(entry);
    kmm::ManifestEntry legacy;
    legacy.macroName = "OLD";
    manifest.macros.append(legacy);

    const QByteArray json = kmm::ManifestManager::toJson(manifest);
    QVERIFY(QJsonDocument::fromJson(json).isObject());
    const auto loaded = kmm::ManifestManager::fromJson(json);

    QVERIFY(loaded.has_value());
    QCOMPARE(loaded->manifestVersion, QString("2"));
    const auto& e = loaded->macros[0];
    QCOMPARE(e.type, QString("delayed_gcode"));
    QCOMPARE(e.minFreedi, QString("3.00"));
    QCOMPARE(e.checksum, QString("abc"));
    QCOMPARE(e.previousChecksums, QStringList({"x", "y"}));
    QVERIFY(e.hasPreviousChecksums);
    // "no field" stays "no field": the updater treats it differently from an empty list
    QVERIFY(!loaded->macros[1].hasPreviousChecksums);
    QVERIFY(!QString::fromUtf8(json).contains("\"min_freedi\": \"\""));
}

} // namespace

QTEST_MAIN(ManifestManagerTest)
#include "manifest_manager_test.moc"
