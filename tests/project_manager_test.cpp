// SPDX-FileCopyrightText: 2024-2026 Juergen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/ProjectManager.h"

#include <QTemporaryDir>
#include <QtTest/QtTest>

namespace {

class ProjectManagerTest : public QObject {
    Q_OBJECT

  private slots:
    void projectCrud_andDuplicateName();
    void macroCrud_andDuplicateNamePerProject();
    void metadataValidation_enforcesLimits();
    void categoryGuessing_appliesToUncategorizedMacros();
    void deletingProject_cascadesToMacros();
    void noOpUpdates_andMissingRows();
    void categories_areTrimmedAndSorted();
    void categoryGuessing_returnsEmptyForBlankOrUnknown();
};

void ProjectManagerTest::projectCrud_andDuplicateName() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    kmm::Database db(dir.filePath("db.sqlite"));
    kmm::ProjectManager pm(db);

    const int id = pm.createProject("A", "desc", "Vendor", "Model");
    QVERIFY(id > 0);

    const auto loaded = pm.getProject(id);
    QVERIFY(loaded.has_value());
    QCOMPARE(loaded->name, QString("A"));

    QVERIFY(pm.updateProject(id, QString("B"), QString("new")));
    const auto updated = pm.getProject(id);
    QVERIFY(updated.has_value());
    QCOMPARE(updated->name, QString("B"));

    bool duplicateThrown = false;
    try {
        pm.createProject("B", "x", "Vendor", "Model");
    } catch (const std::runtime_error&) {
        duplicateThrown = true;
    }
    QVERIFY(duplicateThrown);

    QVERIFY(pm.deleteProject(id));
    QVERIFY(!pm.getProject(id).has_value());
}

void ProjectManagerTest::macroCrud_andDuplicateNamePerProject() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    kmm::Database db(dir.filePath("db.sqlite"));
    kmm::ProjectManager pm(db);

    const int p1 = pm.createProject("P1", "desc", "Vendor", "Model");
    const int p2 = pm.createProject("P2", "desc", "Vendor", "Model");

    const int m1 = pm.createMacro(p1, "PRINT_START", "[gcode_macro PRINT_START]\ngcode:\n  G28",
                                  "macros.cfg", "Printing", "desc", "1.0.0");
    QVERIFY(m1 > 0);

    bool duplicateThrown = false;
    try {
        pm.createMacro(p1, "PRINT_START", "[gcode_macro PRINT_START]\ngcode:\n  G28");
    } catch (const std::runtime_error&) {
        duplicateThrown = true;
    }
    QVERIFY(duplicateThrown);

    const int m2 = pm.createMacro(p2, "PRINT_START", "[gcode_macro PRINT_START]\ngcode:\n  G28");
    QVERIFY(m2 > 0);

    QVERIFY(pm.updateMacro(m1, QString("[gcode_macro PRINT_START]\ngcode:\n  M117 updated"),
                           QString("alt.cfg"), QString("Calibrations"), QString("updated"),
                           QString("2.0.0")));

    const auto updated = pm.getMacro(m1);
    QVERIFY(updated.has_value());
    QCOMPARE(updated->sourceFile, QString("alt.cfg"));
    QCOMPARE(updated->category, QString("Calibrations"));
    QCOMPARE(updated->version, QString("2.0.0"));

    QVERIFY(pm.deleteMacro(m2));
    QVERIFY(!pm.getMacro(m2).has_value());
}

void ProjectManagerTest::metadataValidation_enforcesLimits() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    kmm::Database db(dir.filePath("db.sqlite"));
    kmm::ProjectManager pm(db);
    const int projectId = pm.createProject("P1", "desc", "Vendor", "Model");

    const QString longCategory(256, 'a');
    bool categoryThrown = false;
    try {
        pm.createMacro(projectId, "PRINT_START", "[gcode_macro PRINT_START]\ngcode:\n  G28",
                       "macros.cfg", longCategory, "", "1.0.0");
    } catch (const std::runtime_error&) {
        categoryThrown = true;
    }
    QVERIFY(categoryThrown);

    const QString longDescription(65536, 'd');
    bool descThrown = false;
    try {
        pm.createMacro(projectId, "PRINT_END", "[gcode_macro PRINT_END]\ngcode:\n  G28", "macros.cfg",
                       "Printing", longDescription, "1.0.0");
    } catch (const std::runtime_error&) {
        descThrown = true;
    }
    QVERIFY(descThrown);
}

void ProjectManagerTest::categoryGuessing_appliesToUncategorizedMacros() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    kmm::Database db(dir.filePath("db.sqlite"));
    kmm::ProjectManager pm(db);

    const int p1 = pm.createProject("P1", "desc", "Vendor", "Model");
    const int p2 = pm.createProject("P2", "desc", "Vendor", "Model");

    pm.createMacro(p1, "STARTUP", "[gcode_macro STARTUP]\ngcode:\n  G28", "macros.cfg", "Printing",
                   "", "1.0.0");
    const int uncategorizedId =
        pm.createMacro(p2, "STARTUP", "[gcode_macro STARTUP]\ngcode:\n  G28", "macros.cfg", "", "",
                       "1.0.0");

    const auto guessed = pm.guessCategoryForMacro("STARTUP", p2);
    QVERIFY(guessed.has_value());
    QCOMPARE(*guessed, QString("Printing"));

    const int updated = pm.guessAndApplyCategoriesForAll();
    QCOMPARE(updated, 1);

    const auto uncategorized = pm.getMacro(uncategorizedId);
    QVERIFY(uncategorized.has_value());
    QCOMPARE(uncategorized->category, QString("Printing"));
}

void ProjectManagerTest::deletingProject_cascadesToMacros() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    kmm::Database db(dir.filePath("db.sqlite"));
    kmm::ProjectManager pm(db);

    const int p1 = pm.createProject("P1", "desc", "Vendor", "Model");
    const int m1 = pm.createMacro(p1, "TO_DELETE", "[gcode_macro TO_DELETE]\ngcode:\n  G28");

    QVERIFY(pm.getMacro(m1).has_value());
    QVERIFY(pm.deleteProject(p1));
    QVERIFY(!pm.getMacro(m1).has_value());
}

void ProjectManagerTest::noOpUpdates_andMissingRows() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    kmm::Database db(dir.filePath("db.sqlite"));
    kmm::ProjectManager pm(db);

    const int p1 = pm.createProject("P1", "desc", "Vendor", "Model");
    const int m1 = pm.createMacro(p1, "PRINT_START", "[gcode_macro PRINT_START]\ngcode:\n  G28");

    QVERIFY(pm.updateProject(p1));
    QVERIFY(pm.updateMacro(m1));

    QVERIFY(!pm.updateProject(9999, QString("missing"), std::nullopt));
    QVERIFY(!pm.updateMacro(9999, QString("[gcode_macro X]\ngcode:\n  G28"), std::nullopt,
                            std::nullopt, std::nullopt, std::nullopt));

    QVERIFY(!pm.deleteProject(9999));
    QVERIFY(!pm.deleteMacro(9999));
}

void ProjectManagerTest::categories_areTrimmedAndSorted() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    kmm::Database db(dir.filePath("db.sqlite"));
    kmm::ProjectManager pm(db);

    pm.addCategory("  Printing  ");
    pm.addCategory("motion");
    pm.addCategory("Printing");
    pm.addCategory(" ");

    const QStringList categories = pm.listCategories();

    QCOMPARE(categories.size(), 2);
    QCOMPARE(categories[0], QString("motion"));
    QCOMPARE(categories[1], QString("Printing"));
}

void ProjectManagerTest::categoryGuessing_returnsEmptyForBlankOrUnknown() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    kmm::Database db(dir.filePath("db.sqlite"));
    kmm::ProjectManager pm(db);

    const int p1 = pm.createProject("P1", "desc", "Vendor", "Model");
    pm.createMacro(p1, "KNOWN", "[gcode_macro KNOWN]\ngcode:\n  G28", "macros.cfg", "Printing", "",
                   "1.0.0");

    QVERIFY(!pm.guessCategoryForMacro(" ").has_value());
    QVERIFY(!pm.guessCategoryForMacro("UNKNOWN").has_value());

    const int updated = pm.guessAndApplyCategoriesForAll();
    QCOMPARE(updated, 0);
}

} // namespace

QTEST_MAIN(ProjectManagerTest)
#include "project_manager_test.moc"
