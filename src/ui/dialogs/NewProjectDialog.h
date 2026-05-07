// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <QDialog>
#include <QLineEdit>

namespace kmm {

class NewProjectDialog : public QDialog {
    Q_OBJECT
  public:
    explicit NewProjectDialog(QWidget* parent = nullptr);
    QString name() const;
    QString description() const;
    QString vendor() const;
    QString model() const;

  private:
    QLineEdit *m_name, *m_description, *m_vendor, *m_model;
};

} // namespace kmm
