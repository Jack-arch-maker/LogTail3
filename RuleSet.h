#pragma once
#include "LineRule.h"
#include <memory>
#include <vector>

/**
 * COMPOSITE PATTERN (structural) - Composite role.
 * A RuleSet is itself a LineRule that contains other LineRules, so the view
 * can treat one rule or a whole list uniformly (and RuleSets could nest).
 */
class RuleSet : public LineRule {
public:
    void add(std::unique_ptr<LineRule> rule);
    void removeAt(int index);
    void replaceAt(int index, std::unique_ptr<LineRule> rule);
    /// Move the rule at 'from' so it ends up at index 'to'.
    void move(int from, int to);
    void clear();

    int size() const { return static_cast<int>(m_rules.size()); }
    LineRule* at(int index) const;
    QString descriptionAt(int index) const;

    /// Applies every *enabled* child rule.
    void apply(const QString& line, LineResult& result) const override;
    QString description() const override { return QString("RuleSet(%1)").arg(size()); }
    QJsonObject toJson() const override;

    /// Convenience: run all rules on a line and return the combined verdict.
    LineResult evaluate(const QString& line) const;

private:
    std::vector<std::unique_ptr<LineRule>> m_rules;
};
