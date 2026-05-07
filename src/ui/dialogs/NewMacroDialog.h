// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "core/Models.h"
#include <QComboBox>
#include <QDialog>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QStringList>
#include <optional>

namespace kmm {

class NewMacroDialog : public QDialog {
    Q_OBJECT
  public:
    explicit NewMacroDialog(const QStringList& categories, const QList<MacroTemplate>& templates,
                            QWidget* parent = nullptr);

    QString macroName() const;
    QString gcodeContent() const;
    QString category() const;
    QString description() const;

  private slots:
    void onInsertTemplate();

  private:
    QLineEdit* m_name;
    QComboBox* m_categoryCombo;
    QLineEdit* m_description;
    QPlainTextEdit* m_editor;
    QComboBox* m_templateCombo;

    QList<MacroTemplate> m_templates;
};

} // namespace kmm
