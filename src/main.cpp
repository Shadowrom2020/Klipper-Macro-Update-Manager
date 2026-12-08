// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "persistence/Database.h"
#include "ui/MainWindow.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QStyle>
#include <QStyleHints>
#include <QtGlobal>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

int main(int argc, char* argv[]) {
    QString databasePath;
#ifdef Q_OS_WIN
    wchar_t modulePath[MAX_PATH] = {};
    const DWORD modulePathLen = GetModuleFileNameW(nullptr, modulePath, MAX_PATH);

    QString executablePath;
    if (modulePathLen > 0 && modulePathLen < MAX_PATH) {
        executablePath = QString::fromWCharArray(modulePath, static_cast<int>(modulePathLen));
    } else {
        // Fallback when WinAPI path lookup fails.
        executablePath =
            QFileInfo(QDir::cleanPath(QString::fromLocal8Bit(argv[0]))).absoluteFilePath();
    }

    const QString baseDir = QFileInfo(executablePath).absolutePath();
    const QString dataDir = baseDir + "/data";
    const QString configDir = dataDir + "/.config/klipper-macro-manager";

    QDir().mkpath(configDir);
    databasePath = configDir + "/macro_manager.db";
#endif

    // High-DPI support
    QApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    QApplication app(argc, argv);
    app.setApplicationName("Klipper Macro Update Manager");
    app.setApplicationVersion("1.0.2");
    app.setOrganizationName("KlipperVault");
    app.setOrganizationDomain("org.klippervault");

    app.setDesktopSettingsAware(true);

    // Refresh the widget palette when the desktop color scheme changes.
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    QObject::connect(app.styleHints(), &QStyleHints::colorSchemeChanged, &app,
                     [&app]() { app.setPalette(app.style()->standardPalette()); });
#endif

    // Open the database (Windows uses explicit portable path; others use default).
#ifdef Q_OS_WIN
    kmm::Database db(databasePath);
#else
    kmm::Database db;
#endif

    kmm::MainWindow window(db);
    window.show();

    return app.exec();
}
