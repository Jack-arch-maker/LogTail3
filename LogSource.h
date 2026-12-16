#pragma once
#include <QObject>
#include <QTimer>
#include <QString>
#include <QStringList>
#include <vector>
#include "LogObserver.h"

/**
 * OBSERVER PATTERN - Subject role (abstract).
 * Owns the polling timer; subclasses implement poll().
 */
class LogSource : public QObject {
    Q_OBJECT
public:
    explicit LogSource(QObject* parent = nullptr);
    ~LogSource() override = default;

    void attach(LogObserver* observer);
    void detach(LogObserver* observer);

    /// Poll once immediately, then every intervalMs milliseconds.
    void start(int intervalMs = 500);
    void stop();
    /// Pause/resume polling. Nothing is lost: on resume the source catches up.
    void pause();
    void resume();
    bool isPaused() const { return m_paused; }
    void setInterval(int intervalMs);

    virtual QString displayName() const = 0;
    /// Check the underlying resource for new data and notify observers.
    virtual void poll() = 0;

signals:
    /// Non-fatal problem (file missing, directory gone, ...). Shown in the status bar.
    void errorOccurred(const QString& message);

protected:
    void notifyAppended(const QStringList& lines);
    void notifyReset(const QString& name);

private:
    std::vector<LogObserver*> m_observers;
    QTimer m_timer;
    int m_interval = 500;
    bool m_paused = false;
};
