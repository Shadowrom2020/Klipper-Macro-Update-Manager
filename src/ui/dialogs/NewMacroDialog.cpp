// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/dialogs/NewMacroDialog.h"
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace kmm {

NewMacroDialog::NewMacroDialog(const QStringList& categories, const QList<MacroTemplate>& templates,
                               QWidget* parent)
    : QDialog(parent), m_templates(templates) {
    setWindowTitle("New Macro");
    setMinimumSize(600, 500);

    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;

    m_name = new QLineEdit(this);
    m_categoryCombo = new QComboBox(this);
    m_categoryCombo->setEditable(true);
    m_categoryCombo->addItem({});
    m_categoryCombo->addItems(categories);
    m_description = new QLineEdit(this);
    m_editor = new QPlainTextEdit(this);

    QFont font("Monospace");
    font.setStyleHint(QFont::TypeWriter);
    font.setPointSize(10);
    m_editor->setFont(font);

    form->addRow("Macro name *", m_name);
    form->addRow("Category", m_categoryCombo);
    form->addRow("Description", m_description);

    // Template row
    auto* tplRow = new QHBoxLayout;
    m_templateCombo = new QComboBox(this);
    m_templateCombo->addItem("-- Select template --");
    for (const auto& t : m_templates)
        m_templateCombo->addItem(t.name);
    auto* insertBtn = new QPushButton("Insert", this);
    tplRow->addWidget(new QLabel("Template:", this));
    tplRow->addWidget(m_templateCombo, 1);
    tplRow->addWidget(insertBtn);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);

    connect(insertBtn, &QPushButton::clicked, this, &NewMacroDialog::onInsertTemplate);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        if (m_name->text().trimmed().isEmpty()) {
            QMessageBox::warning(this, "Validation", "Macro name is required.");
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    layout->addLayout(form);
    layout->addLayout(tplRow);
    layout->addWidget(m_editor, 1);
    layout->addWidget(buttons);
}

void NewMacroDialog::onInsertTemplate() {
    int idx = m_templateCombo->currentIndex() - 1; // -1 for placeholder
    if (idx < 0 || idx >= m_templates.size())
        return;
    m_editor->setPlainText(m_templates[idx].gcodeContent);
    if (m_categoryCombo->findText(m_templates[idx].category) < 0)
        m_categoryCombo->addItem(m_templates[idx].category);
    int ci = m_categoryCombo->findText(m_templates[idx].category);
    m_categoryCombo->setCurrentIndex(ci);
    if (m_description->text().isEmpty())
        m_description->setText(m_templates[idx].description);
    if (m_name->text().isEmpty())
        m_name->setText(m_templates[idx].name);
}

QString NewMacroDialog::macroName() const {
    return m_name->text().trimmed();
}
QString NewMacroDialog::gcodeContent() const {
    return m_editor->toPlainText();
}
QString NewMacroDialog::category() const {
    return m_categoryCombo->currentText().trimmed();
}
QString NewMacroDialog::description() const {
    return m_description->text().trimmed();
}

} // namespace kmm
