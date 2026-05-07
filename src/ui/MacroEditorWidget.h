// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <QEvent>
#include <QPaintEvent>
#include <QPlainTextEdit>
#include <QResizeEvent>
#include <QWidget>

namespace kmm {

class KlipperHighlighter;

/// Code editor with line numbers and syntax highlighting.
/// Mirrors MacroEditorWidget from Python.
class MacroEditorWidget : public QPlainTextEdit {
    Q_OBJECT
  public:
    explicit MacroEditorWidget(QWidget* parent = nullptr);

    // Paint the line-number gutter.
    void lineNumberAreaPaintEvent(QPaintEvent* event);
    int lineNumberAreaWidth() const;

    QString content() const {
        return toPlainText();
    }
    void setContent(const QString& text);

  signals:
    void macroSaved(const QString& content);

  protected:
    void changeEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

  private slots:
    void updateLineNumberAreaWidth(int newBlockCount);
    void updateLineNumberArea(const QRect& rect, int dy);
    void onSaveRequested();

  private:
    void refreshTheme();

    QWidget* m_lineNumberArea;
    KlipperHighlighter* m_highlighter;
};

/// Companion gutter widget.
class LineNumberArea : public QWidget {
  public:
    explicit LineNumberArea(MacroEditorWidget* editor) : QWidget(editor), m_editor(editor) {}
    QSize sizeHint() const override {
        return {m_editor->lineNumberAreaWidth(), 0};
    }

  protected:
    void paintEvent(QPaintEvent* event) override {
        m_editor->lineNumberAreaPaintEvent(event);
    }

  private:
    MacroEditorWidget* m_editor;
};

} // namespace kmm
