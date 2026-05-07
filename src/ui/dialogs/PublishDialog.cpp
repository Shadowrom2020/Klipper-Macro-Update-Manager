// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/dialogs/PublishDialog.h"
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace kmm {

PublishDialog::PublishDialog(const QList<QPair<int, QString>>& projectList, QWidget* parent)
    : QDialog(parent) {
    setWindowTitle("Publish as Pull Request");
    setMinimumWidth(480);

    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;

    m_branch = new QLineEdit(this);
    m_branch->setPlaceholderText("update-macros");
    m_title = new QLineEdit(this);
    m_title->setPlaceholderText("Update Klipper macros");
    m_description = new QTextEdit(this);
    m_description->setMaximumHeight(100);
    m_draft = new QCheckBox("Create as draft PR", this);

    form->addRow("Branch name *", m_branch);
    form->addRow("PR title *", m_title);
    form->addRow("Description", m_description);
    form->addRow({}, m_draft);

    // Project selection
    auto* projGroup = new QGroupBox("Printers to include", this);
    projGroup->setLayout(new QVBoxLayout);
    for (const auto& [id, name] : projectList) {
        auto* chk = new QCheckBox(name, this);
        chk->setChecked(true);
        m_projectChecks.append(chk);
        m_projectIds.append(id);
        projGroup->layout()->addWidget(chk);
    }

    // Select All / Clear row
    auto* selRow = new QHBoxLayout;
    auto* selAll = new QPushButton("Select All", this);
    auto* clrAll = new QPushButton("Clear", this);
    connect(selAll, &QPushButton::clicked, this, &PublishDialog::onSelectAll);
    connect(clrAll, &QPushButton::clicked, this, &PublishDialog::onClearAll);
    selRow->addWidget(selAll);
    selRow->addWidget(clrAll);
    selRow->addStretch();

    auto* buttons = new QDialogButtonBox(this);
    auto* continueBtn = buttons->addButton("Continue", QDialogButtonBox::AcceptRole);
    buttons->addButton(QDialogButtonBox::Cancel);
    connect(continueBtn, &QPushButton::clicked, this, &PublishDialog::onAccept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    layout->addLayout(form);
    layout->addWidget(projGroup);
    layout->addLayout(selRow);
    layout->addWidget(buttons);
}

void PublishDialog::onSelectAll() {
    for (auto* chk : m_projectChecks)
        chk->setChecked(true);
}

void PublishDialog::onClearAll() {
    for (auto* chk : m_projectChecks)
        chk->setChecked(false);
}

void PublishDialog::onAccept() {
    if (m_branch->text().trimmed().isEmpty() || m_title->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, "Validation", "Branch name and PR title are required.");
        return;
    }

    bool any = false;
    for (auto* chk : m_projectChecks)
        if (chk->isChecked()) {
            any = true;
            break;
        }

    if (!any) {
        QMessageBox::warning(this, "No Printers Selected", "Select at least one printer.");
        return;
    }

    accept();
}

PublishParams PublishDialog::params() const {
    PublishParams p;
    p.branchName = m_branch->text().trimmed();
    p.prTitle = m_title->text().trimmed();
    p.prDescription = m_description->toPlainText().trimmed();
    p.draft = m_draft->isChecked();
    for (int i = 0; i < m_projectChecks.size(); ++i)
        if (m_projectChecks[i]->isChecked())
            p.projectIds.append(m_projectIds[i]);
    return p;
}

} // namespace kmm
