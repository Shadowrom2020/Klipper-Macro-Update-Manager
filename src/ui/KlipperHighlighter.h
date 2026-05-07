// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>

namespace kmm {

/// Syntax highlighter for Klipper GCode + Jinja2 macros.
/// Mirrors KlipperMacroLexer / KlipperSyntaxHighlighter from Python.
class KlipperHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
  public:
    explicit KlipperHighlighter(QTextDocument* parent = nullptr);

  protected:
    void highlightBlock(const QString& text) override;

  private:
    struct Rule {
        QRegularExpression pattern;
        QTextCharFormat format;
    };
    QVector<Rule> m_rules;

    QTextCharFormat m_sectionFormat;
    QTextCharFormat m_commentFormat;
    QTextCharFormat m_gcodeFormat;
    QTextCharFormat m_macroCommandFormat;
    QTextCharFormat m_macroParamFormat;
    QTextCharFormat m_jinja2BlockFormat;
    QTextCharFormat m_jinja2VarFormat;
    QTextCharFormat m_stringFormat;
    QTextCharFormat m_numberFormat;
    QTextCharFormat m_keywordFormat;
};

} // namespace kmm
