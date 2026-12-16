#pragma once
#include <QString>
#include <QColor>
#include <QJsonObject>

/// Accumulates the verdicts of all rules for a single line.
struct LineResult {
    bool excluded = false;       ///< an Exclude rule matched
    bool sawInclude = false;     ///< at least one Include rule exists
    bool matchedInclude = false; ///< an Include rule matched
    bool hasColor = false;
    QColor color;

    bool visible() const { return !excluded && (!sawInclude || matchedInclude); }
};

/**
 * STRATEGY PATTERN (behavioral) - Strategy interface.
 * Each rule decides how it affects a line. LogView only talks to this interface.
 * Also the Component of the COMPOSITE pattern (see RuleSet).
 */
class LineRule {
public:
    virtual ~LineRule() = default;
    virtual void apply(const QString& line, LineResult& result) const = 0;
    virtual QString description() const = 0;
    virtual QJsonObject toJson() const = 0;

    bool isEnabled() const { return m_enabled; }
    void setEnabled(bool on) { m_enabled = on; }

private:
    bool m_enabled = true;
};
