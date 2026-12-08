// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/ProjectManager.h"

#include <QDateTime>
#include <sqlite3.h>
#include <stdexcept>

namespace kmm {

// ── helpers ───────────────────────────────────────────────────────────────────
static sqlite3_stmt* prepare(sqlite3* db, const char* sql) {
    sqlite3_stmt* stmt = nullptr;
    int rc = sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK)
        throw std::runtime_error(std::string("SQL prepare failed: ") + sqlite3_errmsg(db));
    return stmt;
}

static void bindText(sqlite3_stmt* s, int idx, const QString& v) {
    sqlite3_bind_text(s, idx, v.toUtf8().constData(), -1, SQLITE_TRANSIENT);
}

static void bindOptText(sqlite3_stmt* s, int idx, const std::optional<QString>& v) {
    if (v)
        sqlite3_bind_text(s, idx, v->toUtf8().constData(), -1, SQLITE_TRANSIENT);
    else
        sqlite3_bind_null(s, idx);
}

static void bindInt(sqlite3_stmt* s, int idx, int v) {
    sqlite3_bind_int(s, idx, v);
}

static QString colText(sqlite3_stmt* s, int col) {
    const unsigned char* t = sqlite3_column_text(s, col);
    return t ? QString::fromUtf8(reinterpret_cast<const char*>(t)) : QString{};
}

static QDateTime colDateTime(sqlite3_stmt* s, int col) {
    const unsigned char* t = sqlite3_column_text(s, col);
    if (!t)
        return {};
    return QDateTime::fromString(QString::fromUtf8(reinterpret_cast<const char*>(t)), Qt::ISODate);
}

// ── ctor ─────────────────────────────────────────────────────────────────────
ProjectManager::ProjectManager(Database& db) : m_db(db) {}

// ── helpers ───────────────────────────────────────────────────────────────────
QString ProjectManager::currentVersionString() {
    return QDateTime::currentDateTimeUtc().toString("yyyy-MM-dd");
}

void ProjectManager::validateMacroMetadata(const QString& category, const QString& description) {
    if (category.length() > 255)
        throw std::runtime_error("Category exceeds maximum length of 255 characters");
    if (description.length() > 65535)
        throw std::runtime_error("Description exceeds maximum length of 65535 characters");
}

Project ProjectManager::rowToProject(sqlite3_stmt* stmt) {
    Project p;
    p.id = sqlite3_column_int(stmt, 0);
    p.name = colText(stmt, 1);
    p.description = colText(stmt, 2);
    p.vendor = colText(stmt, 3);
    p.model = colText(stmt, 4);
    p.createdAt = colDateTime(stmt, 5);
    p.lastModified = colDateTime(stmt, 6);
    return p;
}

Macro ProjectManager::rowToMacro(sqlite3_stmt* stmt) {
    Macro m;
    m.id = sqlite3_column_int(stmt, 0);
    m.projectId = sqlite3_column_int(stmt, 1);
    m.macroName = colText(stmt, 2);
    m.gcodeContent = colText(stmt, 3);
    m.sourceFile = colText(stmt, 4);
    m.category = colText(stmt, 5);
    m.description = colText(stmt, 6);
    m.version = colText(stmt, 7);
    m.createdAt = colDateTime(stmt, 8);
    m.modifiedAt = colDateTime(stmt, 9);
    return m;
}

// ── Projects ──────────────────────────────────────────────────────────────────
int ProjectManager::createProject(const QString& name, const QString& description,
                                  const QString& vendor, const QString& model) {
    const char* sql =
        "INSERT INTO projects (name,description,vendor,model,created_at,last_modified)"
        " VALUES (?,?,?,?,CURRENT_TIMESTAMP,CURRENT_TIMESTAMP)";
    auto* stmt = prepare(m_db.handle(), sql);
    bindText(stmt, 1, name);
    bindText(stmt, 2, description);
    bindText(stmt, 3, vendor);
    bindText(stmt, 4, model);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        if (sqlite3_errcode(m_db.handle()) == SQLITE_CONSTRAINT)
            throw std::runtime_error(
                QString("Project '%1' already exists").arg(name).toStdString());
        throw std::runtime_error(sqlite3_errmsg(m_db.handle()));
    }
    return static_cast<int>(sqlite3_last_insert_rowid(m_db.handle()));
}

std::optional<Project> ProjectManager::getProject(int projectId) {
    auto* stmt =
        prepare(m_db.handle(), "SELECT id,name,description,vendor,model,created_at,last_modified"
                               " FROM projects WHERE id=?");
    bindInt(stmt, 1, projectId);
    std::optional<Project> result;
    if (sqlite3_step(stmt) == SQLITE_ROW)
        result = rowToProject(stmt);
    sqlite3_finalize(stmt);
    return result;
}

QList<Project> ProjectManager::listProjects() {
    auto* stmt =
        prepare(m_db.handle(), "SELECT id,name,description,vendor,model,created_at,last_modified"
                               " FROM projects ORDER BY created_at DESC");
    QList<Project> list;
    while (sqlite3_step(stmt) == SQLITE_ROW)
        list.append(rowToProject(stmt));
    sqlite3_finalize(stmt);
    return list;
}

bool ProjectManager::updateProject(int projectId, std::optional<QString> name,
                                   std::optional<QString> description) {
    if (!name && !description)
        return true;
    QString sql = "UPDATE projects SET last_modified=CURRENT_TIMESTAMP";
    if (name)
        sql += ",name=?";
    if (description)
        sql += ",description=?";
    sql += " WHERE id=?";

    auto* stmt = prepare(m_db.handle(), sql.toUtf8().constData());
    int idx = 1;
    if (name)
        bindText(stmt, idx++, *name);
    if (description)
        bindText(stmt, idx++, *description);
    bindInt(stmt, idx, projectId);
    int rc = sqlite3_step(stmt);
    int changes = sqlite3_changes(m_db.handle());
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE && changes > 0;
}

bool ProjectManager::deleteProject(int projectId) {
    auto* stmt = prepare(m_db.handle(), "DELETE FROM projects WHERE id=?");
    bindInt(stmt, 1, projectId);
    sqlite3_step(stmt);
    int changes = sqlite3_changes(m_db.handle());
    sqlite3_finalize(stmt);
    return changes > 0;
}

// ── Macros ────────────────────────────────────────────────────────────────────
int ProjectManager::createMacro(int projectId, const QString& macroName,
                                const QString& gcodeContent, const QString& sourceFile,
                                const QString& category, const QString& description,
                                const QString& version) {
    validateMacroMetadata(category, description);
    addCategory(category);

    const char* sql =
        "INSERT INTO macros"
        " (project_id,macro_name,gcode_content,source_file,category,description,version,"
        "  created_at,modified_at)"
        " VALUES (?,?,?,?,?,?,?,CURRENT_TIMESTAMP,CURRENT_TIMESTAMP)";
    auto* stmt = prepare(m_db.handle(), sql);
    bindInt(stmt, 1, projectId);
    bindText(stmt, 2, macroName);
    bindText(stmt, 3, gcodeContent);
    bindText(stmt, 4, sourceFile.isEmpty() ? "macros.cfg" : sourceFile);
    bindText(stmt, 5, category);
    bindText(stmt, 6, description);
    bindText(stmt, 7, version.isEmpty() ? currentVersionString() : version);
    int rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    if (rc != SQLITE_DONE) {
        if (sqlite3_errcode(m_db.handle()) == SQLITE_CONSTRAINT)
            throw std::runtime_error(
                QString("Macro '%1' already exists in this project").arg(macroName).toStdString());
        throw std::runtime_error(sqlite3_errmsg(m_db.handle()));
    }
    return static_cast<int>(sqlite3_last_insert_rowid(m_db.handle()));
}

std::optional<Macro> ProjectManager::getMacro(int macroId) {
    auto* stmt =
        prepare(m_db.handle(),
                "SELECT id,project_id,macro_name,gcode_content,source_file,category,description,"
                "version,created_at,modified_at"
                " FROM macros WHERE id=?");
    bindInt(stmt, 1, macroId);
    std::optional<Macro> result;
    if (sqlite3_step(stmt) == SQLITE_ROW)
        result = rowToMacro(stmt);
    sqlite3_finalize(stmt);
    return result;
}

QList<Macro> ProjectManager::listMacros(int projectId) {
    auto* stmt =
        prepare(m_db.handle(),
                "SELECT id,project_id,macro_name,gcode_content,source_file,category,description,"
                "version,created_at,modified_at"
                " FROM macros WHERE project_id=? ORDER BY created_at DESC");
    bindInt(stmt, 1, projectId);
    QList<Macro> list;
    while (sqlite3_step(stmt) == SQLITE_ROW)
        list.append(rowToMacro(stmt));
    sqlite3_finalize(stmt);
    return list;
}

bool ProjectManager::updateMacro(int macroId, std::optional<QString> gcodeContent,
                                 std::optional<QString> sourceFile, std::optional<QString> category,
                                 std::optional<QString> description,
                                 std::optional<QString> version) {
    if (!gcodeContent && !sourceFile && !category && !description && !version)
        return true;

    if (category)
        validateMacroMetadata(*category, description ? *description : QString{});
    if (description)
        validateMacroMetadata(category ? *category : QString{}, *description);
    if (category)
        addCategory(*category);

    QString sql = "UPDATE macros SET modified_at=CURRENT_TIMESTAMP";
    if (gcodeContent)
        sql += ",gcode_content=?";
    if (sourceFile)
        sql += ",source_file=?";
    if (category)
        sql += ",category=?";
    if (description)
        sql += ",description=?";
    if (version)
        sql += ",version=?";
    sql += " WHERE id=?";

    auto* stmt = prepare(m_db.handle(), sql.toUtf8().constData());
    int idx = 1;
    if (gcodeContent)
        bindText(stmt, idx++, *gcodeContent);
    if (sourceFile)
        bindText(stmt, idx++, *sourceFile);
    if (category)
        bindText(stmt, idx++, *category);
    if (description)
        bindText(stmt, idx++, *description);
    if (version)
        bindText(stmt, idx++, *version);
    bindInt(stmt, idx, macroId);
    int rc = sqlite3_step(stmt);
    int changes = sqlite3_changes(m_db.handle());
    sqlite3_finalize(stmt);
    return rc == SQLITE_DONE && changes > 0;
}

bool ProjectManager::deleteMacro(int macroId) {
    auto* stmt = prepare(m_db.handle(), "DELETE FROM macros WHERE id=?");
    bindInt(stmt, 1, macroId);
    sqlite3_step(stmt);
    int changes = sqlite3_changes(m_db.handle());
    sqlite3_finalize(stmt);
    return changes > 0;
}

// ── Categories ────────────────────────────────────────────────────────────────
QStringList ProjectManager::listCategories() {
    auto* stmt = prepare(m_db.handle(), "SELECT name FROM categories ORDER BY LOWER(name), name");
    QStringList list;
    while (sqlite3_step(stmt) == SQLITE_ROW)
        list.append(colText(stmt, 0));
    sqlite3_finalize(stmt);
    return list;
}

void ProjectManager::addCategory(const QString& category) {
    QString value = category.trimmed();
    if (value.isEmpty())
        return;
    auto* stmt = prepare(m_db.handle(), "INSERT OR IGNORE INTO categories (name) VALUES (?)");
    bindText(stmt, 1, value);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
}

std::optional<QString> ProjectManager::guessCategoryForMacro(const QString& macroName,
                                                             std::optional<int> excludeProjectId) {
    QString name = macroName.trimmed();
    if (name.isEmpty())
        return std::nullopt;

    sqlite3_stmt* stmt = nullptr;
    if (!excludeProjectId) {
        stmt = prepare(m_db.handle(),
                       "SELECT category FROM macros"
                       " WHERE macro_name=? AND category IS NOT NULL AND TRIM(category)!=''"
                       " GROUP BY category ORDER BY COUNT(*) DESC, MAX(modified_at) DESC LIMIT 1");
        bindText(stmt, 1, name);
    } else {
        stmt = prepare(m_db.handle(),
                       "SELECT category FROM macros"
                       " WHERE macro_name=? AND project_id!=?"
                       "   AND category IS NOT NULL AND TRIM(category)!=''"
                       " GROUP BY category ORDER BY COUNT(*) DESC, MAX(modified_at) DESC LIMIT 1");
        bindText(stmt, 1, name);
        bindInt(stmt, 2, *excludeProjectId);
    }

    std::optional<QString> result;
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        QString cat = colText(stmt, 0).trimmed();
        if (!cat.isEmpty())
            result = cat;
    }
    sqlite3_finalize(stmt);
    return result;
}

int ProjectManager::guessAndApplyCategoriesForAll() {
    // Fetch all macros without categories.
    auto* stmt = prepare(m_db.handle(), "SELECT id, project_id, macro_name FROM macros"
                                        " WHERE category IS NULL OR TRIM(category)=''");
    struct Row {
        int id = 0;
        int projectId = 0;
        QString macroName;
    };
    QList<Row> rows;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        rows.push_back(
            {sqlite3_column_int(stmt, 0), sqlite3_column_int(stmt, 1), colText(stmt, 2)});
    }
    sqlite3_finalize(stmt);

    int updated = 0;
    for (const auto& row : rows) {
        auto cat = guessCategoryForMacro(row.macroName, row.projectId);
        if (cat) {
            updateMacro(row.id, std::nullopt, std::nullopt, cat);
            ++updated;
        }
    }
    return updated;
}

} // namespace kmm
