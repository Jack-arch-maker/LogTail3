#pragma once
#include <QPlainTextEdit>
#include <QStringList>
#include "LogObserver.h"
#include <memory>

class RegexRule;

class RuleSet;

/// Read-only text view. Concrete Observer of a LogSource. Keeps the raw lines so
/// that rule changes can be re-applied, and caps memory at maxLines.
class LogView : public QPlainTextEdit, public LogObserver {
    Q_OBJECT
public:
    explicit LogView(QWidget* parent = nullptr);
    ~LogView() override;

    void setRuleSet(const RuleSet* rules) { m_rules = rules; }
    void setAutoScroll(bool on) { m_autoScroll = on; }
    bool autoScroll() const { return m_autoScroll; }
    void setMaxLines(int n);

    /// Temporary "quick filter" from the toolbar: only lines matching this regex
    /// are shown (in addition to the rule list). Empty text removes the filter.
    /// Returns false if the pattern is not a valid regular expression.
    bool setQuickFilter(const QString& pattern);
    bool hasQuickFilter() const { return m_quickFilter != nullptr; }

    /// Re-apply rules to all stored lines (call after the rules change).
    void refresh();
    /// Clear the display and the stored lines.
    void clearAll();
    /// Selected text, or all visible text if nothing is selected.
    QString capturedText() const;

    int totalLines() const { return static_cast<int>(m_lines.size()); }
    int shownLines() const;

    // LogObserver
    void onLinesAppended(const QStringList& lines) override;
    void onSourceReset(const QString& sourceName) override;

signals:
    void statsChanged(int total, int shown);
    void sourceNameChanged(const QString& name);
    void captureRequested();

protected:
    void contextMenuEvent(QContextMenuEvent* event) override;

private:
    void appendLines(const QStringList& lines);
    void scrollToEnd();
    void emitStats();

    const RuleSet* m_rules = nullptr;
    std::unique_ptr<RegexRule> m_quickFilter;   ///< optional AND-filter from the toolbar
    QStringList m_lines;            ///< raw lines, kept so rules can be re-applied
    bool m_autoScroll = true;
    bool m_displayedAny = false;    ///< has at least one line been written to the document?
    int m_maxLines = 100000;
};
