#pragma once
#include "LogSource.h"
#include "FileLogSource.h"
#include <memory>

/**
 * Auto-Load feature. Watches a directory, always tails the most recently
 * modified file (matching an optional name filter), and switches automatically
 * when a newer file appears.
 *
 * It is both a Subject (to the GUI) and an Observer (of its inner
 * FileLogSource), re-broadcasting the inner source's events. It acts as a
 * wrapper (decorator-like) around the current FileLogSource.
 */
class DirectoryLogSource : public LogSource, public LogObserver {
    Q_OBJECT
public:
    explicit DirectoryLogSource(const QString& dirPath,
                                const QString& nameFilter = "*",
                                qint64 initialTailBytes = 0,
                                QObject* parent = nullptr);

    QString displayName() const override;
    void poll() override;

    // LogObserver (events coming from the inner FileLogSource)
    void onLinesAppended(const QStringList& lines) override;
    void onSourceReset(const QString& name) override;

private:
    QString m_dir;
    QStringList m_filters;
    qint64 m_initialTail;
    bool m_firstFile = true;
    bool m_errorReported = false;
    bool m_emptyReported = false;
    std::unique_ptr<LogSource> m_current;   ///< made by LogSourceFactory::createForFile
    QString m_currentPath;
};
