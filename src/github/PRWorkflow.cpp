// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "github/PRWorkflow.h"
#include "core/MacroText.h"

#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QTimer>
#include <QtGlobal>
#include <stdexcept>
#include <zlib.h>

namespace kmm {

namespace {

struct ZipEntryInfo {
    QString path;
    quint32 crc32Value{0};
    quint32 size{0};
    quint32 localHeaderOffset{0};
};

static bool writeU16(QIODevice& out, quint16 value) {
    const char bytes[2] = {static_cast<char>(value & 0xFF), static_cast<char>((value >> 8) & 0xFF)};
    return out.write(bytes, 2) == 2;
}

static bool writeU32(QIODevice& out, quint32 value) {
    const char bytes[4] = {static_cast<char>(value & 0xFF), static_cast<char>((value >> 8) & 0xFF),
                           static_cast<char>((value >> 16) & 0xFF),
                           static_cast<char>((value >> 24) & 0xFF)};
    return out.write(bytes, 4) == 4;
}

static bool writeLocalFileHeader(QIODevice& out, const QByteArray& pathUtf8, quint32 crc,
                                 quint32 size, quint32 dosTime, quint32 dosDate) {
    return writeU32(out, 0x04034B50) && writeU16(out, 20) && writeU16(out, 0) && writeU16(out, 0) &&
           writeU16(out, static_cast<quint16>(dosTime)) &&
           writeU16(out, static_cast<quint16>(dosDate)) && writeU32(out, crc) &&
           writeU32(out, size) && writeU32(out, size) &&
           writeU16(out, static_cast<quint16>(pathUtf8.size())) && writeU16(out, 0) &&
           out.write(pathUtf8) == pathUtf8.size();
}

static bool writeCentralDirectoryHeader(QIODevice& out, const ZipEntryInfo& entry,
                                        const QByteArray& pathUtf8, quint32 dosTime,
                                        quint32 dosDate) {
    return writeU32(out, 0x02014B50) && writeU16(out, 20) && writeU16(out, 20) &&
           writeU16(out, 0) && writeU16(out, 0) && writeU16(out, static_cast<quint16>(dosTime)) &&
           writeU16(out, static_cast<quint16>(dosDate)) && writeU32(out, entry.crc32Value) &&
           writeU32(out, entry.size) && writeU32(out, entry.size) &&
           writeU16(out, static_cast<quint16>(pathUtf8.size())) && writeU16(out, 0) &&
           writeU16(out, 0) && writeU16(out, 0) && writeU16(out, 0) && writeU32(out, 0) &&
           writeU32(out, entry.localHeaderOffset) && out.write(pathUtf8) == pathUtf8.size();
}

static bool writeEndOfCentralDirectory(QIODevice& out, quint16 entryCount, quint32 centralSize,
                                       quint32 centralOffset) {
    return writeU32(out, 0x06054B50) && writeU16(out, 0) && writeU16(out, 0) &&
           writeU16(out, entryCount) && writeU16(out, entryCount) && writeU32(out, centralSize) &&
           writeU32(out, centralOffset) && writeU16(out, 0);
}

static void currentDosDateTime(quint32& dosTime, quint32& dosDate) {
    const QDateTime now = QDateTime::currentDateTime();
    const QDate d = now.date();
    const QTime t = now.time();
    dosTime = static_cast<quint32>(((t.second() / 2) & 0x1F) | ((t.minute() & 0x3F) << 5) |
                                   ((t.hour() & 0x1F) << 11));
    const int year = qMax(1980, d.year());
    dosDate = static_cast<quint32>((d.day() & 0x1F) | ((d.month() & 0x0F) << 5) |
                                   (((year - 1980) & 0x7F) << 9));
}

} // namespace

// ── ctor ──────────────────────────────────────────────────────────────────────
PRWorkflow::PRWorkflow(ProjectManager& pm, GitHubAuthManager& auth) : m_pm(pm), m_auth(auth) {}

// ── payload builder ───────────────────────────────────────────────────────────
QList<PRWorkflow::FilePayload> PRWorkflow::buildPayload(const QList<int>& projectIds,
                                                        ProgressCallback progress) {
    QList<FilePayload> files;

    for (int pid : projectIds) {
        auto proj = m_pm.getProject(pid);
        if (!proj)
            throw std::runtime_error(QString("Project %1 not found").arg(pid).toStdString());

        QList<Macro> macros = m_pm.listMacros(pid);
        if (macros.isEmpty())
            throw std::runtime_error(
                QString("No macros in project '%1'").arg(proj->name).toStdString());

        if (progress)
            progress(QString("Preparing %1/%2…").arg(proj->vendor, proj->model));

        Manifest mf = ManifestManager::createManifest(proj->vendor, proj->model, macros);

        // .macro files
        for (const auto& m : macros) {
            FilePayload fp;
            fp.path = QString("%1/%2/%3.macro").arg(proj->vendor, proj->model, m.macroName);
            fp.content = m.gcodeContent.toUtf8();
            files.append(std::move(fp));
        }

        // manifest.json
        FilePayload mfp;
        mfp.path = QString("%1/%2/manifest.json").arg(proj->vendor, proj->model);
        mfp.content = ManifestManager::toJson(mf);
        files.append(std::move(mfp));
    }
    return files;
}

// ── fork helpers ──────────────────────────────────────────────────────────────
QString PRWorkflow::ensureFork(GitHubClient& client, const QString& targetRepo,
                               const QString& username) {
    QString forkFull = username + "/" + targetRepo.split('/').last();
    try {
        client.get("/repos/" + forkFull);
        return forkFull; // fork exists
    } catch (...) {
    }

    // Create fork
    client.post("/repos/" + targetRepo + "/forks", QJsonDocument(QJsonObject{}));
    // GitHub fork creation is async; poll briefly.
    for (int i = 0; i < 10; ++i) {
        QEventLoop loop;
        QTimer::singleShot(2000, &loop, &QEventLoop::quit);
        loop.exec();
        try {
            client.get("/repos/" + forkFull);
            return forkFull;
        } catch (...) {
        }
    }
    throw std::runtime_error("Timed out waiting for fork to become ready");
}

QString PRWorkflow::getOrCreateBranch(GitHubClient& client, const QString& repoFull,
                                      const QString& branchName) {
    // Check if branch exists
    try {
        client.get("/repos/" + repoFull + "/git/ref/heads/" + branchName);
        return branchName;
    } catch (...) {
    }

    // Get default branch SHA
    QByteArray repoBody = client.get("/repos/" + repoFull);
    QJsonObject repoObj = QJsonDocument::fromJson(repoBody).object();
    QString defaultBranch = repoObj["default_branch"].toString("main");

    QByteArray refBody = client.get("/repos/" + repoFull + "/git/ref/heads/" + defaultBranch);
    QString sha = QJsonDocument::fromJson(refBody).object()["object"].toObject()["sha"].toString();

    // Create branch ref
    QJsonObject body;
    body["ref"] = "refs/heads/" + branchName;
    body["sha"] = sha;
    client.post("/repos/" + repoFull + "/git/refs", QJsonDocument(body));
    return branchName;
}

// ── file upload ───────────────────────────────────────────────────────────────
void PRWorkflow::uploadFiles(GitHubClient& client, const QString& repoFull,
                             const QString& branchName, const QList<FilePayload>& files,
                             const QString& commitMsg) {
    // Build a Git tree.
    // 1. Get latest commit SHA on the branch.
    QByteArray refData = client.get("/repos/" + repoFull + "/git/ref/heads/" + branchName);
    QJsonObject refObj = QJsonDocument::fromJson(refData).object();
    QString commitSha = refObj["object"].toObject()["sha"].toString();

    // 2. Get tree SHA from commit.
    QByteArray commitData = client.get("/repos/" + repoFull + "/git/commits/" + commitSha);
    QString treeSha =
        QJsonDocument::fromJson(commitData).object()["tree"].toObject()["sha"].toString();

    // 3. Build tree entries.
    QJsonArray treeArr;
    for (const auto& f : files) {
        QJsonObject entry;
        entry["path"] = f.path;
        entry["mode"] = "100644";
        entry["type"] = "blob";
        entry["content"] = QString::fromUtf8(f.content);
        treeArr.append(entry);
    }
    QJsonObject treeBody;
    treeBody["base_tree"] = treeSha;
    treeBody["tree"] = treeArr;

    QByteArray newTreeData =
        client.post("/repos/" + repoFull + "/git/trees", QJsonDocument(treeBody));
    QString newTreeSha = QJsonDocument::fromJson(newTreeData).object()["sha"].toString();

    // 4. Create commit.
    QJsonObject newCommit;
    newCommit["message"] = commitMsg;
    newCommit["tree"] = newTreeSha;
    newCommit["parents"] = QJsonArray{commitSha};

    QByteArray newCommitData =
        client.post("/repos/" + repoFull + "/git/commits", QJsonDocument(newCommit));
    QString newCommitSha = QJsonDocument::fromJson(newCommitData).object()["sha"].toString();

    // 5. Update branch reference.
    QJsonObject patchRef;
    patchRef["sha"] = newCommitSha;
    patchRef["force"] = false;
    client.patch("/repos/" + repoFull + "/git/refs/heads/" + branchName, QJsonDocument(patchRef));
}

// ── open PR ───────────────────────────────────────────────────────────────────
PRResult PRWorkflow::openPR(GitHubClient& client, const QString& targetRepo,
                            const QString& forkOwner, const QString& branchName,
                            const QString& title, const QString& body, bool draft) {
    QJsonObject prBody;
    prBody["title"] = title;
    prBody["body"] = body;
    prBody["head"] = forkOwner + ":" + branchName;
    prBody["base"] = "main";
    prBody["draft"] = draft;

    QByteArray prData = client.post("/repos/" + targetRepo + "/pulls", QJsonDocument(prBody));
    QJsonObject pr = QJsonDocument::fromJson(prData).object();

    PRResult result;
    result.prUrl = pr["html_url"].toString();
    result.prNumber = pr["number"].toInt();
    result.branchName = branchName;
    result.isDraft = draft;
    return result;
}

// ── public: createPrForProjects ───────────────────────────────────────────────
PRResult PRWorkflow::createPrForProjects(const QList<int>& projectIds, const QString& branchName,
                                         const QString& prTitle, const QString& prDescription,
                                         bool draft, ProgressCallback progress) {
    if (!m_auth.isAuthenticated())
        throw std::runtime_error("Not authenticated with GitHub");

    auto stored = m_auth.getStoredToken();
    if (!stored)
        throw std::runtime_error("No valid GitHub token");

    auto [token, username] = *stored;
    QString targetRepo = m_auth.getTargetRepo();

    GitHubClient client(token);
    if (progress)
        progress("Checking GitHub fork…");

    QString forkFull = ensureFork(client, targetRepo, username);
    QString safeBranch = GitHubClient::sanitizeBranchName(branchName);

    if (progress)
        progress("Creating branch " + safeBranch + "…");
    getOrCreateBranch(client, forkFull, safeBranch);

    if (progress)
        progress("Building payload…");
    auto files = buildPayload(projectIds, progress);

    if (progress)
        progress(QString("Uploading %1 file(s)…").arg(files.size()));
    uploadFiles(client, forkFull, safeBranch, files,
                "Update macros via Klipper Macro Update Manager");

    if (progress)
        progress("Opening pull request…");
    return openPR(client, targetRepo, username, safeBranch, prTitle, prDescription, draft);
}

// ── public: exportPayloadZip ──────────────────────────────────────────────────
bool PRWorkflow::exportPayloadZip(const QList<int>& projectIds, const QString& zipPath,
                                  ProgressCallback progress) {
    if (progress)
        progress("Building payload…");

    QList<FilePayload> files;
    try {
        files = buildPayload(projectIds, progress);
    } catch (const std::runtime_error&) {
        return false;
    }

    if (files.size() > 0xFFFF)
        return false;

    quint32 dosTime = 0;
    quint32 dosDate = 0;
    currentDosDateTime(dosTime, dosDate);

    QSaveFile out(zipPath);
    if (!out.open(QIODevice::WriteOnly))
        return false;

    QList<ZipEntryInfo> entries;
    entries.reserve(files.size());

    for (const auto& f : files) {
        const QByteArray pathUtf8 = QDir::fromNativeSeparators(f.path).toUtf8();
        if (pathUtf8.isEmpty() || pathUtf8.size() > 0xFFFF)
            return false;

        const auto rawSize = f.content.size();
        if (rawSize < 0 || static_cast<quint64>(rawSize) > 0xFFFFFFFFu)
            return false;

        const quint32 size = static_cast<quint32>(rawSize);
        const quint64 offset64 = static_cast<quint64>(out.pos());
        if (offset64 > 0xFFFFFFFFu)
            return false;

        quint32 crc = ::crc32(0L, Z_NULL, 0);
        crc = ::crc32(crc, reinterpret_cast<const Bytef*>(f.content.constData()), rawSize);

        if (!writeLocalFileHeader(out, pathUtf8, crc, size, dosTime, dosDate))
            return false;
        if (out.write(f.content) != rawSize)
            return false;

        ZipEntryInfo entry;
        entry.path = f.path;
        entry.crc32Value = crc;
        entry.size = size;
        entry.localHeaderOffset = static_cast<quint32>(offset64);
        entries.append(entry);
    }

    const quint64 centralOffset64 = static_cast<quint64>(out.pos());
    if (centralOffset64 > 0xFFFFFFFFu)
        return false;

    for (const auto& entry : entries) {
        const QByteArray pathUtf8 = QDir::fromNativeSeparators(entry.path).toUtf8();
        if (!writeCentralDirectoryHeader(out, entry, pathUtf8, dosTime, dosDate))
            return false;
    }

    const quint64 centralEnd64 = static_cast<quint64>(out.pos());
    if (centralEnd64 > 0xFFFFFFFFu)
        return false;

    const quint32 centralOffset = static_cast<quint32>(centralOffset64);
    const quint32 centralSize = static_cast<quint32>(centralEnd64 - centralOffset64);

    if (!writeEndOfCentralDirectory(out, static_cast<quint16>(entries.size()), centralSize,
                                    centralOffset)) {
        return false;
    }

    return out.commit();
}

// ── sync from remote ──────────────────────────────────────────────────────────
int PRWorkflow::syncFromRemote(ProgressCallback progress) {
    if (!m_auth.isAuthenticated())
        throw std::runtime_error("Not authenticated. Connect to GitHub first.");

    auto token = m_auth.getStoredToken();
    if (!token)
        throw std::runtime_error("No GitHub token available");

    GitHubClient client(token->first);
    const QString targetRepo = m_auth.getTargetRepo();

    if (progress)
        progress("Fetching manifests from GitHub…");

    // Fetch all vendor/model directories from the repo
    // We'll try to fetch root contents first to find all directories
    QByteArray rootContentsData;
    try {
        rootContentsData = client.get("/repos/" + targetRepo + "/contents");
    } catch (const std::exception& e) {
        throw std::runtime_error(
            QString("Failed to fetch repository contents: %1").arg(e.what()).toStdString());
    }

    // Parse the root contents to find directories (vendors)
    QJsonDocument rootDoc = QJsonDocument::fromJson(rootContentsData);
    if (!rootDoc.isArray())
        throw std::runtime_error("Expected array response from GitHub API");

    int syncedCount = 0;
    const QJsonArray rootArray = rootDoc.array();
    const bool dbEmpty = m_pm.listProjects().isEmpty();

    for (const auto& item : rootArray) {
        const QJsonObject itemObj = item.toObject();
        if (itemObj["type"].toString() != "dir")
            continue;

        const QString vendor = itemObj["name"].toString();

        if (progress)
            progress(QString("Checking vendor %1…").arg(vendor));

        // Fetch contents of vendor directory to find models
        QByteArray vendorContentsData;
        try {
            vendorContentsData = client.get("/repos/" + targetRepo + "/contents/" + vendor);
        } catch (...) {
            continue; // Skip if vendor dir fetch fails
        }

        QJsonDocument vendorDoc = QJsonDocument::fromJson(vendorContentsData);
        if (!vendorDoc.isArray())
            continue;

        const QJsonArray vendorArray = vendorDoc.array();
        for (const auto& modelItem : vendorArray) {
            const QJsonObject modelObj = modelItem.toObject();
            if (modelObj["type"].toString() != "dir")
                continue;

            const QString model = modelObj["name"].toString();

            if (progress)
                progress(QString("Syncing %1/%2…").arg(vendor, model));

            // Fetch manifest.json from vendor/model directory
            QByteArray manifestData;
            try {
                manifestData = client.get("/repos/" + targetRepo + "/contents/" + vendor + "/" +
                                          model + "/manifest.json");
            } catch (...) {
                continue; // Skip if manifest not found
            }

            // GitHub API returns content in base64 encoded in the response
            // Extract the actual file content from the GitHub API response
            QJsonDocument resp = QJsonDocument::fromJson(manifestData);
            QJsonObject respObj = resp.object();

            // The "content" field contains base64-encoded file content
            QString encodedContent = respObj["content"].toString();
            if (encodedContent.isEmpty())
                continue;

            // Decode base64
            QByteArray decodedContent = QByteArray::fromBase64(encodedContent.toUtf8());

            // Parse manifest
            auto manifest = ManifestManager::fromJson(decodedContent);
            if (!manifest)
                continue;

            // Sync to database
            if (dbEmpty) {
                // Create project if it doesn't exist
                try {
                    m_pm.createProject(manifest->vendor + "_" + manifest->model,
                                       manifest->vendor + " " + manifest->model, manifest->vendor,
                                       manifest->model);
                } catch (...) {
                    // Project might already exist from previous sync
                }
            }

            // Get or find project
            auto projects = m_pm.listProjects();
            int projectId = -1;
            for (const auto& p : projects) {
                if (p.vendor == manifest->vendor && p.model == manifest->model) {
                    projectId = p.id;
                    break;
                }
            }

            if (projectId == -1) {
                // Create new project for this vendor/model combination
                projectId = m_pm.createProject(manifest->vendor + "_" + manifest->model,
                                               manifest->vendor + " " + manifest->model,
                                               manifest->vendor, manifest->model);
            }

            // Sync macros. The manifest order becomes the order in the tree; the repository
            // state is remembered so the next publish keeps versions and previous_checksums.
            QStringList categoryOrder = m_pm.listCategories();
            QList<QPair<int, QString>> placement;
            for (const auto& entry : manifest->macros) {
                if (!entry.category.trimmed().isEmpty() &&
                    !categoryOrder.contains(entry.category.trimmed()))
                    categoryOrder << entry.category.trimmed();
                // Find existing macro by name in this project
                auto projectMacros = m_pm.listMacros(projectId);
                int existingMacroId = -1;
                for (const auto& m : projectMacros) {
                    if (m.macroName == entry.macroName) {
                        existingMacroId = m.id;
                        break;
                    }
                }

                // Fetch macro file content
                QByteArray macroData;
                try {
                    macroData = client.get("/repos/" + targetRepo + "/contents/" + vendor + "/" +
                                           model + "/" + entry.macroName + ".macro");
                } catch (...) {
                    continue;
                }

                // Decode macro content from GitHub response
                QJsonDocument macroResp = QJsonDocument::fromJson(macroData);
                QJsonObject macroRespObj = macroResp.object();
                QString encodedMacroContent = macroRespObj["content"].toString();
                QByteArray decodedMacroContent =
                    QByteArray::fromBase64(encodedMacroContent.toUtf8());
                QString macroContent = QString::fromUtf8(decodedMacroContent);

                if (existingMacroId == -1) {
                    // Create new macro
                    try {
                        existingMacroId = m_pm.createMacro(projectId, entry.macroName, macroContent,
                                                           entry.sourceFile, entry.category,
                                                           entry.description, entry.version);
                        ++syncedCount;
                    } catch (const std::exception& e) {
                        // Skip if macro creation fails (e.g., duplicate)
                        continue;
                    }
                } else {
                    // Update existing macro
                    m_pm.updateMacro(existingMacroId, macroContent, entry.sourceFile,
                                     entry.category, entry.description, entry.version);
                }
                const QString repoChecksum =
                    entry.checksum.isEmpty() ? macro_text::checksum(macroContent) : entry.checksum;
                m_pm.setPublishedState(existingMacroId, repoChecksum, entry.version,
                                       entry.previousChecksums, entry.minFreedi);
                placement.append({existingMacroId, entry.category});
            }
            m_pm.setCategoryOrder(categoryOrder);
            m_pm.placeMacros(placement);
        }
    }

    return syncedCount;
}

} // namespace kmm
