// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "Models.h"
#include "persistence/Database.h"
#include <QList>
#include <QStringList>
#include <optional>

namespace kmm {

/// CRUD service for projects, macros, and categories.
/// Mirrors src/core/project_manager.py exactly.
class ProjectManager {
  public:
    explicit ProjectManager(Database& db);

    // ── Projects ─────────────────────────────────────────────────────────────
    /// Returns the new project id. Throws std::runtime_error if name exists.
    int createProject(const QString& name, const QString& description, const QString& vendor,
                      const QString& model);
    std::optional<Project> getProject(int projectId);
    QList<Project> listProjects();
    bool updateProject(int projectId, std::optional<QString> name = std::nullopt,
                       std::optional<QString> description = std::nullopt);
    bool deleteProject(int projectId);

    // ── Macros ───────────────────────────────────────────────────────────────
    /// Returns the new macro id. Throws std::runtime_error if macro already exists.
    int createMacro(int projectId, const QString& macroName, const QString& gcodeContent,
                    const QString& sourceFile = "macros.cfg", const QString& category = {},
                    const QString& description = {}, const QString& version = {});
    std::optional<Macro> getMacro(int macroId);
    QList<Macro> listMacros(int projectId);
    bool updateMacro(int macroId, std::optional<QString> gcodeContent = std::nullopt,
                     std::optional<QString> sourceFile = std::nullopt,
                     std::optional<QString> category = std::nullopt,
                     std::optional<QString> description = std::nullopt,
                     std::optional<QString> version = std::nullopt);
    bool deleteMacro(int macroId);

    // ── Categories ───────────────────────────────────────────────────────────
    QStringList listCategories();
    void addCategory(const QString& category);
    std::optional<QString>
    guessCategoryForMacro(const QString& macroName,
                          std::optional<int> excludeProjectId = std::nullopt);
    int guessAndApplyCategoriesForAll();
    /// Store the order of the categories; names not yet known are created.
    void setCategoryOrder(const QStringList& names);
    /// Rename a category and move its macros along. Throws if @p newName exists.
    bool renameCategory(const QString& oldName, const QString& newName);
    /// Delete a category; its macros become uncategorized.
    bool deleteCategory(const QString& name);

    // ── Order and repository state ──────────────────────────────────────────
    /// Give macros their category and position: index in the list = sort order.
    void placeMacros(const QList<QPair<int, QString>>& macrosInOrder);
    void setMinFreedi(int macroId, const QString& minFreedi);
    /// Remember the macro as it stands in the repository (set by a sync).
    void setPublishedState(int macroId, const QString& checksum, const QString& version,
                           const QStringList& previousChecksums, const QString& minFreedi);

  private:
    static QString currentVersionString();
    void validateMacroMetadata(const QString& category, const QString& description);
    Macro rowToMacro(sqlite3_stmt* stmt);
    Project rowToProject(sqlite3_stmt* stmt);

    Database& m_db;
};

} // namespace kmm
