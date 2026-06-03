// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/Models.h"

int main() {
    kmm::Project project;
    project.name = "Smoke";

    kmm::Manifest manifest;
    manifest.vendor = "KlipperVault";

    kmm::ValidationError error;
    error.ruleId = "SMOKE";

    return (project.name.isEmpty() || manifest.vendor.isEmpty() || error.ruleId.isEmpty()) ? 1 : 0;
}
