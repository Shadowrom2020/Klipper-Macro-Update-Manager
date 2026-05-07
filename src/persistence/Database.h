// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <QStandardPaths>
#include <QString>
#include <optional>
#include <sqlite3.h>

namespace kmm {

/// RAII wrapper around an SQLite connection.
/// Mirrors Database in src/data/database.py – same schema, same file path,
/// same lightweight column-addition migrations so existing databases remain valid.
class Database {
  public:
    /// Opens (or creates) the database at @p path.
    /// If @p path is empty the default location is used:
    ///   ~/.config/klipper-macro-manager/macro_manager.db
    explicit Database(const QString& path = {});
    ~Database();

    // Non-copyable, movable
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    Database(Database&&) noexcept;
    Database& operator=(Database&&) noexcept;

    sqlite3* handle() const noexcept {
        return m_db;
    }

    /// Throws std::runtime_error on failure.
    void exec(const QString& sql);

    const QString& path() const {
        return m_path;
    }

  private:
    void open();
    void createTables();
    void runMigrations();

    sqlite3* m_db{nullptr};
    QString m_path;
};

} // namespace kmm
