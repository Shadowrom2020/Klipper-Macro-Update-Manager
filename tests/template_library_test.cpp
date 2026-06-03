// SPDX-FileCopyrightText: 2024-2026 Juergen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/TemplateLibrary.h"

#include <algorithm>
#include <QtTest/QtTest>

namespace {

class TemplateLibraryTest : public QObject {
    Q_OBJECT

  private slots:
    void allTemplates_returnsKnownTemplates();
    void byCategory_isCaseInsensitive();
    void byName_isCaseInsensitive();
    void searchByTag_isCaseInsensitive();
};

void TemplateLibraryTest::allTemplates_returnsKnownTemplates() {
    const auto& templates = kmm::TemplateLibrary::allTemplates();

    QVERIFY(!templates.isEmpty());
    QVERIFY(std::any_of(templates.begin(), templates.end(), [](const kmm::MacroTemplate& t) {
        return t.name == "PRINT_START";
    }));
}

void TemplateLibraryTest::byCategory_isCaseInsensitive() {
    const auto templates = kmm::TemplateLibrary::byCategory("printing");

    QVERIFY(!templates.isEmpty());
    QVERIFY(std::all_of(templates.begin(), templates.end(), [](const kmm::MacroTemplate& t) {
        return t.category.compare("Printing", Qt::CaseInsensitive) == 0;
    }));
}

void TemplateLibraryTest::byName_isCaseInsensitive() {
    const auto tpl = kmm::TemplateLibrary::byName("print_end");

    QVERIFY(tpl.has_value());
    QCOMPARE(tpl->name, QString("PRINT_END"));
}

void TemplateLibraryTest::searchByTag_isCaseInsensitive() {
    const auto templates = kmm::TemplateLibrary::searchByTag("CONTROL");

    QVERIFY(!templates.isEmpty());
    QVERIFY(std::any_of(templates.begin(), templates.end(), [](const kmm::MacroTemplate& t) {
        return t.name == "PAUSE" || t.name == "RESUME" || t.name == "CANCEL_PRINT";
    }));
}

} // namespace

QTEST_MAIN(TemplateLibraryTest)
#include "template_library_test.moc"
