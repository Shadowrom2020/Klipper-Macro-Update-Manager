// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "core/ProjectManager.h"
#include "github/GitHubAuthManager.h"
#include "github/PRWorkflow.h"
#include "persistence/Database.h"
#include "ui/MacroEditorWidget.h"
#include "ui/ProjectExplorer.h"
#include "ui/PropertiesPanel.h"
#include "ui/dialogs/AboutDialog.h"

#include <QLabel>
#include <QMainWindow>
#include <QProgressDialog>
#include <QThread>
#include <optional>

namespace kmm {

class MainWindow : public QMainWindow {
    Q_OBJECT
  public:
    explicit MainWindow(Database& db, QWidget* parent = nullptr);
    ~MainWindow() override;

  private slots:
    // Project
    void onNewProject();
    void onDeleteProject();

    // Macro
    void onNewMacro();
    void onImportMacros();
    void onDeleteMacro();
    void onMacroSaved(const QString& content);
    void onEditorFind();
    void onEditorReplace();
    void onEditorSave();

    // Properties
    void onMetadataChanged(const QString& category, const QString& description);

    // Explorer
    void onProjectSelected(int projectId);
    void onMacroSelected(int macroId);

    // GitHub
    void onGitHubSettings();
    void onSyncFromGitHub();
    void onPublishPR();
    void onExportZip();
    void onExportCfg();

    // Publish worker
    void onPublishProgress(const QString& msg);
    void onPublishFinished(const QString& prUrl, int prNumber);
    void onPublishFailed(const QString& error);
    void onSyncFinished(int macrosSynced);
    void onSyncFailed(const QString& error);
    void onAbout();

  private:
    void setupUi();
    void setupMenus();
    void refreshCategories();

    Database& m_db;
    ProjectManager m_pm;
    GitHubAuthManager m_auth;
    PRWorkflow m_workflow;

    ProjectExplorer* m_explorer{nullptr};
    MacroEditorWidget* m_editor{nullptr};
    PropertiesPanel* m_properties{nullptr};
    QLabel* m_statusLabel{nullptr};

    std::optional<int> m_currentProjectId;
    std::optional<int> m_currentMacroId;

    QThread* m_publishThread{nullptr};
};

} // namespace kmm
