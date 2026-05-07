// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "core/Models.h"
#include <QDialog>
#include <QListWidget>
#include <QPlainTextEdit>
#include <optional>

namespace kmm {

class TemplateSelectionDialog : public QDialog {
    Q_OBJECT
  public:
    explicit TemplateSelectionDialog(const QList<MacroTemplate>& templates,
                                     QWidget* parent = nullptr);

    std::optional<MacroTemplate> selected() const {
        return m_selected;
    }

  private slots:
    void onTemplateSelected(QListWidgetItem* item);

  private:
    QList<MacroTemplate> m_templates;
    std::optional<MacroTemplate> m_selected;
    QListWidget* m_list;
    QPlainTextEdit* m_preview;
};

} // namespace kmm
