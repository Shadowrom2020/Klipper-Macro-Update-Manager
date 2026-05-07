// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "core/ManifestManager.h"
#include "core/Models.h"
#include "core/ProjectManager.h"
#include "github/GitHubAuthManager.h"
#include "github/GitHubClient.h"
#include <QList>
#include <QString>
#include <functional>

namespace kmm {

using ProgressCallback = std::function<void(const QString& message)>;

/// Orchestrates the full PR workflow.
/// Mirrors PRWorkflow in src/github_integration/pr_workflow.py.
class PRWorkflow {
  public:
    PRWorkflow(ProjectManager& pm, GitHubAuthManager& auth);

    /// Create a PR for one or more projects.
    /// Progress messages are emitted via @p progress (may be null).
    /// Returns a PRResult on success; throws std::runtime_error on failure.
    PRResult createPrForProjects(const QList<int>& projectIds, const QString& branchName,
                                 const QString& prTitle, const QString& prDescription,
                                 bool draft = false, ProgressCallback progress = nullptr);

    /// Export the PR payload as a ZIP file without uploading to GitHub.
    bool exportPayloadZip(const QList<int>& projectIds, const QString& zipPath,
                          ProgressCallback progress = nullptr);

    /// Fetch macros from the target GitHub repository and sync to the local database.
    /// If the database is empty, creates new projects and macros.
    /// If the database has data, updates existing macros and creates new ones.
    /// Returns the number of macros synced.
    int syncFromRemote(ProgressCallback progress = nullptr);

  private:
    struct FilePayload {
        QString path;
        QByteArray content;
    };

    QList<FilePayload> buildPayload(const QList<int>& projectIds, ProgressCallback progress);
    QString ensureFork(GitHubClient& client, const QString& targetRepo, const QString& username);
    QString getOrCreateBranch(GitHubClient& client, const QString& repoFull,
                              const QString& branchName);
    void uploadFiles(GitHubClient& client, const QString& repoFull, const QString& branchName,
                     const QList<FilePayload>& files, const QString& commitMsg);
    PRResult openPR(GitHubClient& client, const QString& targetRepo, const QString& forkOwner,
                    const QString& branchName, const QString& title, const QString& body,
                    bool draft);

    ProjectManager& m_pm;
    GitHubAuthManager& m_auth;
};

} // namespace kmm
