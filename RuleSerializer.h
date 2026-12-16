#pragma once
#include <memory>
#include <QString>
#include <QJsonObject>
#include "RuleSet.h"

/**
 * Persists rules as JSON. fromJson() is also a small FACTORY: it decides which
 * concrete LineRule (RegexRule or nested RuleSet) to build from a "type" field.
 */
class RuleSerializer {
public:
    static std::unique_ptr<LineRule> fromJson(const QJsonObject& obj);
    static bool save(const RuleSet& rules, const QString& path, QString* error = nullptr);
    /// Replaces the contents of 'target' only if the whole file parses.
    static bool load(RuleSet& target, const QString& path, QString* error = nullptr);
};
