// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/MainWindow.h"
#include "core/ImportExport.h"
#include "core/TemplateLibrary.h"
#include "ui/dialogs/GitHubSettingsDialog.h"
#include "ui/dialogs/ImportMacroDialog.h"
#include "ui/dialogs/NewMacroDialog.h"
#include "ui/dialogs/NewProjectDialog.h"
#include "ui/dialogs/PublishDialog.h"
#include "ui/dialogs/SelectPrintersDialog.h"
#include "ui/dialogs/TemplateSelectionDialog.h"

#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QInputDialog>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QObject>
#include <QProgressDialog>
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>
#include <QTextCursor>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <functional>

namespace kmm {

// ── Background publish worker ─────────────────────────────────────────────────
class PublishWorker : public QObject {
    Q_OBJECT
  public:
    PublishWorker(const QString& dbPath, const QList<int>& ids, const QString& branch,
                  const QString& title, const QString& desc, bool draft)
        : m_dbPath(dbPath), m_ids(ids), m_branch(branch), m_title(title), m_desc(desc),
          m_draft(draft) {}

  public slots:
    void run() {
        try {
            Database wdb(m_dbPath);
            ProjectManager wpm(wdb);
            GitHubAuthManager wauth(wdb);
            PRWorkflow wfl(wpm, wauth);

            auto result =
                wfl.createPrForProjects(m_ids, m_branch, m_title, m_desc, m_draft,
                                        [this](const QString& msg) { emit progress(msg); });

            emit finished(result.prUrl, result.prNumber);
        } catch (const std::exception& e) {
            emit failed(QString::fromStdString(e.what()));
        }
    }

  signals:
    void progress(const QString& msg);
    void finished(const QString& prUrl, int prNumber);
    void failed(const QString& error);

  private:
    QString m_dbPath;
    QList<int> m_ids;
    QString m_branch, m_title, m_desc;
    bool m_draft;
};

// ── Background sync worker ─────────────────────────────────────────────────────
class SyncWorker : public QObject {
    Q_OBJECT
  public:
    SyncWorker(const QString& dbPath, PRWorkflow* workflow)
        : m_dbPath(dbPath), m_workflow(workflow) {}

  public slots:
    void run() {
        try {
            int synced =
                m_workflow->syncFromRemote([this](const QString& msg) { emit progress(msg); });
            emit finished(synced);
        } catch (const std::exception& e) {
            emit failed(QString::fromStdString(e.what()));
        }
    }

  signals:
    void progress(const QString& msg);
    void finished(int macrosSynced);
    void failed(const QString& error);

  private:
    QString m_dbPath;
    PRWorkflow* m_workflow;
};

// ── MainWindow ────────────────────────────────────────────────────────────────
MainWindow::MainWindow(Database& db, QWidget* parent)
    : QMainWindow(parent), m_db(db), m_pm(db), m_auth(db), m_workflow(m_pm, m_auth) {
    setWindowTitle("Klipper Macro Update Manager");
    resize(1200, 800);

    setupUi();
    setupMenus();

    // Status bar
    m_statusLabel = new QLabel(this);
    statusBar()->addWidget(m_statusLabel);

    // Auto-guess categories on startup
    int guessed = m_pm.guessAndApplyCategoriesForAll();
    if (guessed > 0)
        m_statusLabel->setText(QString("Auto-guessed categories for %1 macro(s)").arg(guessed));
}

MainWindow::~MainWindow() {
    if (m_publishThread && m_publishThread->isRunning()) {
        m_publishThread->quit();
        m_publishThread->wait(3000);
    }
}

// ── UI setup ──────────────────────────────────────────────────────────────────
void MainWindow::setupUi() {
    auto* central = new QWidget(this);
    auto* mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(0, 0, 0, 0);

    auto* splitter = new QSplitter(Qt::Horizontal, central);

    m_explorer = new ProjectExplorer(m_pm, this);
    m_editor = new MacroEditorWidget(this);
    m_properties = new PropertiesPanel(this);

    auto* editorPane = new QWidget(this);
    auto* editorPaneLayout = new QVBoxLayout(editorPane);
    editorPaneLayout->setContentsMargins(0, 0, 0, 0);
    editorPaneLayout->setSpacing(6);

    auto* editorToolbar = new QWidget(editorPane);
    auto* toolbarLayout = new QHBoxLayout(editorToolbar);
    toolbarLayout->setContentsMargins(6, 6, 6, 0);
    toolbarLayout->setSpacing(6);

    auto* findButton = new QToolButton(editorToolbar);
    findButton->setIcon(style()->standardIcon(QStyle::SP_FileDialogContentsView));
    findButton->setToolTip("Find");
    connect(findButton, &QToolButton::clicked, this, &MainWindow::onEditorFind);
    toolbarLayout->addWidget(findButton);

    auto* replaceButton = new QToolButton(editorToolbar);
    replaceButton->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
    replaceButton->setToolTip("Replace");
    connect(replaceButton, &QToolButton::clicked, this, &MainWindow::onEditorReplace);
    toolbarLayout->addWidget(replaceButton);

    auto* saveButton = new QToolButton(editorToolbar);
    auto* saveAction =
        new QAction(style()->standardIcon(QStyle::SP_DialogSaveButton), "Save Macro", this);
    saveAction->setShortcut(QKeySequence::Save);
    saveAction->setToolTip("Save Macro (Ctrl+S)");
    connect(saveAction, &QAction::triggered, this, &MainWindow::onEditorSave);
    addAction(saveAction);
    saveButton->setDefaultAction(saveAction);
    toolbarLayout->addWidget(saveButton);

    toolbarLayout->addStretch();
    editorPaneLayout->addWidget(editorToolbar);
    editorPaneLayout->addWidget(m_editor);

    splitter->addWidget(m_explorer);
    splitter->addWidget(editorPane);
    splitter->addWidget(m_properties);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 3);
    splitter->setStretchFactor(2, 1);

    mainLayout->addWidget(splitter);
    setCentralWidget(central);

    connect(m_explorer, &ProjectExplorer::projectSelected, this, &MainWindow::onProjectSelected);
    connect(m_explorer, &ProjectExplorer::macroSelected, this, &MainWindow::onMacroSelected);
    connect(m_editor, &MacroEditorWidget::macroSaved, this, &MainWindow::onMacroSaved);
    connect(m_properties, &PropertiesPanel::metadataChanged, this, &MainWindow::onMetadataChanged);
    connect(m_properties, &PropertiesPanel::minFreediChanged, this, [this](const QString& value) {
        if (!m_currentMacroId)
            return;
        m_pm.setMinFreedi(*m_currentMacroId, value);
        m_statusLabel->setText("Minimum FreeDi version updated");
    });
    // categories or a macro's category changed in the tree: update the panel, keep the editor
    connect(m_explorer, &ProjectExplorer::structureChanged, this, [this] {
        refreshCategories();
        if (!m_currentMacroId)
            return;
        if (auto mac = m_pm.getMacro(*m_currentMacroId))
            m_properties->setMacro(mac->macroName, mac->category, mac->description, mac->version,
                                   mac->createdAt.toString(Qt::ISODate),
                                   mac->modifiedAt.toString(Qt::ISODate));
    });
}

void MainWindow::setupMenus() {
    // File
    QMenu* fileMenu = menuBar()->addMenu("&File");
    QAction* newPrinterAction =
        fileMenu->addAction("New Printer…", this, &MainWindow::onNewProject);
    newPrinterAction->setShortcut(QKeySequence::New);
    fileMenu->addAction("Delete Printer", this, &MainWindow::onDeleteProject);
    fileMenu->addSeparator();
    fileMenu->addAction("GitHub Connection…", this, &MainWindow::onGitHubSettings);
    fileMenu->addAction("Sync from GitHub", this, &MainWindow::onSyncFromGitHub);
    fileMenu->addSeparator();
    QAction* exitAction = fileMenu->addAction("Exit", qApp, &QApplication::quit);
    exitAction->setShortcut(QKeySequence::Quit);

    // Edit
    QMenu* editMenu = menuBar()->addMenu("&Edit");
    editMenu->addAction("New Macro…", this, &MainWindow::onNewMacro);
    editMenu->addAction("Import Macros…", this, &MainWindow::onImportMacros);
    editMenu->addSeparator();
    editMenu->addAction("Delete Macro", this, &MainWindow::onDeleteMacro);

    // Publish
    QMenu* pubMenu = menuBar()->addMenu("&Publish");
    pubMenu->addAction("Publish as PR…", this, &MainWindow::onPublishPR);
    pubMenu->addAction("Export PR as ZIP…", this, &MainWindow::onExportZip);
    pubMenu->addSeparator();
    pubMenu->addAction("Export compiled macros.cfg…", this, &MainWindow::onExportCfg);
    // Help
    QMenu* helpMenu = menuBar()->addMenu("&Help");
    helpMenu->addAction("About\u2026", this, &MainWindow::onAbout);
}

void MainWindow::refreshCategories() {
    m_properties->setCategories(m_pm.listCategories());
}

// ── Project handlers ──────────────────────────────────────────────────────────
void MainWindow::onNewProject() {
    NewProjectDialog dlg(this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    try {
        int id = m_pm.createProject(dlg.name(), dlg.description(), dlg.vendor(), dlg.model());
        m_explorer->refresh();
        m_statusLabel->setText(QString("Created project '%1'").arg(dlg.name()));
        (void)id;
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Error", e.what());
    }
}

void MainWindow::onDeleteProject() {
    if (!m_currentProjectId) {
        QMessageBox::information(this, "Info", "Select a project first.");
        return;
    }
    auto proj = m_pm.getProject(*m_currentProjectId);
    if (!proj)
        return;
    if (QMessageBox::question(this, "Delete Printer",
                              QString("Delete printer '%1' and ALL its macros?").arg(proj->name),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;
    m_pm.deleteProject(*m_currentProjectId);
    m_currentProjectId.reset();
    m_currentMacroId.reset();
    m_editor->clear();
    m_properties->clear();
    m_explorer->refresh();
}

// ── Macro handlers ────────────────────────────────────────────────────────────
void MainWindow::onNewMacro() {
    if (!m_currentProjectId) {
        QMessageBox::information(this, "Info", "Select a project first.");
        return;
    }
    NewMacroDialog dlg(m_pm.listCategories(), TemplateLibrary::allTemplates(), this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    try {
        m_pm.createMacro(*m_currentProjectId, dlg.macroName(), dlg.gcodeContent(), "macros.cfg",
                         dlg.category(), dlg.description());
        m_explorer->refresh();
        refreshCategories();
        m_statusLabel->setText("Macro created: " + dlg.macroName());
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Error", e.what());
    }
}

void MainWindow::onImportMacros() {
    if (!m_currentProjectId) {
        QMessageBox::information(this, "Info", "Select a project first.");
        return;
    }
    ImportMacroDialog dlg(this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    int imported = 0;
    for (const auto& m : dlg.selectedMacros()) {
        try {
            m_pm.createMacro(*m_currentProjectId, m.macroName, m.gcodeContent, m.sourceFile,
                             m.category, m.description, m.version);
            ++imported;
        } catch (...) {
        }
    }
    m_explorer->refresh();
    refreshCategories();
    m_statusLabel->setText(QString("Imported %1 macro(s)").arg(imported));
}

void MainWindow::onDeleteMacro() {
    if (!m_currentMacroId) {
        QMessageBox::information(this, "Info", "Select a macro first.");
        return;
    }
    auto mac = m_pm.getMacro(*m_currentMacroId);
    if (!mac)
        return;
    if (QMessageBox::question(this, "Delete Macro",
                              QString("Delete macro '%1'?").arg(mac->macroName),
                              QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;
    m_pm.deleteMacro(*m_currentMacroId);
    m_currentMacroId.reset();
    m_editor->clear();
    m_properties->clear();
    m_explorer->refresh();
}

void MainWindow::onMacroSaved(const QString& content) {
    if (!m_currentMacroId)
        return;
    try {
        m_pm.updateMacro(*m_currentMacroId, content);
        m_statusLabel->setText("Macro saved");
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Save Error", e.what());
    }
}

void MainWindow::onEditorFind() {
    bool ok = false;
    const QString text =
        QInputDialog::getText(this, "Find", "Find text:", QLineEdit::Normal, QString(), &ok);
    if (!ok || text.isEmpty())
        return;

    m_editor->moveCursor(QTextCursor::Start);
    if (!m_editor->find(text)) {
        QMessageBox::information(this, "Find", "No matches found.");
    }
}

void MainWindow::onEditorReplace() {
    bool ok = false;
    const QString findText =
        QInputDialog::getText(this, "Replace", "Find text:", QLineEdit::Normal, QString(), &ok);
    if (!ok || findText.isEmpty())
        return;

    const QString replaceText =
        QInputDialog::getText(this, "Replace", "Replace with:", QLineEdit::Normal, QString(), &ok);
    if (!ok)
        return;

    QTextDocument* doc = m_editor->document();
    QTextCursor cursor(doc);
    int count = 0;

    while (true) {
        cursor = doc->find(findText, cursor);
        if (cursor.isNull())
            break;
        cursor.insertText(replaceText);
        ++count;
    }

    if (count > 0) {
        QMessageBox::information(this, "Replace", QString("Replaced %1 occurrence(s)").arg(count));
    } else {
        QMessageBox::information(this, "Replace", "No matches found.");
    }
}

void MainWindow::onEditorSave() {
    onMacroSaved(m_editor->content());
}

// ── Properties handler ────────────────────────────────────────────────────────
void MainWindow::onMetadataChanged(const QString& category, const QString& description) {
    if (!m_currentMacroId)
        return;
    m_pm.updateMacro(*m_currentMacroId, std::nullopt, std::nullopt, category, description);
    m_pm.addCategory(category);
    refreshCategories();
    m_explorer->refresh(); // the macro may now sit in another category
    m_statusLabel->setText("Macro metadata updated");
}

// ── Explorer handlers ─────────────────────────────────────────────────────────
void MainWindow::onProjectSelected(int projectId) {
    m_currentProjectId = projectId;
    m_currentMacroId.reset();
    m_editor->clear();
    m_properties->clear();
}

void MainWindow::onMacroSelected(int macroId) {
    auto mac = m_pm.getMacro(macroId);
    if (!mac)
        return;
    m_currentMacroId = macroId;
    m_currentProjectId = mac->projectId;
    refreshCategories();
    m_editor->setContent(mac->gcodeContent);

    // Guess category if missing
    if (mac->category.isEmpty()) {
        auto guess = m_pm.guessCategoryForMacro(mac->macroName, mac->projectId);
        if (guess) {
            m_pm.updateMacro(macroId, std::nullopt, std::nullopt, *guess);
            mac->category = *guess;
            // move it in the tree, but not while the tree is still handling the click
            QTimer::singleShot(0, m_explorer, &ProjectExplorer::refresh);
        }
    }

    m_properties->setMacro(mac->macroName, mac->category, mac->description, mac->version,
                           mac->createdAt.toString(Qt::ISODate),
                           mac->modifiedAt.toString(Qt::ISODate));
    m_properties->setMinFreedi(mac->minFreedi);
}

// ── GitHub handlers ───────────────────────────────────────────────────────────
void MainWindow::onGitHubSettings() {
    auto stored = m_auth.getStoredToken();
    QString currentToken = stored ? stored->first : QString{};
    GitHubSettingsDialog dlg(currentToken, m_auth.getTargetRepo(), this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    try {
        auto [uid, uname] = m_auth.storePersonalAccessToken(dlg.token(), dlg.targetRepo());
        m_statusLabel->setText(QString("Connected as %1").arg(uname));
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "GitHub Error", e.what());
    }
}

void MainWindow::onSyncFromGitHub() {
    if (!m_auth.isAuthenticated()) {
        QMessageBox::warning(this, "Not Connected",
                             "Connect to GitHub first via File → GitHub Connection.");
        return;
    }

    // Launch sync in a background thread
    auto* progress = new QProgressDialog("Syncing from GitHub…", "Cancel", 0, 0, this);
    progress->setWindowModality(Qt::WindowModal);
    progress->show();

    m_publishThread = new QThread(this);
    auto* worker = new SyncWorker(m_db.path(), &m_workflow);
    worker->moveToThread(m_publishThread);

    connect(m_publishThread, &QThread::started, worker, &SyncWorker::run);
    connect(worker, &SyncWorker::progress, this,
            [progress](const QString& msg) { progress->setLabelText(msg); });
    connect(worker, &SyncWorker::finished, this, &MainWindow::onSyncFinished);
    connect(worker, &SyncWorker::failed, this, &MainWindow::onSyncFailed);

    connect(worker, &SyncWorker::finished, progress, &QProgressDialog::hide);
    connect(worker, &SyncWorker::failed, progress, &QProgressDialog::hide);
    connect(worker, &SyncWorker::finished, m_publishThread, &QThread::quit);
    connect(worker, &SyncWorker::failed, m_publishThread, &QThread::quit);
    connect(m_publishThread, &QThread::finished, worker, &QObject::deleteLater);
    connect(m_publishThread, &QThread::finished, m_publishThread, &QObject::deleteLater);
    connect(progress, &QProgressDialog::canceled, m_publishThread, &QThread::quit);

    m_publishThread->start();
}

void MainWindow::onPublishPR() {
    if (!m_auth.isAuthenticated()) {
        QMessageBox::warning(this, "Not Connected",
                             "Connect to GitHub first via File → GitHub Connection.");
        return;
    }

    // Build project list
    QList<QPair<int, QString>> projectList;
    for (const auto& p : m_pm.listProjects())
        projectList.push_back({p.id, QString("%1 [%2/%3]").arg(p.name, p.vendor, p.model)});

    if (projectList.isEmpty()) {
        QMessageBox::information(this, "Publish", "No projects to publish.");
        return;
    }

    PublishDialog dlg(projectList, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    auto params = dlg.params();
    if (params.projectIds.isEmpty()) {
        QMessageBox::warning(this, "Publish", "Select at least one printer.");
        return;
    }

    // Launch background worker
    auto* progress = new QProgressDialog("Publishing…", "Cancel", 0, 0, this);
    progress->setWindowModality(Qt::WindowModal);
    progress->show();

    m_publishThread = new QThread(this);
    auto* worker = new PublishWorker(m_db.path(), params.projectIds, params.branchName,
                                     params.prTitle, params.prDescription, params.draft);
    worker->moveToThread(m_publishThread);

    connect(m_publishThread, &QThread::started, worker, &PublishWorker::run);
    connect(worker, &PublishWorker::progress, this, &MainWindow::onPublishProgress);
    connect(worker, &PublishWorker::finished, this, &MainWindow::onPublishFinished);
    connect(worker, &PublishWorker::failed, this, &MainWindow::onPublishFailed);

    connect(worker, &PublishWorker::finished, progress, &QProgressDialog::hide);
    connect(worker, &PublishWorker::failed, progress, &QProgressDialog::hide);
    connect(worker, &PublishWorker::finished, m_publishThread, &QThread::quit);
    connect(worker, &PublishWorker::failed, m_publishThread, &QThread::quit);
    connect(m_publishThread, &QThread::finished, worker, &QObject::deleteLater);
    connect(m_publishThread, &QThread::finished, m_publishThread, &QObject::deleteLater);
    connect(progress, &QProgressDialog::canceled, m_publishThread, &QThread::quit);

    m_publishThread->start();
}

void MainWindow::onPublishProgress(const QString& msg) {
    m_statusLabel->setText(msg);
}

void MainWindow::onPublishFinished(const QString& prUrl, int prNumber) {
    QDialog dlg(this);
    dlg.setWindowTitle("Published");
    auto* layout = new QVBoxLayout(&dlg);

    auto* msg =
        new QLabel(QString("Pull Request <b>#%1</b> created successfully!").arg(prNumber), &dlg);
    layout->addWidget(msg);

    auto* link = new QLabel(QString("<a href=\"%1\">%1</a>").arg(prUrl.toHtmlEscaped()), &dlg);
    link->setTextFormat(Qt::RichText);
    link->setTextInteractionFlags(Qt::TextBrowserInteraction);
    link->setOpenExternalLinks(true);
    layout->addWidget(link);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    layout->addWidget(buttons);

    dlg.exec();
    m_statusLabel->setText(QString("PR #%1 created").arg(prNumber));
}

void MainWindow::onPublishFailed(const QString& error) {
    QMessageBox::critical(this, "Publish Failed", error);
    m_statusLabel->setText("Publish failed");
}

void MainWindow::onSyncFinished(int macrosSynced) {
    m_explorer->refresh();
    refreshCategories();
    QMessageBox::information(
        this, "Sync Complete",
        QString("Successfully synced %1 macro(s) from GitHub.").arg(macrosSynced));
    m_statusLabel->setText(QString("Synced %1 macro(s) from GitHub").arg(macrosSynced));
}

void MainWindow::onSyncFailed(const QString& error) {
    QMessageBox::critical(this, "Sync Failed", error);
    m_statusLabel->setText("Sync failed");
}

void MainWindow::onExportZip() {
    const auto projects = m_pm.listProjects();
    if (projects.isEmpty()) {
        QMessageBox::information(this, "Export", "No projects to export.");
        return;
    }

    // Build (id, label) list for the selection dialog
    QList<QPair<int, QString>> projectList;
    for (const auto& p : projects)
        projectList.push_back({p.id, QString("%1 [%2/%3]").arg(p.name, p.vendor, p.model)});

    // Pre-select the currently active project (if any)
    QList<int> preselected;
    if (m_currentProjectId)
        preselected.append(*m_currentProjectId);

    SelectPrintersDialog selDlg(projectList, preselected, this);
    if (selDlg.exec() != QDialog::Accepted)
        return;

    const QList<int> ids = selDlg.selectedIds();
    if (ids.isEmpty())
        return;

    // Build a sensible default filename
    QString defaultName;
    if (ids.size() == 1) {
        for (const auto& p : projects)
            if (p.id == ids.first()) {
                defaultName = QString("%1-%2-pr-files.zip").arg(p.vendor, p.model);
                break;
            }
    } else {
        defaultName = QString("%1-printers-pr-files.zip").arg(ids.size());
    }

    QString path = QFileDialog::getSaveFileName(
        this, "Export PR Files as ZIP", QDir::homePath() + "/" + defaultName, "ZIP files (*.zip)");
    if (path.isEmpty())
        return;
    if (!path.endsWith(".zip", Qt::CaseInsensitive))
        path += ".zip";

    bool ok = m_workflow.exportPayloadZip(ids, path);
    if (ok) {
        m_statusLabel->setText("Exported ZIP: " + path);
        QMessageBox::information(
            this, "Export Complete",
            QString("Created ZIP:\n%1\n\nPrinters: %2").arg(path).arg(ids.size()));
    } else {
        QMessageBox::warning(this, "Export", "Export failed.");
    }
}

void MainWindow::onExportCfg() {
    if (!m_currentProjectId) {
        QMessageBox::information(this, "Export", "Select a project first.");
        return;
    }
    QString path = QFileDialog::getSaveFileName(
        this, "Export macros.cfg", QDir::homePath() + "/macros.cfg", "Klipper config (*.cfg)");
    if (path.isEmpty())
        return;

    auto macros = m_pm.listMacros(*m_currentProjectId);
    auto proj = m_pm.getProject(*m_currentProjectId);
    QString vendor = proj ? proj->vendor : QString{};
    QString model = proj ? proj->model : QString{};
    bool ok = MacroExporter::exportCompiledCfg(macros, path, vendor, model);
    if (ok)
        m_statusLabel->setText("Exported: " + path);
    else
        QMessageBox::warning(this, "Export", "Export failed.");
}

void MainWindow::onAbout() {
    AboutDialog dlg(this);
    dlg.exec();
}

} // namespace kmm

#include "MainWindow.moc"
