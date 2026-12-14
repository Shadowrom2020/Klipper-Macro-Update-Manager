// SPDX-FileCopyrightText: 2024-2026 Juergen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/MacroText.h"

#include <QtTest/QtTest>

namespace {

class MacroTextTest : public QObject {
    Q_OBJECT

  private slots:
    void checksum_matchesUpdater();
    void kindOf_detectsDelayedGcode();
    void split_keepsCommentBlockAndBannerCategory();
    void split_keepsDetachedCommentWithMacroAbove();
};

// Reference values from the macro updater's normalisation (Python, sha256 of UTF-8).
void MacroTextTest::checksum_matchesUpdater() {
    QCOMPARE(kmm::macro_text::checksum("[gcode_macro A]  \r\ngcode:\n  G28   \n\n"),
             QString("72c3732ff779d54551736d9899937717efe5b3f3532864b2ae8440909f0a8340"));
    QCOMPARE(kmm::macro_text::checksum(QString::fromUtf8("[gcode_macro A]\ngcode:\n  G28 ; Grüße\n")),
             QString("66c2e36fd2572801d4a26cb1dc7e0184264644341f0777ae201267e870a2a417"));
}

void MacroTextTest::kindOf_detectsDelayedGcode() {
    QCOMPARE(kmm::macro_text::kindOf("# note\n[delayed_gcode START]\ninitial_duration: 1\n"),
             QString("delayed_gcode"));
    QCOMPARE(kmm::macro_text::kindOf("[gcode_macro A]\ngcode:\n"), QString("gcode_macro"));
}

void MacroTextTest::split_keepsCommentBlockAndBannerCategory() {
    const QString cfg = "[printer]\n"
                        "kinematics: corexy\n"
                        "\n"
                        "##########\n"
                        "# Basic Macros\n"
                        "##########\n"
                        "# Load filament\n"
                        "# with heat\n"
                        "[gcode_macro LOAD]\n"
                        "gcode:\n"
                        "  M109 S220\n"
                        "\n"
                        "\n"
                        "[delayed_gcode BOOT]\n"
                        "initial_duration: 1\n";
    const auto sections = kmm::macro_text::split(cfg);
    QCOMPARE(sections.size(), 2);
    QCOMPARE(sections[0].name, QString("LOAD"));
    QCOMPARE(sections[0].kind, QString("gcode_macro"));
    QCOMPARE(sections[0].category, QString("Basic Macros"));
    QCOMPARE(sections[0].description, QString("Load filament"));
    QCOMPARE(sections[0].text,
             QString("# Load filament\n# with heat\n[gcode_macro LOAD]\ngcode:\n  M109 S220\n"));
    QCOMPARE(sections[1].kind, QString("delayed_gcode"));
    QCOMPARE(sections[1].category, QString("Basic Macros"));
}

void MacroTextTest::split_keepsDetachedCommentWithMacroAbove() {
    const QString cfg = "[gcode_macro A]\n"
                        "gcode:\n"
                        "  G28\n"
                        "\n"
                        "# belongs to A\n"
                        "\n"
                        "# about B\n"
                        "[gcode_macro B]\n"
                        "gcode:\n"
                        "  G1";
    const auto sections = kmm::macro_text::split(cfg);
    QCOMPARE(sections.size(), 2);
    QCOMPARE(sections[0].text, QString("[gcode_macro A]\ngcode:\n  G28\n\n# belongs to A\n"));
    QCOMPARE(sections[1].text, QString("# about B\n[gcode_macro B]\ngcode:\n  G1\n"));
}

} // namespace

QTEST_MAIN(MacroTextTest)
#include "macro_text_test.moc"
