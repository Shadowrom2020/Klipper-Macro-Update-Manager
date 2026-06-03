// SPDX-FileCopyrightText: 2024-2026 Juergen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "persistence/Database.h"

#include <QTemporaryDir>
#include <QtTest/QtTest>

namespace {

class DatabaseTest : public QObject {
    Q_OBJECT

  private slots:
    void createsSchemaTables();
    void runMigrations_isIdempotent();
        void exec_throwsOnInvalidSql();
        void moveOperations_transferHandleAndPath();
};

void DatabaseTest::createsSchemaTables() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString dbPath = dir.filePath("db.sqlite");
    kmm::Database db(dbPath);

    QStringList tables;
    sqlite3_stmt* stmt = nullptr;
    const QString sql = "SELECT name FROM sqlite_master WHERE type='table'";
    QVERIFY(sqlite3_prepare_v2(db.handle(), sql.toUtf8().constData(), -1, &stmt, nullptr) == SQLITE_OK);
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        const auto* txt = sqlite3_column_text(stmt, 0);
        if (txt)
            tables.append(QString::fromUtf8(reinterpret_cast<const char*>(txt)));
    }
    sqlite3_finalize(stmt);

    QVERIFY(tables.contains("projects"));
    QVERIFY(tables.contains("macros"));
    QVERIFY(tables.contains("categories"));
    QVERIFY(tables.contains("github_state"));
}

void DatabaseTest::runMigrations_isIdempotent() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString dbPath = dir.filePath("db.sqlite");
    {
        kmm::Database db(dbPath);
        db.exec("INSERT INTO categories (name) VALUES ('Printing')");
    }

    {
        kmm::Database db(dbPath);
        sqlite3_stmt* stmt = nullptr;
        QVERIFY(sqlite3_prepare_v2(db.handle(), "SELECT COUNT(*) FROM categories WHERE name='Printing'", -1,
                                   &stmt, nullptr) == SQLITE_OK);
        QVERIFY(sqlite3_step(stmt) == SQLITE_ROW);
        QCOMPARE(sqlite3_column_int(stmt, 0), 1);
        sqlite3_finalize(stmt);
    }
}

void DatabaseTest::exec_throwsOnInvalidSql() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    kmm::Database db(dir.filePath("db.sqlite"));

    bool thrown = false;
    try {
        db.exec("THIS IS NOT SQL");
    } catch (const std::runtime_error&) {
        thrown = true;
    }

    QVERIFY(thrown);
}

void DatabaseTest::moveOperations_transferHandleAndPath() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString dbPath = dir.filePath("db.sqlite");
    kmm::Database original(dbPath);
    QVERIFY(original.handle() != nullptr);
    QCOMPARE(original.path(), dbPath);

    kmm::Database moved(std::move(original));
    QVERIFY(original.handle() == nullptr);
    QVERIFY(moved.handle() != nullptr);
    QCOMPARE(moved.path(), dbPath);

    kmm::Database assigned(dir.filePath("other.sqlite"));
    assigned = std::move(moved);

    QVERIFY(moved.handle() == nullptr);
    QVERIFY(assigned.handle() != nullptr);
    QCOMPARE(assigned.path(), dbPath);
}

} // namespace

QTEST_MAIN(DatabaseTest)
#include "database_test.moc"
