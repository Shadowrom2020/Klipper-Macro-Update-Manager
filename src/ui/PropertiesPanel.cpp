// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/PropertiesPanel.h"
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QVBoxLayout>

namespace kmm {

PropertiesPanel::PropertiesPanel(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(6, 6, 6, 6);

    auto* group = new QGroupBox("Macro Properties", this);
    auto* form = new QFormLayout(group);

    m_nameLabel = new QLabel(this);
    m_nameLabel->setWordWrap(true);
    m_categoryCombo = new QComboBox(this);
    m_categoryCombo->setEditable(true);
    m_descriptionEdit = new QTextEdit(this);
    m_descriptionEdit->setMaximumHeight(100);
    m_descriptionEdit->setReadOnly(true);
    m_editDescriptionButton = new QPushButton("Edit Description...", this);
    m_versionLabel = new QLabel(this);
    m_createdLabel = new QLabel(this);
    m_modifiedLabel = new QLabel(this);
    m_minFreediEdit = new QLineEdit(this);
    m_minFreediEdit->setPlaceholderText("any");
    m_minFreediEdit->setToolTip("Lowest FreeDi version this macro works with, e.g. 3.00.\n"
                                "Printers with an older FreeDi are not offered the update.");

    auto* descriptionContainer = new QWidget(this);
    auto* descriptionLayout = new QVBoxLayout(descriptionContainer);
    descriptionLayout->setContentsMargins(0, 0, 0, 0);
    descriptionLayout->setSpacing(6);
    descriptionLayout->addWidget(m_descriptionEdit);
    auto* descriptionButtonRow = new QHBoxLayout;
    descriptionButtonRow->addStretch();
    descriptionButtonRow->addWidget(m_editDescriptionButton);
    descriptionLayout->addLayout(descriptionButtonRow);

    form->addRow("Name:", m_nameLabel);
    form->addRow("Category:", m_categoryCombo);
    form->addRow("Description:", descriptionContainer);
    form->addRow("Version:", m_versionLabel);
    form->addRow("Min. FreeDi:", m_minFreediEdit);
    form->addRow("Created:", m_createdLabel);
    form->addRow("Modified:", m_modifiedLabel);

    layout->addWidget(group);
    layout->addStretch();

    // Commit a category when it is picked or typed and confirmed, not on every keystroke:
    // each change creates the category, so typing "Basic" used to leave "B", "Ba", … behind.
    connect(m_categoryCombo, &QComboBox::activated, this, &PropertiesPanel::onCategoryChanged);
    connect(m_categoryCombo->lineEdit(), &QLineEdit::editingFinished, this,
            &PropertiesPanel::onCategoryChanged);
    connect(m_minFreediEdit, &QLineEdit::editingFinished, this, [this] {
        const QString value = m_minFreediEdit->text().trimmed();
        if (m_blockSignals || value == m_shownMinFreedi)
            return;
        m_shownMinFreedi = value;
        emit minFreediChanged(value);
    });
    connect(m_editDescriptionButton, &QPushButton::clicked, this,
            &PropertiesPanel::onEditDescriptionClicked);
}

void PropertiesPanel::setCategories(const QStringList& categories) {
    m_blockSignals = true;
    QString current = m_categoryCombo->currentText();
    m_categoryCombo->clear();
    m_categoryCombo->addItem({});
    m_categoryCombo->addItems(categories);
    int idx = m_categoryCombo->findText(current);
    if (idx >= 0)
        m_categoryCombo->setCurrentIndex(idx);
    else
        m_categoryCombo->setCurrentText(current);
    m_blockSignals = false;
}

void PropertiesPanel::setMacro(const QString& name, const QString& cat, const QString& desc,
                               const QString& version, const QString& createdAt,
                               const QString& modifiedAt) {
    m_blockSignals = true;
    m_nameLabel->setText(name);
    int idx = m_categoryCombo->findText(cat);
    if (idx >= 0)
        m_categoryCombo->setCurrentIndex(idx);
    else
        m_categoryCombo->setCurrentText(cat);
    m_descriptionEdit->setPlainText(desc);
    m_versionLabel->setText(version);
    m_createdLabel->setText(createdAt);
    m_modifiedLabel->setText(modifiedAt);
    m_shownCategory = cat.trimmed();
    m_blockSignals = false;
}

void PropertiesPanel::setMinFreedi(const QString& minFreedi) {
    m_blockSignals = true;
    m_minFreediEdit->setText(minFreedi);
    m_shownMinFreedi = minFreedi.trimmed();
    m_blockSignals = false;
}

void PropertiesPanel::clear() {
    m_blockSignals = true;
    m_nameLabel->clear();
    m_categoryCombo->setCurrentIndex(0);
    m_descriptionEdit->clear();
    m_versionLabel->clear();
    m_createdLabel->clear();
    m_modifiedLabel->clear();
    m_minFreediEdit->clear();
    m_shownCategory.clear();
    m_shownMinFreedi.clear();
    m_blockSignals = false;
}

QString PropertiesPanel::category() const {
    return m_categoryCombo->currentText().trimmed();
}
QString PropertiesPanel::description() const {
    return m_descriptionEdit->toPlainText().trimmed();
}

void PropertiesPanel::onCategoryChanged() {
    if (m_blockSignals || category() == m_shownCategory)
        return;
    m_shownCategory = category();
    emit metadataChanged(category(), description());
}

void PropertiesPanel::onEditDescriptionClicked() {
    QDialog dialog(this);
    dialog.setWindowTitle("Edit Macro Description");
    dialog.resize(520, 300);

    auto* layout = new QVBoxLayout(&dialog);
    auto* editor = new QTextEdit(&dialog);
    editor->setPlainText(m_descriptionEdit->toPlainText());
    layout->addWidget(editor);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() == QDialog::Accepted) {
        m_descriptionEdit->setPlainText(editor->toPlainText());
        if (!m_blockSignals)
            emit metadataChanged(category(), description());
    }
}

} // namespace kmm
