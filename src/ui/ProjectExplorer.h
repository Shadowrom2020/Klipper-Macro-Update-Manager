// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "core/ProjectManager.h"
#include <QTreeWidget>

namespace kmm {

/// Left panel: tree of projects → macros.
/// Mirrors ProjectExplorer widget from Python.
class ProjectExplorer : public QTreeWidget {
    Q_OBJECT
  public:
    explicit ProjectExplorer(ProjectManager& pm, QWidget* parent = nullptr);

    void refresh();

  signals:
    void projectSelected(int projectId);
    void macroSelected(int macroId);

  private slots:
    void onItemClicked(QTreeWidgetItem* item, int column);
    void onCurrentItemChanged(QTreeWidgetItem* current, QTreeWidgetItem* previous);

  private:
    ProjectManager& m_pm;
};

} // namespace kmm
