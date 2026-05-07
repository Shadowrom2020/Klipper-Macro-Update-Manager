// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "core/Models.h"
#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QList>
#include <QPlainTextEdit>

namespace kmm {

class ImportMacroDialog : public QDialog {
    Q_OBJECT
  public:
    explicit ImportMacroDialog(QWidget* parent = nullptr);

    /// Macros the user wants to import (filtered by checkbox selection).
    const QList<Macro>& selectedMacros() const {
        return m_selected;
    }

  private slots:
    void onBrowse();
    void onPreview();
    void onImport();

  private:
    QLineEdit* m_pathEdit;
    QLabel* m_previewLabel;
    QPlainTextEdit* m_previewEdit;
    QList<Macro> m_previewed;
    QList<Macro> m_selected;
};

} // namespace kmm
