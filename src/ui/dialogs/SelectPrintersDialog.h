// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <QCheckBox>
#include <QDialog>
#include <QList>
#include <QPair>
#include <QString>

namespace kmm {

/// Lightweight printer-selection dialog used before the Export ZIP save dialog.
/// Shows every project as a labelled checkbox; requires at least one to be checked.
class SelectPrintersDialog : public QDialog {
    Q_OBJECT
  public:
    /// @p projectList: (projectId, displayLabel) pairs.
    /// @p preselectedIds: ids that should start checked.
    explicit SelectPrintersDialog(const QList<QPair<int, QString>>& projectList,
                                  const QList<int>& preselectedIds = {}, QWidget* parent = nullptr);

    /// Returns the ids of every checked printer, or an empty list if cancelled.
    QList<int> selectedIds() const;

  private slots:
    void onSelectAll();
    void onClearAll();
    void onAccept();

  private:
    QList<QCheckBox*> m_checks;
    QList<int> m_ids;
};

} // namespace kmm
