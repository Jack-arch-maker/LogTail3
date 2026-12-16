#include "RegexRule.h"

RegexRule::RegexRule(const QString& pattern, Action action, const QColor& color, bool cs)
    : m_regex(pattern, cs ? QRegularExpression::NoPatternOption
                          : QRegularExpression::CaseInsensitiveOption),
      m_action(action), m_color(color), m_caseSensitive(cs) {
    if (isValid()) m_regex.optimize();      // JIT-compile: lines are matched often
}

bool RegexRule::isValid() const { return !m_regex.pattern().isEmpty() && m_regex.isValid(); }

QString RegexRule::errorString() const {
    return m_regex.pattern().isEmpty() ? QStringLiteral("Pattern is empty")
                                       : m_regex.errorString();
}

void RegexRule::apply(const QString& line, LineResult& r) const {
    if (!isValid()) return;
    const bool hit = m_regex.match(line).hasMatch();

    switch (m_action) {
    case Action::Highlight:
        if (hit) { r.hasColor = true; r.color = m_color; }   // later rules win
        break;
    case Action::Include:
        r.sawInclude = true;
        if (hit) r.matchedInclude = true;
        break;
    case Action::Exclude:
        if (hit) r.excluded = true;
        break;
    }
}

QString RegexRule::actionName(Action a) {
    switch (a) {
    case Action::Highlight: return "highlight";
    case Action::Include:   return "include";
    case Action::Exclude:   return "exclude";
    }
    return "highlight";
}

bool RegexRule::actionFromName(const QString& name, Action& out) {
    const QString n = name.toLower();
    if (n == "highlight") { out = Action::Highlight; return true; }
    if (n == "include")   { out = Action::Include;   return true; }
    if (n == "exclude")   { out = Action::Exclude;   return true; }
    return false;
}

QString RegexRule::description() const {
    QString name = actionName(m_action);
    name[0] = name[0].toUpper();
    return QString("[%1] %2%3").arg(name, m_regex.pattern(),
                                    m_caseSensitive ? " (case-sensitive)" : "");
}

QJsonObject RegexRule::toJson() const {
    QJsonObject o;
    o["type"] = "regex";
    o["pattern"] = m_regex.pattern();
    o["action"] = actionName(m_action);
    o["color"] = m_color.name();
    o["caseSensitive"] = m_caseSensitive;
    o["enabled"] = isEnabled();
    return o;
}
