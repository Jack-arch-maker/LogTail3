#include "RuleSerializer.h"
#include "RegexRule.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <vector>

static void setError(QString* e, const QString& m) { if (e) *e = m; }

std::unique_ptr<LineRule> RuleSerializer::fromJson(const QJsonObject& o) {
    const QString type = o.value("type").toString();
    std::unique_ptr<LineRule> rule;

    if (type == "regex") {
        RegexRule::Action action;
        if (!RegexRule::actionFromName(o.value("action").toString(), action)) return nullptr;
        QColor color(o.value("color").toString("#ffff00"));
        if (!color.isValid()) color = Qt::yellow;
        auto r = std::make_unique<RegexRule>(o.value("pattern").toString(), action, color,
                                             o.value("caseSensitive").toBool(false));
        if (!r->isValid()) return nullptr;
        rule = std::move(r);
    } else if (type == "set") {
        auto set = std::make_unique<RuleSet>();
        for (const QJsonValue& v : o.value("rules").toArray())
            set->add(fromJson(v.toObject()));      // add() ignores nullptr
        rule = std::move(set);
    } else {
        return nullptr;
    }
    rule->setEnabled(o.value("enabled").toBool(true));
    return rule;
}

bool RuleSerializer::save(const RuleSet& rules, const QString& path, QString* error) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QJsonObject root = rules.toJson();
    root["version"] = 1;

    QSaveFile f(path);                              // atomic write
    if (!f.open(QIODevice::WriteOnly)) {
        setError(error, f.errorString());
        return false;
    }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        setError(error, f.errorString());
        return false;
    }
    return true;
}

bool RuleSerializer::load(RuleSet& target, const QString& path, QString* error) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        setError(error, f.errorString());
        return false;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (doc.isNull() || !doc.isObject()) {
        setError(error, doc.isNull() ? pe.errorString() : QStringLiteral("Not a rules file"));
        return false;
    }

    std::vector<std::unique_ptr<LineRule>> loaded;
    for (const QJsonValue& v : doc.object().value("rules").toArray())
        if (auto r = fromJson(v.toObject())) loaded.push_back(std::move(r));

    target.clear();
    for (auto& r : loaded) target.add(std::move(r));
    return true;
}
