// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/TemplateLibrary.h"
#include <algorithm>

namespace kmm {

static const QList<MacroTemplate>& buildTemplates() {
    static QList<MacroTemplate> templates = {
        {"PRINT_START",
         "Printing",
         "Start print sequence - bed heating, nozzle preheat, leveling",
         R"([gcode_macro PRINT_START]
description: Start print sequence
gcode:
    # Preheat bed and nozzle
    M104 S{nozzle_temp}
    M109 S{bed_temp}

    # Home all axes
    G28

    # Bed leveling (if probe available)
    {% if printer.configfile.settings.quad_gantry_level %}
        QUAD_GANTRY_LEVEL
        G28 Z
    {% elif printer.configfile.settings.z_tilt %}
        Z_TILT_ADJUST
        G28 Z
    {% endif %}

    # Move to start position
    G0 X10 Y10 F3000)",
         {"start", "print", "preheat", "leveling"}},
        {"PRINT_END",
         "Printing",
         "End print sequence - retract, move away, turn off heaters",
         R"([gcode_macro PRINT_END]
description: End print sequence
gcode:
    # Move nozzle away from print
    G91
    G1 E-2 F300
    G1 Z10 F3000

    # Move to cooling position
    G90
    G0 X10 Y200 F3000

    # Turn off heaters
    M104 S0
    M140 S0

    # Disable steppers
    M84)",
         {"end", "print", "cleanup"}},
        {"G28",
         "Motion",
         "Homing macro - safe homing with overrides",
         R"([gcode_macro G28]
rename_existing: G28.1
description: Home all axes with safety checks
gcode:
    {% if printer.toolhead.homed_axes != "xyz" %}
        G28.1 X0 Y0
        G28.1 Z0
    {% else %}
        G28.1
    {% endif %})",
         {"homing", "safety"}},
        {"PAUSE",
         "Control",
         "Pause print - retract, move away, wait for resume",
         R"([gcode_macro PAUSE]
description: Pause the current print
gcode:
    SAVE_GCODE_STATE NAME=PAUSE_state
    BASE_PAUSE
    G91
    G1 E-2 F300
    G1 Z10 F3000
    G90
    G0 X10 Y200 F3000)",
         {"pause", "control"}},
        {"RESUME",
         "Control",
         "Resume print after pause",
         R"([gcode_macro RESUME]
description: Resume the current print
gcode:
    RESTORE_GCODE_STATE NAME=PAUSE_state
    BASE_RESUME)",
         {"resume", "control"}},
        {"CANCEL_PRINT",
         "Control",
         "Cancel print and clean up",
         R"([gcode_macro CANCEL_PRINT]
description: Cancel the current print
gcode:
    TURN_OFF_HEATERS
    G91
    G1 Z10 F3000
    G90
    G0 X10 Y200 F3000
    M84)",
         {"cancel", "control", "cleanup"}},
    };
    return templates;
}

const QList<MacroTemplate>& TemplateLibrary::allTemplates() {
    return buildTemplates();
}

QList<MacroTemplate> TemplateLibrary::byCategory(const QString& category) {
    QList<MacroTemplate> result;
    for (const auto& t : buildTemplates())
        if (t.category.compare(category, Qt::CaseInsensitive) == 0)
            result.append(t);
    return result;
}

std::optional<MacroTemplate> TemplateLibrary::byName(const QString& name) {
    for (const auto& t : buildTemplates())
        if (t.name.compare(name, Qt::CaseInsensitive) == 0)
            return t;
    return std::nullopt;
}

QList<MacroTemplate> TemplateLibrary::searchByTag(const QString& tag) {
    QList<MacroTemplate> result;
    for (const auto& t : buildTemplates())
        if (t.tags.contains(tag, Qt::CaseInsensitive))
            result.append(t);
    return result;
}

} // namespace kmm
