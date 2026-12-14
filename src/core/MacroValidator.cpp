// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/MacroValidator.h"
#include <QRegularExpression>
#include <QStringList>

namespace kmm {

// ── RequiredHeaderValidator ───────────────────────────────────────────────────
RequiredHeaderValidator::RequiredHeaderValidator()
    : MacroValidator("required_header", ValidationSeverity::Error) {}

QList<ValidationError> RequiredHeaderValidator::validate(const QString& macroName,
                                                         const QString& gcodeContent) const {
    static QRegularExpression re(R"(\[(gcode_macro|delayed_gcode)\s+\w+\])",
                                 QRegularExpression::CaseInsensitiveOption);
    if (!re.match(gcodeContent).hasMatch()) {
        return {ValidationError{
            m_ruleId, m_severity,
            QString("Macro '%1' is missing [gcode_macro ...] or [delayed_gcode ...] header")
                .arg(macroName),
            1}};
    }
    return {};
}

// ── BracketMatchingValidator ──────────────────────────────────────────────────
BracketMatchingValidator::BracketMatchingValidator()
    : MacroValidator("bracket_matching", ValidationSeverity::Error) {}

QList<ValidationError> BracketMatchingValidator::validate(const QString& macroName,
                                                          const QString& gcodeContent) const {
    QList<ValidationError> errors;
    QList<QPair<QChar, int>> stack;

    const QString opening = "([{";
    const QString closing = ")]}";
    auto matchingOpen = [&](QChar close) -> QChar {
        int i = closing.indexOf(close);
        return i >= 0 ? opening[i] : QChar{};
    };

    int lineNum = 1;
    for (QChar ch : gcodeContent) {
        if (ch == '\n') {
            ++lineNum;
            continue;
        }
        if (opening.contains(ch)) {
            stack.push_back({ch, lineNum});
        } else if (closing.contains(ch)) {
            if (stack.isEmpty() || stack.back().first != matchingOpen(ch)) {
                errors.push_back({m_ruleId, m_severity,
                                  QString("Unexpected closing bracket '%1'").arg(ch), lineNum});
            } else {
                stack.pop_back();
            }
        }
    }
    for (const auto& [open, line] : stack) {
        errors.push_back(
            {m_ruleId, m_severity, QString("Unmatched opening bracket '%1'").arg(open), line});
    }
    return errors;
}

// ── MacroValidationEngine ─────────────────────────────────────────────────────
MacroValidationEngine::MacroValidationEngine() {
    m_validators.push_back(std::make_unique<RequiredHeaderValidator>());
    m_validators.push_back(std::make_unique<BracketMatchingValidator>());
}

void MacroValidationEngine::addValidator(std::unique_ptr<MacroValidator> v) {
    m_validators.push_back(std::move(v));
}

QList<ValidationError> MacroValidationEngine::validate(const QString& macroName,
                                                       const QString& gcodeContent) const {
    QList<ValidationError> all;
    for (const auto& v : m_validators)
        all += v->validate(macroName, gcodeContent);
    return all;
}

} // namespace kmm
