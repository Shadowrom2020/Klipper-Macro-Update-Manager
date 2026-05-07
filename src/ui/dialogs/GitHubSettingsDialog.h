// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <QDialog>
#include <QLineEdit>

namespace kmm {

class GitHubSettingsDialog : public QDialog {
    Q_OBJECT
  public:
    explicit GitHubSettingsDialog(const QString& currentToken, const QString& currentRepo,
                                  QWidget* parent = nullptr);

    QString token() const;
    QString targetRepo() const;

  private:
    QLineEdit* m_token;
    QLineEdit* m_repo;
};

} // namespace kmm
