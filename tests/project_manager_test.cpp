// SPDX-FileCopyrightText: 2024-2026 Juergen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/ProjectManager.h"

#include <QTemporaryDir>
#include <QtTest/QtTest>
#include <sqlite3.h>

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
    void categories_keepUserOrderRenameAndDelete();
    void macros_listInCategoryAndUserOrder();
    void publishedState_roundTrips();
    void migration_keepsPreviousOrder();
};

const char* macroText(const char* name) {
    static QByteArray buffer;
    buffer = QByteArray("[gcode_macro ") + name + "]\ngcode:\n  G28\n";
    return buffer.constData();
}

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

    // creation order until the user arranges them
    QCOMPARE(categories.size(), 2);
    QCOMPARE(categories[0], QString("Printing"));
    QCOMPARE(categories[1], QString("motion"));
}

void ProjectManagerTest::categories_keepUserOrderRenameAndDelete() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    kmm::Database db(dir.filePath("db.sqlite"));
    kmm::ProjectManager pm(db);
    const int p = pm.createProject("P", "", "freedi", "x-max3");
    const int a = pm.createMacro(p, "LOAD", macroText("LOAD"), "macros.cfg", "Basic");

    pm.setCategoryOrder({"Start Macros", "Basic"});
    QCOMPARE(pm.listCategories(), QStringList({"Start Macros", "Basic"}));

    QVERIFY(pm.renameCategory("Basic", "Basic Macros"));
    QCOMPARE(pm.listCategories(), QStringList({"Start Macros", "Basic Macros"}));
    QCOMPARE(pm.getMacro(a)->category, QString("Basic Macros"));

    bool clashThrown = false;
    try {
        pm.renameCategory("Basic Macros", "Start Macros");
    } catch (const std::runtime_error&) {
        clashThrown = true;
    }
    QVERIFY(clashThrown);

    QVERIFY(pm.deleteCategory("Basic Macros"));
    QCOMPARE(pm.listCategories(), QStringList({"Start Macros"}));
    QVERIFY(pm.getMacro(a)->category.isEmpty());
}

void ProjectManagerTest::macros_listInCategoryAndUserOrder() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    kmm::Database db(dir.filePath("db.sqlite"));
    kmm::ProjectManager pm(db);
    const int p = pm.createProject("P", "", "freedi", "x-max3");
    const int load = pm.createMacro(p, "LOAD", macroText("LOAD"));
    const int unload = pm.createMacro(p, "UNLOAD", macroText("UNLOAD"));
    const int start = pm.createMacro(p, "PRINT_START", macroText("PRINT_START"));
    const int loose = pm.createMacro(p, "LOOSE", macroText("LOOSE"));

    pm.setCategoryOrder({"Start Macros", "Basic Macros"});
    pm.placeMacros({{loose, ""}, {unload, "Basic Macros"}, {load, "Basic Macros"},
                    {start, "Start Macros"}});

    QStringList names;
    for (const auto& m : pm.listMacros(p))
        names << m.macroName;
    // categories in their order, inside each the placed order, uncategorized last
    QCOMPARE(names, QStringList({"PRINT_START", "UNLOAD", "LOAD", "LOOSE"}));
}

void ProjectManagerTest::publishedState_roundTrips() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    kmm::Database db(dir.filePath("db.sqlite"));
    kmm::ProjectManager pm(db);
    const int p = pm.createProject("P", "", "freedi", "x-max3");
    const int m = pm.createMacro(p, "A", macroText("A"));

    pm.setPublishedState(m, "sum", "2026-12-12", {"one", "two"}, "3.00");

    const auto macro = pm.getMacro(m);
    QCOMPARE(macro->publishedChecksum, QString("sum"));
    QCOMPARE(macro->publishedVersion, QString("2026-12-12"));
    QCOMPARE(macro->previousChecksums, QStringList({"one", "two"}));
    QCOMPARE(macro->minFreedi, QString("3.00"));
    pm.setMinFreedi(m, "");
    QVERIFY(pm.getMacro(m)->minFreedi.isEmpty());
}

void ProjectManagerTest::migration_keepsPreviousOrder() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("old.sqlite");
    {
        // database of version 1.0.3: no sort_order yet, listed newest first
        sqlite3* raw = nullptr;
        QCOMPARE(sqlite3_open(path.toUtf8().constData(), &raw), SQLITE_OK);
        const char* sql =
            "CREATE TABLE projects (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL UNIQUE,"
            " description TEXT, vendor TEXT NOT NULL, model TEXT NOT NULL,"
            " created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,"
            " last_modified TIMESTAMP DEFAULT CURRENT_TIMESTAMP);"
            "CREATE TABLE macros (id INTEGER PRIMARY KEY AUTOINCREMENT, project_id INTEGER NOT NULL,"
            " macro_name TEXT NOT NULL, gcode_content TEXT NOT NULL,"
            " source_file TEXT DEFAULT 'macros.cfg', category TEXT, description TEXT,"
            " version TEXT DEFAULT '1.0.0', created_at TIMESTAMP, modified_at TIMESTAMP,"
            " UNIQUE(project_id, macro_name));"
            "CREATE TABLE categories (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL UNIQUE,"
            " created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP);"
            "INSERT INTO projects (name, vendor, model) VALUES ('P', 'v', 'm');"
            "INSERT INTO macros (project_id, macro_name, gcode_content, created_at) VALUES"
            " (1, 'OLDEST', 'x', '2026-01-01 00:00:00'), (1, 'NEWEST', 'x', '2026-03-01 00:00:00'),"
            " (1, 'MIDDLE', 'x', '2026-02-01 00:00:00');"
            "INSERT INTO categories (name) VALUES ('b'), ('A');";
        QCOMPARE(sqlite3_exec(raw, sql, nullptr, nullptr, nullptr), SQLITE_OK);
        sqlite3_close(raw);
    }
    kmm::Database db(path);
    kmm::ProjectManager pm(db);

    QStringList names;
    for (const auto& m : pm.listMacros(1))
        names << m.macroName;
    QCOMPARE(names, QStringList({"NEWEST", "MIDDLE", "OLDEST"}));
    QCOMPARE(pm.listCategories(), QStringList({"A", "b"}));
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
