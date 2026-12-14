// SPDX-FileCopyrightText: 2024-2026 Juergen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/ProjectExplorer.h"

#include <QTemporaryDir>
#include <QtTest/QtTest>

namespace {

QByteArray macroText(const char* name) {
    return QByteArray("[gcode_macro ") + name + "]\ngcode:\n  G28\n";
}

class ProjectExplorerTest : public QObject {
    Q_OBJECT

  private slots:
    void init();
    void cleanup();
    void tree_showsCategoriesInOrderWithUncategorizedLast();
    void altDown_movesMacroWithinCategory();
    void altDown_atEnd_movesMacroIntoNextCategory();
    void altUp_movesCategory();

  private:
    QTreeWidgetItem* find(const QString& text) const;
    QStringList children(QTreeWidgetItem* item) const;
    QStringList macroOrder() const;

    QTemporaryDir* m_dir{nullptr};
    kmm::Database* m_db{nullptr};
    kmm::ProjectManager* m_pm{nullptr};
    kmm::ProjectExplorer* m_tree{nullptr};
    int m_project{0};
};

void ProjectExplorerTest::init() {
    m_dir = new QTemporaryDir;
    m_db = new kmm::Database(m_dir->filePath("db.sqlite"));
    m_pm = new kmm::ProjectManager(*m_db);
    m_project = m_pm->createProject("X", "", "freedi", "x-max3");
    m_pm->addCategory("Start Macros");
    m_pm->addCategory("Basic Macros");
    m_pm->createMacro(m_project, "PRINT_START", macroText("PRINT_START"), "macros.cfg",
                      "Start Macros");
    m_pm->createMacro(m_project, "LOAD", macroText("LOAD"), "macros.cfg", "Basic Macros");
    m_pm->createMacro(m_project, "UNLOAD", macroText("UNLOAD"), "macros.cfg", "Basic Macros");
    m_pm->createMacro(m_project, "LOOSE", macroText("LOOSE"));
    m_tree = new kmm::ProjectExplorer(*m_pm);
    m_tree->expandAll();
}

void ProjectExplorerTest::cleanup() {
    delete m_tree;
    delete m_pm;
    delete m_db;
    delete m_dir;
}

QTreeWidgetItem* ProjectExplorerTest::find(const QString& text) const {
    QTreeWidgetItemIterator it(m_tree);
    for (; *it; ++it)
        if ((*it)->text(0) == text)
            return *it;
    return nullptr;
}

QStringList ProjectExplorerTest::children(QTreeWidgetItem* item) const {
    QStringList out;
    for (int i = 0; i < item->childCount(); ++i)
        out << item->child(i)->text(0);
    return out;
}

QStringList ProjectExplorerTest::macroOrder() const {
    QStringList out;
    for (const auto& m : m_pm->listMacros(m_project))
        out << m.macroName;
    return out;
}

void ProjectExplorerTest::tree_showsCategoriesInOrderWithUncategorizedLast() {
    QTreeWidgetItem* project = m_tree->topLevelItem(0);
    QCOMPARE(children(project),
             QStringList({"Start Macros  (1)", "Basic Macros  (2)", "Uncategorized  (1)"}));
    QCOMPARE(children(find("Basic Macros  (2)")), QStringList({"LOAD", "UNLOAD"}));
}

void ProjectExplorerTest::altDown_movesMacroWithinCategory() {
    m_tree->setCurrentItem(find("LOAD"));
    QTest::keyClick(m_tree, Qt::Key_Down, Qt::AltModifier);

    QCOMPARE(macroOrder(), QStringList({"PRINT_START", "UNLOAD", "LOAD", "LOOSE"}));
    QCOMPARE(m_tree->currentItem()->text(0), QString("LOAD")); // selection follows
}

void ProjectExplorerTest::altDown_atEnd_movesMacroIntoNextCategory() {
    m_tree->setCurrentItem(find("PRINT_START"));
    QTest::keyClick(m_tree, Qt::Key_Down, Qt::AltModifier);

    QCOMPARE(m_pm->listMacros(m_project)[0].macroName, QString("PRINT_START"));
    QCOMPARE(m_pm->listMacros(m_project)[0].category, QString("Basic Macros"));
    QCOMPARE(children(find("Basic Macros  (3)")), QStringList({"PRINT_START", "LOAD", "UNLOAD"}));
}

void ProjectExplorerTest::altUp_movesCategory() {
    m_tree->setCurrentItem(find("Basic Macros  (2)"));
    QTest::keyClick(m_tree, Qt::Key_Up, Qt::AltModifier);

    QCOMPARE(m_pm->listCategories(), QStringList({"Basic Macros", "Start Macros"}));
    QCOMPARE(macroOrder(), QStringList({"LOAD", "UNLOAD", "PRINT_START", "LOOSE"}));
    QCOMPARE(m_tree->currentItem()->text(0), QString("Basic Macros  (2)"));
}

} // namespace

QTEST_MAIN(ProjectExplorerTest)
#include "project_explorer_test.moc"
