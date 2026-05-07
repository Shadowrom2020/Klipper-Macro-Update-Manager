// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "Models.h"
#include <QList>
#include <QString>
#include <optional>

namespace kmm {

class MacroImporter {
  public:
    /// Import a single macro from a JSON file.
    /// JSON format: { "macro_name": str, "section_text": str, "source_file_path": str, "version":
    /// str }
    static std::optional<Macro> importJson(const QString& filePath);

    /// Import all [gcode_macro] / [delayed_gcode] sections from a .cfg file.
    static QList<Macro> importCfg(const QString& filePath);

    /// Import macros from all files in a directory matching @p pattern ("*.json" or "*.cfg").
    static QList<Macro> importFromDirectory(const QString& dirPath,
                                            const QString& pattern = "*.json");
};

class MacroExporter {
  public:
    /// Export macros to a compiled macros.cfg grouped by category.
    static bool exportCompiledCfg(const QList<Macro>& macros, const QString& outputPath,
                                  const QString& vendor = {}, const QString& model = {});
};

} // namespace kmm
