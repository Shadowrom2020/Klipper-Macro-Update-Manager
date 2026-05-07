// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <QCheckBox>
#include <QDialog>
#include <QLineEdit>
#include <QList>
#include <QTextEdit>

namespace kmm {

struct PublishParams {
    QString branchName;
    QString prTitle;
    QString prDescription;
    bool draft{false};
    QList<int> projectIds;
};

class PublishDialog : public QDialog {
    Q_OBJECT
  public:
    /// @p projectList: list of (projectId, displayName) pairs available for selection.
    explicit PublishDialog(const QList<QPair<int, QString>>& projectList,
                           QWidget* parent = nullptr);

    PublishParams params() const;

  private slots:
    void onSelectAll();
    void onClearAll();
    void onAccept();

  private:
    QLineEdit* m_branch;
    QLineEdit* m_title;
    QTextEdit* m_description;
    QCheckBox* m_draft;
    QList<QCheckBox*> m_projectChecks;
    QList<int> m_projectIds;
};

} // namespace kmm
