// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <QList>
#include <QString>

namespace kmm {

/// Rules the macro updater (FreeDi-MacroUpdater) applies to macro text.
///
/// The updater compares what the manager publishes with the printer's macros.cfg. Checksum,
/// kind and section boundaries must therefore be computed exactly like the updater does
/// (freedi_updater/updater.py::_normalize_macro_text and freedi_updater/macro_parser.py);
/// any difference shows every macro as changed on every printer.
namespace macro_text {

inline constexpr const char* GCODE_MACRO = "gcode_macro";
inline constexpr const char* DELAYED_GCODE = "delayed_gcode";

/// Line ends to \n, trailing whitespace of each line and outer whitespace removed, one \n added.
QString normalize(const QString& text);

/// sha256 (lower-case hex) of the UTF-8 bytes of normalize(text).
QString checksum(const QString& text);

/// "delayed_gcode" if the first section header of @p text is [delayed_gcode ...],
/// otherwise "gcode_macro".
QString kindOf(const QString& text);

/// One macro section of a macros.cfg.
struct Section {
    QString kind;
    QString name;
    QString category;    ///< title of the banner above it, empty without one
    QString description; ///< first line of its own comment block, without '#'
    QString text;        ///< the section as it stands in the file, ending with \n
};

/// Split a macros.cfg into its macros, in file order.
///
/// A macro starts at [gcode_macro NAME] or [delayed_gcode NAME] together with the comment
/// lines at column 0 directly above it. A banner (a rule of ten or more '#', title lines, a
/// rule) and everything above it stay outside; its title is the category. A section ends
/// before the next header and its comment block, without trailing blank lines.
QList<Section> split(const QString& content);

} // namespace macro_text
} // namespace kmm
