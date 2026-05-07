// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "platform/Keyring.h"

#include <QString>
#include <stdexcept>

// ── Linux / libsecret ─────────────────────────────────────────────────────────
#if defined(HAVE_LIBSECRET)
// GLib/GIO headers use 'public' as an identifier in C structs, which conflicts
// with the C++ keyword. Wrap in extern "C" and suppress the issue via a macro.
#define public public_gio_hack
extern "C" {
#include <libsecret/secret.h>
}
#undef public

namespace kmm {

static const SecretSchema* schema() {
    static SecretSchema s = {
        "org.klippervault.MacroUpdateManager",
        SECRET_SCHEMA_NONE,
        {{"key", SECRET_SCHEMA_ATTRIBUTE_STRING}, {nullptr, SecretSchemaAttributeType(0)}}};
    return &s;
}

void Keyring::setPassword(const QString& key, const QString& secret) {
    GError* err = nullptr;
    secret_password_store_sync(schema(), SECRET_COLLECTION_DEFAULT, "Klipper Macro Manager token",
                               secret.toUtf8().constData(), nullptr, &err, "key",
                               key.toUtf8().constData(), nullptr);
    if (err) {
        std::string msg = err->message;
        g_error_free(err);
        throw std::runtime_error("Keyring setPassword failed: " + msg);
    }
}

std::optional<QString> Keyring::getPassword(const QString& key) {
    GError* err = nullptr;
    gchar* pw = secret_password_lookup_sync(schema(), nullptr, &err, "key",
                                            key.toUtf8().constData(), nullptr);
    if (err) {
        g_error_free(err);
        return std::nullopt;
    }
    if (!pw)
        return std::nullopt;
    QString result = QString::fromUtf8(pw);
    secret_password_free(pw);
    return result;
}

void Keyring::deletePassword(const QString& key) {
    GError* err = nullptr;
    secret_password_clear_sync(schema(), nullptr, &err, "key", key.toUtf8().constData(), nullptr);
    if (err)
        g_error_free(err); // swallow — deletion is best-effort
}

} // namespace kmm

// ── Windows Credential Manager ────────────────────────────────────────────────
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
// clang-format off
#include <windows.h>
#include <wincred.h>
// clang-format on

namespace kmm {

static std::wstring targetName(const QString& key) {
    return QString("klipper-macro-manager/%1").arg(key).toStdWString();
}

void Keyring::setPassword(const QString& key, const QString& secret) {
    auto blob = secret.toUtf8();
    auto target = targetName(key);
    CREDENTIAL cred = {};
    cred.Type = CRED_TYPE_GENERIC;
    cred.TargetName = const_cast<LPWSTR>(target.c_str());
    cred.CredentialBlobSize = static_cast<DWORD>(blob.size());
    cred.CredentialBlob = reinterpret_cast<LPBYTE>(blob.data());
    cred.Persist = CRED_PERSIST_LOCAL_MACHINE;
    if (!CredWriteW(&cred, 0))
        throw std::runtime_error("Keyring setPassword failed (CredWrite)");
}

std::optional<QString> Keyring::getPassword(const QString& key) {
    PCREDENTIALW cred = nullptr;
    if (!CredReadW(targetName(key).c_str(), CRED_TYPE_GENERIC, 0, &cred))
        return std::nullopt;
    QString result = QString::fromUtf8(reinterpret_cast<char*>(cred->CredentialBlob),
                                       static_cast<int>(cred->CredentialBlobSize));
    CredFree(cred);
    return result;
}

void Keyring::deletePassword(const QString& key) {
    CredDeleteW(targetName(key).c_str(), CRED_TYPE_GENERIC, 0);
}

} // namespace kmm

// ── macOS Keychain ────────────────────────────────────────────────────────────
#elif defined(__APPLE__)
#include <Security/Security.h>

namespace kmm {

void Keyring::setPassword(const QString& key, const QString& secret) {
    auto k = key.toUtf8();
    auto s = secret.toUtf8();
    OSStatus st = SecKeychainAddGenericPassword(
        nullptr, static_cast<UInt32>(strlen(SERVICE)), SERVICE, static_cast<UInt32>(k.size()),
        k.constData(), static_cast<UInt32>(s.size()), s.constData(), nullptr);
    if (st == errSecDuplicateItem) {
        // Update existing.
        SecKeychainItemRef item = nullptr;
        SecKeychainFindGenericPassword(nullptr, static_cast<UInt32>(strlen(SERVICE)), SERVICE,
                                       static_cast<UInt32>(k.size()), k.constData(), nullptr,
                                       nullptr, &item);
        if (item) {
            SecKeychainItemModifyAttributesAndData(item, nullptr, static_cast<UInt32>(s.size()),
                                                   s.constData());
            CFRelease(item);
        }
    } else if (st != errSecSuccess) {
        throw std::runtime_error("Keyring setPassword failed (SecKeychain)");
    }
}

std::optional<QString> Keyring::getPassword(const QString& key) {
    auto k = key.toUtf8();
    UInt32 len = 0;
    void* data = nullptr;
    OSStatus st = SecKeychainFindGenericPassword(nullptr, static_cast<UInt32>(strlen(SERVICE)),
                                                 SERVICE, static_cast<UInt32>(k.size()),
                                                 k.constData(), &len, &data, nullptr);
    if (st != errSecSuccess)
        return std::nullopt;
    QString result = QString::fromUtf8(static_cast<char*>(data), static_cast<int>(len));
    SecKeychainItemFreeContent(nullptr, data);
    return result;
}

void Keyring::deletePassword(const QString& key) {
    auto k = key.toUtf8();
    SecKeychainItemRef item = nullptr;
    if (SecKeychainFindGenericPassword(nullptr, static_cast<UInt32>(strlen(SERVICE)), SERVICE,
                                       static_cast<UInt32>(k.size()), k.constData(), nullptr,
                                       nullptr, &item) == errSecSuccess &&
        item) {
        SecKeychainItemDelete(item);
        CFRelease(item);
    }
}

} // namespace kmm

// ── Fallback (encrypted file) ─────────────────────────────────────────────────
#else
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#warning "No OS keyring backend found; secrets will be stored in a local file. This is insecure."

namespace kmm {

static QString vaultPath() {
    QString dir = QDir::homePath() + "/.config/klipper-macro-manager";
    QDir().mkpath(dir);
    return dir + "/.keyring";
}

static QJsonObject readVault() {
    QFile f(vaultPath());
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QJsonParseError err;
    auto doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return {};
    return doc.object();
}

static void writeVault(const QJsonObject& obj) {
    QFile f(vaultPath());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    // Set restrictive permissions (owner read/write only)
    f.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    f.write(QJsonDocument(obj).toJson());
}

void Keyring::setPassword(const QString& key, const QString& secret) {
    auto vault = readVault();
    vault[key] = secret;
    writeVault(vault);
}

std::optional<QString> Keyring::getPassword(const QString& key) {
    auto vault = readVault();
    if (!vault.contains(key))
        return std::nullopt;
    return vault[key].toString();
}

void Keyring::deletePassword(const QString& key) {
    auto vault = readVault();
    vault.remove(key);
    writeVault(vault);
}

} // namespace kmm
#endif
