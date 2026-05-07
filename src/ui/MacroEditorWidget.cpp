// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ui/MacroEditorWidget.h"
#include "ui/KlipperHighlighter.h"

#include <QEvent>
#include <QFontMetrics>
#include <QKeySequence>
#include <QPainter>
#include <QPalette>
#include <QScrollBar>

namespace kmm {

MacroEditorWidget::MacroEditorWidget(QWidget* parent) : QPlainTextEdit(parent) {
    m_lineNumberArea = new LineNumberArea(this);
    m_highlighter = new KlipperHighlighter(document());

    // Editor appearance
    QFont font("Monospace");
    font.setStyleHint(QFont::TypeWriter);
    font.setPointSize(10);
    setFont(font);
    setTabStopDistance(QFontMetricsF(font).horizontalAdvance(' ') * 4);
    setLineWrapMode(QPlainTextEdit::NoWrap);

    // Line number signals
    connect(this, &QPlainTextEdit::blockCountChanged, this,
            &MacroEditorWidget::updateLineNumberAreaWidth);
    connect(this, &QPlainTextEdit::updateRequest, this, &MacroEditorWidget::updateLineNumberArea);
    updateLineNumberAreaWidth(0);
}

void MacroEditorWidget::refreshTheme() {
    if (m_highlighter != nullptr) {
        delete m_highlighter;
    }

    // Recreate the highlighter so colors track the currently active palette.
    m_highlighter = new KlipperHighlighter(document());
    m_lineNumberArea->update();
    viewport()->update();
}

// ── line numbers ──────────────────────────────────────────────────────────────
int MacroEditorWidget::lineNumberAreaWidth() const {
    int digits = 1;
    int max = std::max(1, blockCount());
    while (max >= 10) {
        max /= 10;
        ++digits;
    }
    return 6 + fontMetrics().horizontalAdvance('9') * digits;
}

void MacroEditorWidget::updateLineNumberAreaWidth(int /*newBlockCount*/) {
    setViewportMargins(lineNumberAreaWidth(), 0, 0, 0);
}

void MacroEditorWidget::updateLineNumberArea(const QRect& rect, int dy) {
    if (dy)
        m_lineNumberArea->scroll(0, dy);
    else
        m_lineNumberArea->update(0, rect.y(), m_lineNumberArea->width(), rect.height());
    if (rect.contains(viewport()->rect()))
        updateLineNumberAreaWidth(0);
}

void MacroEditorWidget::resizeEvent(QResizeEvent* e) {
    QPlainTextEdit::resizeEvent(e);
    QRect cr = contentsRect();
    m_lineNumberArea->setGeometry(cr.left(), cr.top(), lineNumberAreaWidth(), cr.height());
}

void MacroEditorWidget::lineNumberAreaPaintEvent(QPaintEvent* event) {
    QPainter painter(m_lineNumberArea);

    const QPalette pal = palette();
    const bool darkTheme = pal.color(QPalette::Base).lightness() < 128;
    QColor gutterBg = pal.color(QPalette::Base);
    gutterBg = darkTheme ? gutterBg.lighter(120) : gutterBg.darker(106);
    QColor gutterFg = pal.color(QPalette::Text);
    gutterFg.setAlpha(darkTheme ? 170 : 140);

    painter.fillRect(event->rect(), gutterBg);

    QTextBlock block = firstVisibleBlock();
    int num = block.blockNumber();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + qRound(blockBoundingRect(block).height());

    while (block.isValid() && top <= event->rect().bottom()) {
        if (block.isVisible() && bottom >= event->rect().top()) {
            painter.setPen(gutterFg);
            painter.drawText(0, top, m_lineNumberArea->width() - 3, fontMetrics().height(),
                             Qt::AlignRight, QString::number(num + 1));
        }
        block = block.next();
        top = bottom;
        bottom = top + qRound(blockBoundingRect(block).height());
        ++num;
    }
}

void MacroEditorWidget::changeEvent(QEvent* event) {
    QPlainTextEdit::changeEvent(event);

    if (event->type() == QEvent::PaletteChange ||
        event->type() == QEvent::ApplicationPaletteChange || event->type() == QEvent::StyleChange) {
        refreshTheme();
    }
}

// ── content ───────────────────────────────────────────────────────────────────
void MacroEditorWidget::setContent(const QString& text) {
    setPlainText(text);
    // Move cursor to start
    QTextCursor cursor = textCursor();
    cursor.movePosition(QTextCursor::Start);
    setTextCursor(cursor);
}

void MacroEditorWidget::onSaveRequested() {
    emit macroSaved(toPlainText());
}

} // namespace kmm
