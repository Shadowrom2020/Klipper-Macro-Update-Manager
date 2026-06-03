// SPDX-FileCopyrightText: 2024-2026 Juergen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/MacroValidator.h"

#include <algorithm>
#include <QtTest/QtTest>

namespace {

class MacroValidatorTest : public QObject {
    Q_OBJECT

  private slots:
    void requiredHeaderValidator_acceptsValidHeader();
    void requiredHeaderValidator_rejectsMissingHeader();
    void requiredHeaderValidator_isCaseInsensitive();
    void bracketMatchingValidator_acceptsBalancedContent();
    void bracketMatchingValidator_reportsUnexpectedClosing();
    void bracketMatchingValidator_reportsUnmatchedOpenings();
    void validationEngine_aggregatesErrors();
};

void MacroValidatorTest::requiredHeaderValidator_acceptsValidHeader() {
    kmm::RequiredHeaderValidator validator;
    const auto errors = validator.validate("PRINT_START", "[gcode_macro PRINT_START]\ngcode:\n  G28\n");

    QVERIFY(errors.isEmpty());
}

void MacroValidatorTest::requiredHeaderValidator_rejectsMissingHeader() {
    kmm::RequiredHeaderValidator validator;
    const auto errors = validator.validate("PRINT_START", "gcode:\n  G28\n");

    QCOMPARE(errors.size(), 1);
    QCOMPARE(errors[0].ruleId, QString("required_header"));
    QCOMPARE(errors[0].lineNumber.value_or(-1), 1);
}

void MacroValidatorTest::requiredHeaderValidator_isCaseInsensitive() {
    kmm::RequiredHeaderValidator validator;
    const auto errors = validator.validate("PRINT_START", "[GCODE_MACRO PRINT_START]\ngcode:\n  G28\n");

    QVERIFY(errors.isEmpty());
}

void MacroValidatorTest::bracketMatchingValidator_acceptsBalancedContent() {
    kmm::BracketMatchingValidator validator;
    const auto errors = validator.validate("PRINT_START",
                                           "[gcode_macro PRINT_START]\ngcode:\n  {% if (a[0] == {\"k\": 1}[\"k\"]) %}\n  G28\n  {% endif %}\n");

    QVERIFY(errors.isEmpty());
}

void MacroValidatorTest::bracketMatchingValidator_reportsUnexpectedClosing() {
    kmm::BracketMatchingValidator validator;
    const auto errors = validator.validate("PRINT_START", "[gcode_macro PRINT_START]\ngcode:\n  )\n");

    QCOMPARE(errors.size(), 1);
    QCOMPARE(errors[0].ruleId, QString("bracket_matching"));
    QCOMPARE(errors[0].lineNumber.value_or(-1), 3);
}

void MacroValidatorTest::bracketMatchingValidator_reportsUnmatchedOpenings() {
    kmm::BracketMatchingValidator validator;
    const auto errors = validator.validate("PRINT_START", "[gcode_macro PRINT_START]\ngcode:\n  ({\n");

    QCOMPARE(errors.size(), 2);
    QCOMPARE(errors[0].ruleId, QString("bracket_matching"));
    QCOMPARE(errors[1].ruleId, QString("bracket_matching"));
}

void MacroValidatorTest::validationEngine_aggregatesErrors() {
    kmm::MacroValidationEngine engine;
    const auto errors = engine.validate("PRINT_START", "gcode:\n  )\n");

    QCOMPARE(errors.size(), 2);
    QVERIFY(std::any_of(errors.begin(), errors.end(), [](const kmm::ValidationError& e) {
        return e.ruleId == "required_header";
    }));
    QVERIFY(std::any_of(errors.begin(), errors.end(), [](const kmm::ValidationError& e) {
        return e.ruleId == "bracket_matching";
    }));
}

} // namespace

QTEST_MAIN(MacroValidatorTest)
#include "macro_validator_test.moc"
