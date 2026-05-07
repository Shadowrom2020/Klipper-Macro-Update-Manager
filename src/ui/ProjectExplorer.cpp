// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/ProjectExplorer.h"
#include <QHeaderView>

namespace kmm {

static constexpr int ROLE_PROJECT_ID = Qt::UserRole + 1;
static constexpr int ROLE_MACRO_ID = Qt::UserRole + 2;
static constexpr int ROLE_IS_PROJECT = Qt::UserRole + 3;

ProjectExplorer::ProjectExplorer(ProjectManager& pm, QWidget* parent)
    : QTreeWidget(parent), m_pm(pm) {
    setHeaderLabel("Projects / Macros");
    setRootIsDecorated(true);
    setAlternatingRowColors(true);
    header()->setStretchLastSection(true);

    connect(this, &QTreeWidget::itemClicked, this, &ProjectExplorer::onItemClicked);
    connect(this, &QTreeWidget::currentItemChanged, this, &ProjectExplorer::onCurrentItemChanged);
    refresh();
    collapseAll();
}

void ProjectExplorer::refresh() {
    clear();
    for (const auto& proj : m_pm.listProjects()) {
        auto* projItem = new QTreeWidgetItem(this);
        projItem->setText(0, QString("%1  [%2/%3]").arg(proj.name, proj.vendor, proj.model));
        projItem->setData(0, ROLE_PROJECT_ID, proj.id);
        projItem->setData(0, ROLE_IS_PROJECT, true);
        projItem->setExpanded(true);

        for (const auto& macro : m_pm.listMacros(proj.id)) {
            auto* macroItem = new QTreeWidgetItem(projItem);
            macroItem->setText(0, macro.macroName);
            macroItem->setData(0, ROLE_MACRO_ID, macro.id);
            macroItem->setData(0, ROLE_PROJECT_ID, proj.id);
            macroItem->setData(0, ROLE_IS_PROJECT, false);
        }
    }
}

void ProjectExplorer::onItemClicked(QTreeWidgetItem* item, int /*column*/) {
    if (!item)
        return;
    bool isProject = item->data(0, ROLE_IS_PROJECT).toBool();
    if (isProject) {
        emit projectSelected(item->data(0, ROLE_PROJECT_ID).toInt());
    } else {
        emit macroSelected(item->data(0, ROLE_MACRO_ID).toInt());
    }
}

void ProjectExplorer::onCurrentItemChanged(QTreeWidgetItem* current,
                                           QTreeWidgetItem* /*previous*/) {
    if (!current)
        return;
    bool isProject = current->data(0, ROLE_IS_PROJECT).toBool();
    if (isProject) {
        emit projectSelected(current->data(0, ROLE_PROJECT_ID).toInt());
    } else {
        emit macroSelected(current->data(0, ROLE_MACRO_ID).toInt());
    }
}

} // namespace kmm
