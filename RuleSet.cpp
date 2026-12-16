#include "RuleSet.h"
#include <QJsonArray>

void RuleSet::add(std::unique_ptr<LineRule> rule) {
    if (rule) m_rules.push_back(std::move(rule));
}

void RuleSet::removeAt(int i) {
    if (i >= 0 && i < size()) m_rules.erase(m_rules.begin() + i);
}

void RuleSet::replaceAt(int i, std::unique_ptr<LineRule> rule) {
    if (rule && i >= 0 && i < size()) m_rules[i] = std::move(rule);
}

void RuleSet::move(int from, int to) {
    if (from < 0 || from >= size() || to < 0 || to >= size() || from == to) return;
    auto rule = std::move(m_rules[from]);
    m_rules.erase(m_rules.begin() + from);
    m_rules.insert(m_rules.begin() + to, std::move(rule));
}

void RuleSet::clear() { m_rules.clear(); }

LineRule* RuleSet::at(int i) const {
    return (i >= 0 && i < size()) ? m_rules[i].get() : nullptr;
}

QString RuleSet::descriptionAt(int i) const {
    return (i >= 0 && i < size()) ? m_rules[i]->description() : QString();
}

void RuleSet::apply(const QString& line, LineResult& result) const {
    for (const auto& r : m_rules)
        if (r->isEnabled()) r->apply(line, result);
}

LineResult RuleSet::evaluate(const QString& line) const {
    LineResult result;
    apply(line, result);
    return result;
}

QJsonObject RuleSet::toJson() const {
    QJsonArray arr;
    for (const auto& r : m_rules) arr.append(r->toJson());
    QJsonObject o;
    o["type"] = "set";
    o["enabled"] = isEnabled();
    o["rules"] = arr;
    return o;
}
