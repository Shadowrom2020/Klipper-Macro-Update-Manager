// SPDX-FileCopyrightText: 2024-2026 Juergen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/ImportExport.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

namespace {

class ImportExportTest : public QObject {
    Q_OBJECT

  private slots:
    void importJson_readsMacro();
    void importJson_rejectsInvalidDocument();
    void importCfg_extractsMacros();
    void importFromDirectory_collectsByPattern();
    void exportCompiledCfg_groupsAndKeepsOrder();
    void exportCompiledCfg_commentsMultiLineDescription();
};

void ImportExportTest::importJson_readsMacro() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString path = dir.filePath("macro.json");
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
    QVERIFY(f.write(
                "{\"macro_name\":\"PRINT_START\",\"section_text\":\"[gcode_macro PRINT_START]\\ngcode:\\n  G28\",\"source_file_path\":\"macros.cfg\",\"version\":\"1.2.3\"}") >
            0);
    f.close();

    const auto macro = kmm::MacroImporter::importJson(path);
    QVERIFY(macro.has_value());
    QCOMPARE(macro->macroName, QString("PRINT_START"));
    QCOMPARE(macro->version, QString("1.2.3"));
}

void ImportExportTest::importJson_rejectsInvalidDocument() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString path = dir.filePath("bad.json");
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
    QVERIFY(f.write("{bad json") > 0);
    f.close();

    const auto macro = kmm::MacroImporter::importJson(path);
    QVERIFY(!macro.has_value());
}

void ImportExportTest::importCfg_extractsMacros() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString path = dir.filePath("bundle.cfg");
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
    const QByteArray data =
        "[gcode_macro PRINT_START]\n"
        "gcode:\n"
        "  G28\n"
        "  G1 X10 Y10 F6000\n"
        "\n"
        "[delayed_gcode COOL_DOWN]\n"
        "gcode:\n"
        "  M104 S0\n"
        "  M140 S0\n";
    QVERIFY(f.write(data) > 0);
    f.close();

    const auto macros = kmm::MacroImporter::importCfg(path);
    QCOMPARE(macros.size(), 2);
    QCOMPARE(macros[0].macroName, QString("PRINT_START"));
    QCOMPARE(macros[1].macroName, QString("COOL_DOWN"));
}

void ImportExportTest::importFromDirectory_collectsByPattern() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    QFile cfg(dir.filePath("a.cfg"));
    QVERIFY(cfg.open(QIODevice::WriteOnly | QIODevice::Text));
    QVERIFY(cfg.write("[gcode_macro A]\ngcode:\n  G28\n  G1 X1 Y1\n") > 0);
    cfg.close();

    QFile json(dir.filePath("b.json"));
    QVERIFY(json.open(QIODevice::WriteOnly | QIODevice::Text));
    QVERIFY(json.write("{\"macro_name\":\"B\",\"section_text\":\"[gcode_macro B]\\ngcode:\\n  G28\\n  G1 X2 Y2\"}") > 0);
    json.close();

    const auto cfgMacros = kmm::MacroImporter::importFromDirectory(dir.path(), "*.cfg");
    const auto jsonMacros = kmm::MacroImporter::importFromDirectory(dir.path(), "*.json");

    QCOMPARE(cfgMacros.size(), 1);
    QCOMPARE(jsonMacros.size(), 1);
    QCOMPARE(cfgMacros[0].macroName, QString("A"));
    QCOMPARE(jsonMacros[0].macroName, QString("B"));
}

void ImportExportTest::exportCompiledCfg_groupsAndKeepsOrder() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    kmm::Macro b;
    b.macroName = "B_MACRO";
    b.category = "Printing";
    b.gcodeContent = "[gcode_macro B_MACRO]\ngcode:\n  M117 B";

    kmm::Macro a;
    a.macroName = "A_MACRO";
    a.category = "Printing";
    a.gcodeContent = "[gcode_macro A_MACRO]\ngcode:\n  M117 A";

    const QString outPath = dir.filePath("compiled.cfg");
    QVERIFY(kmm::MacroExporter::exportCompiledCfg({b, a}, outPath, "ACME", "ModelX"));

    QFile out(outPath);
    QVERIFY(out.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString content = QString::fromUtf8(out.readAll());

    QVERIFY(content.contains("# Printer: ACME ModelX"));
    QVERIFY(content.contains("# Category: Printing"));
    // the order given (the user's order in the tree), not alphabetical
    QVERIFY(content.indexOf("B_MACRO") < content.indexOf("A_MACRO"));
}

void ImportExportTest::exportCompiledCfg_commentsMultiLineDescription() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    kmm::Macro m;
    m.macroName = "MULTI";
    m.category = "Printing";
    m.description = "First line\nSecond line\r\n\nFourth line";
    m.gcodeContent = "[gcode_macro MULTI]\ngcode:\n  M117 M";

    const QString outPath = dir.filePath("compiled.cfg");
    QVERIFY(kmm::MacroExporter::exportCompiledCfg({m}, outPath, {}, {}));

    QFile out(outPath);
    QVERIFY(out.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString content = QString::fromUtf8(out.readAll());

    QVERIFY(content.contains("# First line\n# Second line\n#\n# Fourth line\n"));
    // Every line before the macro section must be a comment or blank.
    const QString header = content.left(content.indexOf("[gcode_macro MULTI]"));
    for (const auto& line : header.split('\n')) {
        QVERIFY2(line.isEmpty() || line.startsWith('#'), qPrintable(line));
    }
}

} // namespace

QTEST_MAIN(ImportExportTest)
#include "import_export_test.moc"
