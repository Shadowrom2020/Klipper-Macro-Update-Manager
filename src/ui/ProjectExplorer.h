// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "core/ProjectManager.h"
#include <QSet>
#include <QTreeWidget>
#include <optional>

namespace kmm {

/// Left panel: tree of projects → categories → macros.
///
/// The order of categories and of the macros inside them is the user's: drag and drop,
/// Alt+Up/Alt+Down or the context menu move them, and ProjectManager stores the result
/// (sort_order). The same order is used for the published manifest and the exported
/// macros.cfg. Categories are shared by all projects, so a new or moved category shows in
/// every project.
class ProjectExplorer : public QTreeWidget {
    Q_OBJECT
  public:
    explicit ProjectExplorer(ProjectManager& pm, QWidget* parent = nullptr);

    void refresh();

  signals:
    void projectSelected(int projectId);
    void macroSelected(int macroId);
    /// Categories or the category of a macro changed from the tree.
    void structureChanged();

  protected:
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void changeEvent(QEvent* event) override;

  private slots:
    void onItemClicked(QTreeWidgetItem* item, int column);
    void onCurrentItemChanged(QTreeWidgetItem* current, QTreeWidgetItem* previous);

  private:
    enum class Kind { Project, Category, Macro };

    /// Where a dragged item would land; empty if the drop is not allowed.
    struct Target {
        QString category;          ///< macro: category to move into; category: none
        std::optional<int> before; ///< macro id to insert before, empty = at the end
        QString beforeCategory;    ///< category to insert before, empty = at the end
    };

    static Kind kindOf(const QTreeWidgetItem* item);
    void applyRowColors();
    std::optional<Target> dropTarget(QDropEvent* event) const;

    void newCategory(const QString& placeBefore = {});
    void renameCategory(const QString& name);
    void deleteCategory(const QString& name);
    void moveBy(QTreeWidgetItem* item, int step);
    void moveMacro(int macroId, const QString& category, std::optional<int> before);
    void moveCategory(const QString& name, const QString& before);
    void afterChange(std::optional<int> selectMacro, const QString& selectCategory = {});

    ProjectManager& m_pm;
    QSet<QString> m_collapsed; ///< keys of items the user collapsed
    bool m_refreshing{false};
};

} // namespace kmm
