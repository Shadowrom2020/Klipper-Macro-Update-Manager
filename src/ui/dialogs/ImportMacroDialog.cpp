// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/dialogs/ImportMacroDialog.h"
#include "core/ImportExport.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace kmm {

ImportMacroDialog::ImportMacroDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle("Import Macros");
    setMinimumSize(580, 400);

    auto* layout = new QVBoxLayout(this);

    // Path row
    auto* pathRow = new QHBoxLayout;
    m_pathEdit = new QLineEdit(this);
    m_pathEdit->setPlaceholderText("Path to .json, .cfg, or directory…");
    auto* browseBtn = new QPushButton("Browse…", this);
    auto* previewBtn = new QPushButton("Preview", this);
    pathRow->addWidget(m_pathEdit, 1);
    pathRow->addWidget(browseBtn);
    pathRow->addWidget(previewBtn);

    m_previewLabel = new QLabel("No file selected", this);
    m_previewEdit = new QPlainTextEdit(this);
    m_previewEdit->setReadOnly(true);
    m_previewEdit->setMaximumHeight(180);

    auto* buttons = new QDialogButtonBox(this);
    auto* importBtn = buttons->addButton("Import Selected", QDialogButtonBox::AcceptRole);
    buttons->addButton(QDialogButtonBox::Cancel);

    connect(browseBtn, &QPushButton::clicked, this, &ImportMacroDialog::onBrowse);
    connect(previewBtn, &QPushButton::clicked, this, &ImportMacroDialog::onPreview);
    connect(importBtn, &QPushButton::clicked, this, &ImportMacroDialog::onImport);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    layout->addLayout(pathRow);
    layout->addWidget(m_previewLabel);
    layout->addWidget(m_previewEdit, 1);
    layout->addWidget(buttons);
}

void ImportMacroDialog::onBrowse() {
    QString filter = "Macro files (*.json *.cfg);;All files (*)";
    QString path =
        QFileDialog::getOpenFileName(this, "Select File or Directory", QDir::homePath(), filter);
    if (path.isEmpty()) {
        // Try directory
        path = QFileDialog::getExistingDirectory(this, "Select Directory", QDir::homePath());
    }
    if (!path.isEmpty())
        m_pathEdit->setText(path);
}

void ImportMacroDialog::onPreview() {
    QString path = m_pathEdit->text().trimmed();
    if (path.isEmpty())
        return;

    QFileInfo fi(path);
    if (fi.isDir()) {
        m_previewed = MacroImporter::importFromDirectory(path, "*.json");
        if (m_previewed.isEmpty())
            m_previewed = MacroImporter::importFromDirectory(path, "*.cfg");
    } else if (path.endsWith(".cfg", Qt::CaseInsensitive)) {
        m_previewed = MacroImporter::importCfg(path);
    } else {
        auto m = MacroImporter::importJson(path);
        m_previewed = m ? QList<Macro>{*m} : QList<Macro>{};
    }

    if (m_previewed.isEmpty()) {
        m_previewLabel->setText("No macros found.");
        m_previewEdit->clear();
        return;
    }

    m_previewLabel->setText(QString("Found %1 macro(s):").arg(m_previewed.size()));
    QStringList lines;
    for (const auto& mac : m_previewed)
        lines.append("  • " + mac.macroName);
    m_previewEdit->setPlainText(lines.join('\n'));
}

void ImportMacroDialog::onImport() {
    if (m_previewed.isEmpty()) {
        QMessageBox::information(this, "Import", "Run Preview first.");
        return;
    }
    m_selected = m_previewed;
    accept();
}

} // namespace kmm
