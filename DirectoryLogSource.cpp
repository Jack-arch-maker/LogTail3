#include "DirectoryLogSource.h"
#include "LogSourceFactory.h"
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>

DirectoryLogSource::DirectoryLogSource(const QString& dirPath, const QString& nameFilter,
                                       qint64 initialTailBytes, QObject* parent)
    : LogSource(parent), m_dir(dirPath), m_initialTail(initialTailBytes) {
    m_filters = nameFilter.split(QRegularExpression("[;,\\s]+"), Qt::SkipEmptyParts);
    if (m_filters.isEmpty()) m_filters << "*";
}

QString DirectoryLogSource::displayName() const {
    return m_current ? m_current->displayName() : m_dir;
}

void DirectoryLogSource::poll() {
    QDir dir(m_dir);
    if (!dir.exists()) {
        if (!m_errorReported) {
            m_errorReported = true;
            emit errorOccurred(tr("Directory does not exist: %1").arg(m_dir));
        }
        return;
    }
    m_errorReported = false;
    dir.setNameFilters(m_filters);

    // Newest first (by modification time).
    const QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::Readable, QDir::Time);
    if (files.isEmpty()) {
        if (!m_emptyReported) {
            m_emptyReported = true;
            emit errorOccurred(tr("Waiting for files matching \"%1\" in %2")
                                   .arg(m_filters.join(' '), m_dir));
        }
        return;
    }
    m_emptyReported = false;

    const QFileInfo& newest = files.first();
    bool switchNeeded = !m_current;
    if (m_current && newest.absoluteFilePath() != m_currentPath) {
        // Only switch when the other file is genuinely newer (or ours vanished);
        // this prevents flip-flopping when timestamps tie.
        const QFileInfo cur(m_currentPath);
        switchNeeded = !cur.exists() || newest.lastModified() > cur.lastModified();
    }

    if (switchNeeded) {
        // First file: tail the end of it. Files created later: read from the start.
        const qint64 tail = m_firstFile ? m_initialTail : 0;
        m_firstFile = false;
        m_currentPath = newest.absoluteFilePath();
        m_current = LogSourceFactory::createForFile(m_currentPath, tail);
        m_current->attach(this);
        connect(m_current.get(), &LogSource::errorOccurred, this, &LogSource::errorOccurred);
        notifyReset(newest.absoluteFilePath());   // tell the view to clear and retitle
    }
    m_current->poll();
}

// Re-broadcast events from the inner file source to our own observers.
void DirectoryLogSource::onLinesAppended(const QStringList& lines) { notifyAppended(lines); }
void DirectoryLogSource::onSourceReset(const QString& name) { notifyReset(name); }
