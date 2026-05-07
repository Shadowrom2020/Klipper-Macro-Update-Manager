// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "Models.h"
#include <QList>
#include <QString>

namespace kmm {

class TemplateLibrary {
  public:
    static const QList<MacroTemplate>& allTemplates();
    static QList<MacroTemplate> byCategory(const QString& category);
    static std::optional<MacroTemplate> byName(const QString& name);
    static QList<MacroTemplate> searchByTag(const QString& tag);
};

} // namespace kmm
