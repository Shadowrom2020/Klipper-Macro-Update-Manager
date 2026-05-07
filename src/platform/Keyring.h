// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <QString>
#include <optional>

namespace kmm {

/// Cross-platform OS secret store abstraction.
/// Linux : libsecret (D-Bus secret service, works under Flatpak with portal)
/// Windows: Windows Credential Manager (CredWrite / CredRead)
/// Fallback: encrypted file in app config directory (should be avoided in production)
///
/// Mirrors keyring / GitHubAuthManager._store_token_in_secret_store() behaviour.
class Keyring {
  public:
    static constexpr const char* SERVICE = "klipper-macro-manager";

    /// Store a secret. Overwrites any existing value for the same key.
    /// @throws std::runtime_error on failure.
    static void setPassword(const QString& key, const QString& secret);

    /// Retrieve a stored secret, or nullopt if not found.
    static std::optional<QString> getPassword(const QString& key);

    /// Delete a stored secret. Does not throw if the key does not exist.
    static void deletePassword(const QString& key);
};

} // namespace kmm
