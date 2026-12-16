#pragma once
#include "LineRule.h"
#include <QRegularExpression>

/// Concrete strategy: highlight, include-only, or exclude lines matching a regex.
class RegexRule : public LineRule {
public:
    enum class Action { Highlight, Include, Exclude };

    RegexRule(const QString& pattern, Action action,
              const QColor& color = Qt::yellow, bool caseSensitive = false);

    bool isValid() const;
    QString errorString() const;

    QString pattern() const { return m_regex.pattern(); }
    Action action() const { return m_action; }
    QColor color() const { return m_color; }
    bool caseSensitive() const { return m_caseSensitive; }

    void apply(const QString& line, LineResult& result) const override;
    QString description() const override;
    QJsonObject toJson() const override;

    static QString actionName(Action a);
    static bool actionFromName(const QString& name, Action& out);

private:
    QRegularExpression m_regex;
    Action m_action;
    QColor m_color;
    bool m_caseSensitive;
};
