// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/dialogs/NewProjectDialog.h"
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QVBoxLayout>

namespace kmm {

NewProjectDialog::NewProjectDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle("New Printer Project");
    setMinimumWidth(380);

    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;

    m_name = new QLineEdit(this);
    m_description = new QLineEdit(this);
    m_vendor = new QLineEdit(this);
    m_model = new QLineEdit(this);

    m_name->setPlaceholderText("e.g. My FreeDi Plus4");
    m_vendor->setPlaceholderText("e.g. freedi");
    m_model->setPlaceholderText("e.g. plus4");

    form->addRow("Project name *", m_name);
    form->addRow("Description", m_description);
    form->addRow("Vendor *", m_vendor);
    form->addRow("Model *", m_model);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);

    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        if (m_name->text().trimmed().isEmpty() || m_vendor->text().trimmed().isEmpty() ||
            m_model->text().trimmed().isEmpty()) {
            QMessageBox::warning(this, "Validation", "Name, Vendor, and Model are required.");
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    layout->addLayout(form);
    layout->addWidget(buttons);
}

QString NewProjectDialog::name() const {
    return m_name->text().trimmed();
}
QString NewProjectDialog::description() const {
    return m_description->text().trimmed();
}
QString NewProjectDialog::vendor() const {
    return m_vendor->text().trimmed();
}
QString NewProjectDialog::model() const {
    return m_model->text().trimmed();
}

} // namespace kmm
