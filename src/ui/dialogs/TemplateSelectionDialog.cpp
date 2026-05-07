// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/dialogs/TemplateSelectionDialog.h"
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

namespace kmm {

TemplateSelectionDialog::TemplateSelectionDialog(const QList<MacroTemplate>& templates,
                                                 QWidget* parent)
    : QDialog(parent), m_templates(templates) {
    setWindowTitle("Select Macro Template");
    setMinimumSize(600, 400);

    auto* layout = new QHBoxLayout(this);

    // Left: list
    auto* leftLayout = new QVBoxLayout;
    leftLayout->addWidget(new QLabel("Templates:", this));
    m_list = new QListWidget(this);
    for (const auto& t : m_templates) {
        new QListWidgetItem(QString("[%1] %2").arg(t.category, t.name), m_list);
    }
    leftLayout->addWidget(m_list, 1);

    // Right: preview
    auto* rightLayout = new QVBoxLayout;
    rightLayout->addWidget(new QLabel("Preview:", this));
    m_preview = new QPlainTextEdit(this);
    m_preview->setReadOnly(true);
    QFont font("Monospace");
    font.setStyleHint(QFont::TypeWriter);
    font.setPointSize(9);
    m_preview->setFont(font);
    rightLayout->addWidget(m_preview, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        int idx = m_list->currentRow();
        if (idx >= 0 && idx < m_templates.size())
            m_selected = m_templates[idx];
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    layout->addLayout(leftLayout, 1);
    layout->addLayout(rightLayout, 2);

    // Compose button row below
    auto* outer = new QVBoxLayout;
    outer->addLayout(layout, 1);
    outer->addWidget(buttons);
    // Re-set the actual layout
    auto* root = new QWidget(this);
    root->setLayout(outer);
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->addWidget(root);
    setLayout(rootLayout);

    connect(m_list, &QListWidget::itemClicked, this, &TemplateSelectionDialog::onTemplateSelected);
}

void TemplateSelectionDialog::onTemplateSelected(QListWidgetItem* item) {
    int idx = m_list->row(item);
    if (idx >= 0 && idx < m_templates.size())
        m_preview->setPlainText(m_templates[idx].gcodeContent);
}

} // namespace kmm
