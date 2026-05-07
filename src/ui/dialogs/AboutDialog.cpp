// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/dialogs/AboutDialog.h"

#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QFile>
#include <QLabel>
#include <QPlainTextEdit>
#include <QTabWidget>
#include <QVBoxLayout>

namespace kmm {

AboutDialog::AboutDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle("About Klipper Macro Update Manager");
    setMinimumSize(600, 480);
    resize(680, 520);

    auto* layout = new QVBoxLayout(this);

    // ── App info ──────────────────────────────────────────────────────────────
    auto* infoLabel = new QLabel(this);
    infoLabel->setTextFormat(Qt::RichText);
    infoLabel->setAlignment(Qt::AlignCenter);
    const QString appVersion = QCoreApplication::applicationVersion();
    infoLabel->setText(
        QString("<h2>Klipper Macro Update Manager</h2>"
                "<p><b>Version:</b> %1</p>"
                "<p><b>Copyright &copy; 2024&ndash;2026 J&uuml;rgen Herrmann</b></p>"
                "<p>A desktop application for managing, editing and publishing<br>"
                "Klipper printer macros via GitHub Pull Requests.</p>"
                "<p><a href=\"https://github.com/Shadowrom2020/Klipper-Macro-Update-Manager\">"
                "https://github.com/Shadowrom2020/Klipper-Macro-Update-Manager</a></p>")
            .arg(appVersion.toHtmlEscaped()));
    infoLabel->setOpenExternalLinks(true);
    layout->addWidget(infoLabel);

    // ── Tabs: License ─────────────────────────────────────────────────────────
    auto* tabs = new QTabWidget(this);

    auto* licenseView = new QPlainTextEdit(tabs);
    licenseView->setReadOnly(true);
    QFont mono("Monospace");
    mono.setStyleHint(QFont::TypeWriter);
    mono.setPointSize(9);
    licenseView->setFont(mono);

    QFile licenseFile(":/LICENSE");
    if (licenseFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        licenseView->setPlainText(QString::fromUtf8(licenseFile.readAll()));
        licenseFile.close();
    } else {
        licenseView->setPlainText(
            "GNU Affero General Public License v3.0\n\n"
            "This program is free software: you can redistribute it and/or modify\n"
            "it under the terms of the GNU Affero General Public License as published\n"
            "by the Free Software Foundation, either version 3 of the License, or\n"
            "(at your option) any later version.\n\n"
            "See <https://www.gnu.org/licenses/agpl-3.0.html> for the full text.");
    }

    tabs->addTab(licenseView, "License (AGPL-3.0)");
    layout->addWidget(tabs);

    // ── Close button ──────────────────────────────────────────────────────────
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::accept);
    layout->addWidget(buttons);
}

} // namespace kmm
