// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/dialogs/SelectPrintersDialog.h"
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace kmm {

SelectPrintersDialog::SelectPrintersDialog(const QList<QPair<int, QString>>& projectList,
                                           const QList<int>& preselectedIds, QWidget* parent)
    : QDialog(parent) {
    setWindowTitle("Export PR Files as ZIP");
    setMinimumWidth(420);

    auto* root = new QVBoxLayout(this);

    auto* intro = new QLabel("Select the printers to include in the ZIP:", this);
    intro->setWordWrap(true);
    root->addWidget(intro);

    // Scrollable printer list
    auto* groupBox = new QGroupBox("Printers", this);
    groupBox->setLayout(new QVBoxLayout);
    for (const auto& [id, label] : projectList) {
        auto* chk = new QCheckBox(label, this);
        chk->setChecked(preselectedIds.contains(id));
        m_checks.append(chk);
        m_ids.append(id);
        groupBox->layout()->addWidget(chk);
    }

    auto* scroll = new QScrollArea(this);
    scroll->setWidget(groupBox);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    root->addWidget(scroll);

    // Select All / Clear row
    auto* selRow = new QHBoxLayout;
    auto* selAll = new QPushButton("Select All", this);
    auto* clrAll = new QPushButton("Clear", this);
    connect(selAll, &QPushButton::clicked, this, &SelectPrintersDialog::onSelectAll);
    connect(clrAll, &QPushButton::clicked, this, &SelectPrintersDialog::onClearAll);
    selRow->addWidget(selAll);
    selRow->addWidget(clrAll);
    selRow->addStretch();
    root->addLayout(selRow);

    auto* buttons = new QDialogButtonBox(this);
    auto* continueBtn = buttons->addButton("Continue", QDialogButtonBox::AcceptRole);
    buttons->addButton(QDialogButtonBox::Cancel);
    connect(continueBtn, &QPushButton::clicked, this, &SelectPrintersDialog::onAccept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);
}

void SelectPrintersDialog::onSelectAll() {
    for (auto* chk : m_checks)
        chk->setChecked(true);
}

void SelectPrintersDialog::onClearAll() {
    for (auto* chk : m_checks)
        chk->setChecked(false);
}

void SelectPrintersDialog::onAccept() {
    bool any = false;
    for (auto* chk : m_checks)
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

QList<int> SelectPrintersDialog::selectedIds() const {
    QList<int> result;
    for (int i = 0; i < m_checks.size(); ++i)
        if (m_checks[i]->isChecked())
            result.append(m_ids[i]);
    return result;
}

} // namespace kmm
