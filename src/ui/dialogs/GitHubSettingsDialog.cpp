// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/dialogs/GitHubSettingsDialog.h"
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QVBoxLayout>

namespace kmm {

GitHubSettingsDialog::GitHubSettingsDialog(const QString& currentToken, const QString& currentRepo,
                                           QWidget* parent)
    : QDialog(parent) {
    setWindowTitle("GitHub Connection Settings");
    setMinimumWidth(440);

    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;

    m_token = new QLineEdit(this);
    m_token->setEchoMode(QLineEdit::Password);
    m_token->setPlaceholderText("ghp_xxxxxxxxxxxx");
    if (!currentToken.isEmpty())
        m_token->setText(currentToken);

    m_repo = new QLineEdit(this);
    m_repo->setPlaceholderText("owner/repository");
    m_repo->setText(currentRepo);

    form->addRow("Personal access token *", m_token);
    form->addRow("Target repository *", m_repo);

    auto* hint =
        new QLabel("<small>Token needs: <b>repo</b> and <b>pull_request</b> scopes.</small>", this);
    hint->setWordWrap(true);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        if (m_token->text().trimmed().isEmpty() || m_repo->text().trimmed().isEmpty()) {
            QMessageBox::warning(this, "Validation", "Token and target repository are required.");
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    layout->addLayout(form);
    layout->addWidget(hint);
    layout->addWidget(buttons);
}

QString GitHubSettingsDialog::token() const {
    return m_token->text().trimmed();
}
QString GitHubSettingsDialog::targetRepo() const {
    return m_repo->text().trimmed();
}

} // namespace kmm
