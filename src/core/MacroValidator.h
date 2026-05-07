// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "Models.h"
#include <QList>
#include <QString>
#include <functional>
#include <memory>
#include <vector>

namespace kmm {

/// Abstract base for a single validation rule.
class MacroValidator {
  public:
    MacroValidator(const QString& ruleId, ValidationSeverity severity = ValidationSeverity::Error)
        : m_ruleId(ruleId), m_severity(severity) {}
    virtual ~MacroValidator() = default;

    virtual QList<ValidationError> validate(const QString& macroName,
                                            const QString& gcodeContent) const = 0;

  protected:
    QString m_ruleId;
    ValidationSeverity m_severity;
};

/// Requires a [gcode_macro ...] or [delayed_gcode ...] header.
class RequiredHeaderValidator : public MacroValidator {
  public:
    RequiredHeaderValidator();
    QList<ValidationError> validate(const QString& macroName,
                                    const QString& gcodeContent) const override;
};

/// Checks that parentheses, square brackets, and curly braces are balanced.
class BracketMatchingValidator : public MacroValidator {
  public:
    BracketMatchingValidator();
    QList<ValidationError> validate(const QString& macroName,
                                    const QString& gcodeContent) const override;
};

/// Runs all registered validators and aggregates results.
class MacroValidationEngine {
  public:
    MacroValidationEngine();

    void addValidator(std::unique_ptr<MacroValidator> v);
    QList<ValidationError> validate(const QString& macroName, const QString& gcodeContent) const;

  private:
    std::vector<std::unique_ptr<MacroValidator>> m_validators;
};

} // namespace kmm
