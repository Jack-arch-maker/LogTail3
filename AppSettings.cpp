#include "AppSettings.h"
#include <QStandardPaths>
#include <QDir>
#include <algorithm>

AppSettings& AppSettings::instance() {
    static AppSettings s;
    return s;
}

AppSettings::AppSettings() = default;

int AppSettings::pollIntervalMs() const {
    return std::clamp(m_settings.value("pollIntervalMs", kDefaultPollMs).toInt(), 50, 60000);
}
void AppSettings::setPollIntervalMs(int ms) { m_settings.setValue("pollIntervalMs", ms); }

int AppSettings::maxLines() const {
    return std::clamp(m_settings.value("maxLines", kDefaultMaxLines).toInt(), 100, 5000000);
}
void AppSettings::setMaxLines(int n) { m_settings.setValue("maxLines", n); }

int AppSettings::initialTailKb() const {
    return std::max(0, m_settings.value("initialTailKb", kDefaultTailKb).toInt());
}
void AppSettings::setInitialTailKb(int kb) { m_settings.setValue("initialTailKb", kb); }

QString AppSettings::nameFilter() const {
    const QString f = m_settings.value("nameFilter", "*").toString().trimmed();
    return f.isEmpty() ? QStringLiteral("*") : f;
}
void AppSettings::setNameFilter(const QString& f) { m_settings.setValue("nameFilter", f); }

bool AppSettings::autoScroll() const { return m_settings.value("autoScroll", true).toBool(); }
void AppSettings::setAutoScroll(bool on) { m_settings.setValue("autoScroll", on); }

QByteArray AppSettings::windowGeometry() const { return m_settings.value("geometry").toByteArray(); }
void AppSettings::setWindowGeometry(const QByteArray& g) { m_settings.setValue("geometry", g); }

QStringList AppSettings::recentPaths() const { return m_settings.value("recentPaths").toStringList(); }

void AppSettings::addRecentPath(const QString& path) {
    QStringList list = recentPaths();
    list.removeAll(path);
    list.prepend(path);
    while (list.size() > 8) list.removeLast();
    m_settings.setValue("recentPaths", list);
}
void AppSettings::clearRecentPaths() { m_settings.remove("recentPaths"); }

QString AppSettings::lastBrowseDir() const {
    return m_settings.value("lastBrowseDir", QDir::homePath()).toString();
}
void AppSettings::setLastBrowseDir(const QString& d) { m_settings.setValue("lastBrowseDir", d); }

QString AppSettings::rulesFilePath() const {
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/rules.json";
}
