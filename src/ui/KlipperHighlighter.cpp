// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/KlipperHighlighter.h"

#include <QApplication>
#include <QGuiApplication>
#include <QPalette>
#include <QStyleHints>
#include <QtGlobal>

namespace kmm {

KlipperHighlighter::KlipperHighlighter(QTextDocument* parent) : QSyntaxHighlighter(parent) {
    const QPalette pal = QApplication::palette();
    bool darkTheme = pal.color(QPalette::Base).lightness() < 128;

    if (QGuiApplication::styleHints() != nullptr) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        darkTheme = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
#endif
    }

    const QColor sectionColor = darkTheme ? QColor("#4EC9B0") : QColor("#0D7A63");
    const QColor commentColor = darkTheme ? QColor("#6A9955") : QColor("#4D7A3A");
    const QColor gcodeColor = darkTheme ? QColor("#569CD6") : QColor("#0B62A4");
    const QColor macroCommandColor = darkTheme ? QColor("#D7BA7D") : QColor("#915F00");
    const QColor macroParamColor = darkTheme ? QColor("#9CDCFE") : QColor("#005A9E");
    const QColor keywordColor = darkTheme ? QColor("#C586C0") : QColor("#7A2B8A");
    const QColor jinjaVarColor = darkTheme ? QColor("#CE9178") : QColor("#8D4B2A");
    const QColor jinjaBlockColor = darkTheme ? QColor("#DCDCAA") : QColor("#806A00");
    const QColor stringColor = darkTheme ? QColor("#CE9178") : QColor("#8D4B2A");
    const QColor numberColor = darkTheme ? QColor("#B5CEA8") : QColor("#3F7C2E");

    // Section headers  [gcode_macro NAME]
    m_sectionFormat.setForeground(sectionColor);
    m_sectionFormat.setFontWeight(QFont::Bold);
    m_rules.push_back({QRegularExpression(R"(\[(?:gcode_macro|delayed_gcode)\s+\w+\])",
                                          QRegularExpression::CaseInsensitiveOption),
                       m_sectionFormat});
    m_rules.push_back({QRegularExpression(R"(\[\w[\w\s]*\])"), m_sectionFormat});

    // Comments  # ... or ; ...
    m_commentFormat.setForeground(commentColor);
    m_commentFormat.setFontItalic(true);
    m_rules.push_back({QRegularExpression(R"([#;].*$)"), m_commentFormat});

    // GCode commands  G28 M109 T0
    m_gcodeFormat.setForeground(gcodeColor);
    m_gcodeFormat.setFontWeight(QFont::Bold);
    m_rules.push_back({QRegularExpression(R"(\b[Gg]\d{1,3}\b)"), m_gcodeFormat});
    m_rules.push_back({QRegularExpression(R"(\b[Mm]\d{3}\b)"), m_gcodeFormat});
    m_rules.push_back({QRegularExpression(R"(\b[Tt]\d+\b)"), m_gcodeFormat});

    // Klipper macro command lines  SET_STEPPER_ENABLE ...
    m_macroCommandFormat.setForeground(macroCommandColor);
    m_macroCommandFormat.setFontWeight(QFont::Bold);
    m_rules.push_back({QRegularExpression(R"(^\s*(?![GMTgmt]\d+\b)[A-Z][A-Z0-9_]*(?=\s|$))"),
                       m_macroCommandFormat});

    // Macro assignment parameters  STEPPER=extruder ENABLE=1
    m_macroParamFormat.setForeground(macroParamColor);
    m_rules.push_back({QRegularExpression(R"(\b[A-Za-z_][A-Za-z0-9_]*(?==))"), m_macroParamFormat});

    // Jinja2 keywords
    m_keywordFormat.setForeground(keywordColor);
    m_keywordFormat.setFontWeight(QFont::Bold);
    m_rules.push_back(
        {QRegularExpression(
             R"(\b(?:if|for|set|macro|endif|endfor|endmacro|else|elif|in|and|or|not|is)\b)"),
         m_keywordFormat});

    // Jinja2 variable blocks  {{ ... }}
    m_jinja2VarFormat.setForeground(jinjaVarColor);
    m_rules.push_back({QRegularExpression(R"(\{\{[^}]*\}\})"), m_jinja2VarFormat});

    // Jinja2 tag blocks  {% ... %}
    m_jinja2BlockFormat.setForeground(jinjaBlockColor);
    m_rules.push_back({QRegularExpression(R"(\{%[^%]*%\})"), m_jinja2BlockFormat});

    // Strings
    m_stringFormat.setForeground(stringColor);
    m_rules.push_back({QRegularExpression(R"("[^"]*")"), m_stringFormat});
    m_rules.push_back({QRegularExpression(R"('[^']*')"), m_stringFormat});

    // Numbers
    m_numberFormat.setForeground(numberColor);
    m_rules.push_back({QRegularExpression(R"(\b\d+\.?\d*\b)"), m_numberFormat});
}

void KlipperHighlighter::highlightBlock(const QString& text) {
    for (const auto& rule : m_rules) {
        auto it = rule.pattern.globalMatch(text);
        while (it.hasNext()) {
            auto match = it.next();
            setFormat(static_cast<int>(match.capturedStart()),
                      static_cast<int>(match.capturedLength()), rule.format);
        }
    }
}

} // namespace kmm
