#include "LogView.h"
#include "RuleSet.h"
#include "RegexRule.h"
#include "Theme.h"
#include <QScrollBar>
#include <QTextCursor>
#include <QTextCharFormat>
#include <QFontDatabase>
#include <QMenu>
#include <QAction>
#include <QContextMenuEvent>

LogView::LogView(QWidget* parent) : QPlainTextEdit(parent) {
    setReadOnly(true);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    QFont mono(Theme::monoFamily());
    mono.setStyleHint(QFont::Monospace);
    mono.setPointSizeF(9.5);
    setFont(mono);
    document()->setDocumentMargin(10);
    setMaximumBlockCount(m_maxLines);
}

LogView::~LogView() = default;   // RegexRule is complete here (unique_ptr member)

bool LogView::setQuickFilter(const QString& pattern) {
    if (pattern.isEmpty()) {
        m_quickFilter.reset();
    } else {
        auto rule = std::make_unique<RegexRule>(pattern, RegexRule::Action::Include);
        if (!rule->isValid()) return false;           // keep the previous filter
        m_quickFilter = std::move(rule);
    }
    refresh();
    return true;
}

void LogView::setMaxLines(int n) {
    m_maxLines = n;
    setMaximumBlockCount(n);            // the document drops the oldest blocks itself
    if (m_lines.size() > n) m_lines.remove(0, m_lines.size() - n);
    emitStats();
}

int LogView::shownLines() const {
    return m_displayedAny ? document()->blockCount() : 0;
}

void LogView::onLinesAppended(const QStringList& lines) {
    m_lines += lines;
    if (m_lines.size() > m_maxLines) m_lines.remove(0, m_lines.size() - m_maxLines);
    appendLines(lines);
    if (m_autoScroll) scrollToEnd();
    emitStats();
}

void LogView::onSourceReset(const QString& sourceName) {
    clearAll();
    emit sourceNameChanged(sourceName);
}

void LogView::clearAll() {
    m_lines.clear();
    QPlainTextEdit::clear();
    m_displayedAny = false;
    emitStats();
}

void LogView::refresh() {
    QPlainTextEdit::clear();
    m_displayedAny = false;
    appendLines(m_lines);
    if (m_autoScroll) scrollToEnd();
    emitStats();
}

void LogView::appendLines(const QStringList& lines) {
    QTextCursor c(document());
    c.beginEditBlock();                 // one undo/layout pass for the whole batch
    c.movePosition(QTextCursor::End);

    for (const QString& line : lines) {
        const LineResult r = m_rules ? m_rules->evaluate(line) : LineResult();
        if (!r.visible()) continue;
        if (m_quickFilter) {                         // quick filter is ANDed with the rules
            LineResult q;
            m_quickFilter->apply(line, q);
            if (!q.matchedInclude) continue;
        }

        QTextCharFormat fmt;
        if (r.hasColor) {
            fmt.setBackground(r.color);
            fmt.setForeground(r.color.lightness() > 140 ? Qt::black : Qt::white);
        }
        if (m_displayedAny) c.insertBlock(QTextBlockFormat(), QTextCharFormat());
        c.insertText(line, fmt);
        m_displayedAny = true;
    }
    c.endEditBlock();
}

void LogView::scrollToEnd() {
    verticalScrollBar()->setValue(verticalScrollBar()->maximum());
}

void LogView::emitStats() { emit statsChanged(totalLines(), shownLines()); }

QString LogView::capturedText() const {
    QString t = textCursor().selectedText();
    if (t.isEmpty()) return toPlainText();
    return t.replace(QChar::ParagraphSeparator, '\n');   // Qt's selection newline
}

void LogView::contextMenuEvent(QContextMenuEvent* e) {
    QMenu* menu = createStandardContextMenu();
    menu->addSeparator();
    QAction* cap = menu->addAction(tr("Capture to new window"));
    connect(cap, &QAction::triggered, this, &LogView::captureRequested);
    menu->exec(e->globalPos());
    delete menu;
}
