#include "LogSource.h"
#include <algorithm>

LogSource::LogSource(QObject* parent) : QObject(parent) {
    connect(&m_timer, &QTimer::timeout, this, [this] { poll(); });
}

void LogSource::attach(LogObserver* o) {
    if (o && std::find(m_observers.begin(), m_observers.end(), o) == m_observers.end())
        m_observers.push_back(o);
}

void LogSource::detach(LogObserver* o) {
    m_observers.erase(std::remove(m_observers.begin(), m_observers.end(), o),
                      m_observers.end());
}

void LogSource::start(int intervalMs) {
    m_interval = intervalMs;
    m_paused = false;
    poll();
    m_timer.start(intervalMs);
}

void LogSource::stop() { m_timer.stop(); }

void LogSource::pause() {
    if (m_paused) return;
    m_paused = true;
    m_timer.stop();
}

void LogSource::resume() {
    if (!m_paused) return;
    m_paused = false;
    poll();                       // catch up immediately
    m_timer.start(m_interval);
}

void LogSource::setInterval(int intervalMs) {
    m_interval = intervalMs;
    if (m_timer.isActive()) m_timer.setInterval(intervalMs);
}

void LogSource::notifyAppended(const QStringList& lines) {
    for (auto* o : m_observers) o->onLinesAppended(lines);
}

void LogSource::notifyReset(const QString& name) {
    for (auto* o : m_observers) o->onSourceReset(name);
}
