// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "persistence/Database.h"

#include <QDir>
#include <stdexcept>
#include <utility>

namespace kmm {

// ── helpers ───────────────────────────────────────────────────────────────────
static void checkSqlite(int rc, sqlite3* db, const char* context) {
    if (rc != SQLITE_OK && rc != SQLITE_DONE && rc != SQLITE_ROW) {
        std::string msg = context;
        if (db) {
            msg += ": ";
            msg += sqlite3_errmsg(db);
        }
        throw std::runtime_error(msg);
    }
}

// ── ctor / dtor ───────────────────────────────────────────────────────────────
Database::Database(const QString& path) {
    if (path.isEmpty()) {
        // Honour the same conventional directory the Python app uses.
        const QString configDir = QDir::homePath() + "/.config/klipper-macro-manager";
        QDir().mkpath(configDir);
        m_path = configDir + "/macro_manager.db";
    } else {
        m_path = path;
    }
    open();
}

Database::~Database() {
    if (m_db) {
        sqlite3_close_v2(m_db);
        m_db = nullptr;
    }
}

Database::Database(Database&& other) noexcept : m_db(other.m_db), m_path(std::move(other.m_path)) {
    other.m_db = nullptr;
}

Database& Database::operator=(Database&& other) noexcept {
    if (this != &other) {
        if (m_db)
            sqlite3_close_v2(m_db);
        m_db = other.m_db;
        m_path = std::move(other.m_path);
        other.m_db = nullptr;
    }
    return *this;
}

// ── open ─────────────────────────────────────────────────────────────────────
void Database::open() {
    int rc = sqlite3_open(m_path.toUtf8().constData(), &m_db);
    checkSqlite(rc, m_db, "sqlite3_open");
    exec("PRAGMA foreign_keys = ON");
    exec("PRAGMA journal_mode = WAL");
    createTables();
    runMigrations();
}

// ── exec ─────────────────────────────────────────────────────────────────────
void Database::exec(const QString& sql) {
    char* errmsg = nullptr;
    int rc = sqlite3_exec(m_db, sql.toUtf8().constData(), nullptr, nullptr, &errmsg);
    if (errmsg) {
        std::string msg = errmsg;
        sqlite3_free(errmsg);
        throw std::runtime_error("SQL error: " + msg);
    }
    (void)rc;
}

// ── schema ────────────────────────────────────────────────────────────────────
void Database::createTables() {
    exec(R"SQL(
        CREATE TABLE IF NOT EXISTS projects (
            id            INTEGER PRIMARY KEY AUTOINCREMENT,
            name          TEXT NOT NULL UNIQUE,
            description   TEXT,
            vendor        TEXT NOT NULL,
            model         TEXT NOT NULL,
            created_at    TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
            last_modified TIMESTAMP DEFAULT CURRENT_TIMESTAMP
        )
    )SQL");

    exec(R"SQL(
        CREATE TABLE IF NOT EXISTS macros (
            id            INTEGER PRIMARY KEY AUTOINCREMENT,
            project_id    INTEGER NOT NULL,
            macro_name    TEXT NOT NULL,
            gcode_content TEXT NOT NULL,
            source_file   TEXT DEFAULT 'macros.cfg',
            category      TEXT,
            description   TEXT,
            version       TEXT DEFAULT '1.0.0',
            created_at    TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
            modified_at   TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
            FOREIGN KEY (project_id) REFERENCES projects (id) ON DELETE CASCADE,
            UNIQUE(project_id, macro_name)
        )
    )SQL");

    exec(R"SQL(
        CREATE TABLE IF NOT EXISTS import_history (
            id               INTEGER PRIMARY KEY AUTOINCREMENT,
            project_id       INTEGER NOT NULL,
            source_file      TEXT NOT NULL,
            imported_macros  TEXT,
            import_timestamp TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
            FOREIGN KEY (project_id) REFERENCES projects (id) ON DELETE CASCADE
        )
    )SQL");

    exec(R"SQL(
        CREATE TABLE IF NOT EXISTS categories (
            id         INTEGER PRIMARY KEY AUTOINCREMENT,
            name       TEXT NOT NULL UNIQUE,
            created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
        )
    )SQL");

    exec(R"SQL(
        CREATE TABLE IF NOT EXISTS github_state (
            id                  INTEGER PRIMARY KEY,
            user_id             INTEGER,
            username            TEXT,
            access_token        TEXT,
            target_repo         TEXT,
            token_expires_at    TIMESTAMP,
            last_authenticated  TIMESTAMP,
            UNIQUE(user_id)
        )
    )SQL");
}

// ── migrations ────────────────────────────────────────────────────────────────
void Database::runMigrations() {
    // Helper: check if a column exists in a table.
    auto hasColumn = [this](const char* table, const char* column) -> bool {
        std::string sql = "PRAGMA table_info(";
        sql += table;
        sql += ")";
        sqlite3_stmt* stmt = nullptr;
        sqlite3_prepare_v2(m_db, sql.c_str(), -1, &stmt, nullptr);
        bool found = false;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            const char* colName = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
            if (colName && std::string(colName) == column) {
                found = true;
                break;
            }
        }
        sqlite3_finalize(stmt);
        return found;
    };

    if (!hasColumn("macros", "category"))
        exec("ALTER TABLE macros ADD COLUMN category TEXT");
    if (!hasColumn("macros", "description"))
        exec("ALTER TABLE macros ADD COLUMN description TEXT");
    if (!hasColumn("github_state", "target_repo"))
        exec("ALTER TABLE github_state ADD COLUMN target_repo TEXT");
    if (!hasColumn("macros", "min_freedi"))
        exec("ALTER TABLE macros ADD COLUMN min_freedi TEXT");
    if (!hasColumn("macros", "published_checksum"))
        exec("ALTER TABLE macros ADD COLUMN published_checksum TEXT");
    if (!hasColumn("macros", "published_version"))
        exec("ALTER TABLE macros ADD COLUMN published_version TEXT");
    if (!hasColumn("macros", "previous_checksums"))
        exec("ALTER TABLE macros ADD COLUMN previous_checksums TEXT");
    if (!hasColumn("macros", "sort_order")) {
        exec("ALTER TABLE macros ADD COLUMN sort_order INTEGER DEFAULT 0");
        // keep the order users saw so far: newest first
        exec(R"SQL(
            UPDATE macros SET sort_order = (
                SELECT COUNT(*) FROM macros AS o
                WHERE o.project_id = macros.project_id
                  AND (o.created_at > macros.created_at
                       OR (o.created_at = macros.created_at AND o.id > macros.id))
            )
        )SQL");
    }
    if (!hasColumn("categories", "sort_order")) {
        exec("ALTER TABLE categories ADD COLUMN sort_order INTEGER DEFAULT 0");
        // keep the alphabetical order users saw so far
        exec(R"SQL(
            UPDATE categories SET sort_order = (
                SELECT COUNT(*) FROM categories AS o
                WHERE LOWER(o.name) < LOWER(categories.name)
                   OR (LOWER(o.name) = LOWER(categories.name) AND o.name < categories.name)
            )
        )SQL");
    }

    // Back-fill categories from existing macro rows.
    exec(R"SQL(
        INSERT OR IGNORE INTO categories (name)
        SELECT DISTINCT TRIM(category)
        FROM macros
        WHERE category IS NOT NULL AND TRIM(category) != ''
    )SQL");
}

} // namespace kmm
