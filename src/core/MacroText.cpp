// SPDX-FileCopyrightText: 2024-2026 Jürgen Herrmann
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "core/MacroText.h"

#include <QCryptographicHash>
#include <QRegularExpression>
#include <QStringList>

namespace kmm::macro_text {

namespace {

const QRegularExpression& headerRe() {
    static const QRegularExpression re(R"(^\[([^\]]+)\]\s*$)");
    return re;
}

const QRegularExpression& macroRe() {
    static const QRegularExpression re(R"(^(gcode_macro|delayed_gcode)\s+(.+)$)",
                                       QRegularExpression::CaseInsensitiveOption);
    return re;
}

const QRegularExpression& ruleRe() {
    static const QRegularExpression re(R"(^#{10,}\s*$)");
    return re;
}

QString rstrip(const QString& line) {
    qsizetype end = line.size();
    while (end > 0 && line.at(end - 1).isSpace())
        --end;
    return line.left(end);
}

bool isTopComment(const QString& line) {
    return line.startsWith('#');
}

QString commentText(const QString& line) {
    qsizetype i = 0;
    while (i < line.size() && line.at(i) == '#')
        ++i;
    return line.mid(i).trimmed();
}

/// Lines with their line break kept, like Python's splitlines(keepends=True) for \n files.
QStringList linesKeepEnds(const QString& content) {
    QStringList lines;
    qsizetype start = 0;
    while (start < content.size()) {
        qsizetype nl = content.indexOf('\n', start);
        if (nl < 0) {
            lines << content.mid(start);
            break;
        }
        lines << content.mid(start, nl - start + 1);
        start = nl + 1;
    }
    return lines;
}

qsizetype blockStart(const QStringList& lines, qsizetype header) {
    qsizetype i = header;
    while (i > 0 && isTopComment(lines.at(i - 1)))
        --i;
    return i;
}

/// Title of the last banner in lines[from, to): text between its two last rules.
QString bannerTitle(const QStringList& lines, qsizetype from, qsizetype to, qsizetype* afterLast) {
    QList<qsizetype> rules;
    for (qsizetype i = from; i < to; ++i)
        if (ruleRe().match(rstrip(lines.at(i))).hasMatch())
            rules << i;
    if (rules.isEmpty())
        return {};
    if (afterLast)
        *afterLast = rules.last() + 1;
    if (rules.size() < 2)
        return {};
    QStringList parts;
    for (qsizetype i = rules.at(rules.size() - 2) + 1; i < rules.last(); ++i) {
        const QString t = commentText(lines.at(i));
        if (!t.isEmpty())
            parts << t;
    }
    return parts.join(' ');
}

} // namespace

QString normalize(const QString& text) {
    QString t = text;
    t.replace("\r\n", "\n");
    QStringList lines = t.split('\n');
    for (auto& line : lines)
        line = rstrip(line);
    return lines.join('\n').trimmed() + '\n';
}

QString checksum(const QString& text) {
    return QString::fromLatin1(
        QCryptographicHash::hash(normalize(text).toUtf8(), QCryptographicHash::Sha256).toHex());
}

QString kindOf(const QString& text) {
    for (const QString& line : text.split('\n')) {
        auto h = headerRe().match(line.trimmed());
        if (!h.hasMatch())
            continue;
        auto m = macroRe().match(h.captured(1));
        if (m.hasMatch() && m.captured(1).compare(DELAYED_GCODE, Qt::CaseInsensitive) == 0)
            return DELAYED_GCODE;
        return GCODE_MACRO;
    }
    return GCODE_MACRO;
}

QList<Section> split(const QString& content) {
    QString c = content;
    c.replace("\r\n", "\n");
    const QStringList lines = linesKeepEnds(c);
    QList<qsizetype> headers;
    for (qsizetype i = 0; i < lines.size(); ++i)
        if (headerRe().match(lines.at(i).trimmed()).hasMatch())
            headers << i;

    QList<Section> out;
    QString category;
    qsizetype scanned = 0;
    for (qsizetype pos = 0; pos < headers.size(); ++pos) {
        const qsizetype header = headers.at(pos);
        // banners since the last header set the category
        for (qsizetype i = scanned; i < header; ++i) {
            if (!ruleRe().match(rstrip(lines.at(i))).hasMatch())
                continue;
            qsizetype end = i + 1;
            while (end < header && isTopComment(lines.at(end)))
                ++end;
            const QString title = bannerTitle(lines, i, end, nullptr);
            if (!title.isEmpty())
                category = title;
        }
        scanned = header + 1;

        auto m = macroRe().match(headerRe().match(lines.at(header).trimmed()).captured(1));
        if (!m.hasMatch())
            continue;

        const qsizetype lead = blockStart(lines, header);
        qsizetype start = lead;
        qsizetype after = -1;
        bannerTitle(lines, lead, header, &after);
        if (after >= 0)
            start = after;
        const qsizetype stop =
            pos + 1 < headers.size() ? blockStart(lines, headers.at(pos + 1)) : lines.size();
        qsizetype end = stop - 1;
        while (end > header && lines.at(end).trimmed().isEmpty())
            --end;

        Section s;
        s.kind = m.captured(1).toLower();
        s.name = m.captured(2).trimmed();
        s.category = category;
        for (qsizetype i = start; i < header; ++i) {
            const QString t = commentText(lines.at(i));
            if (!t.isEmpty()) {
                s.description = t;
                break;
            }
        }
        for (qsizetype i = start; i <= end; ++i)
            s.text += lines.at(i);
        if (!s.text.endsWith('\n'))
            s.text += '\n';
        out << s;
    }
    return out;
}

} // namespace kmm::macro_text
