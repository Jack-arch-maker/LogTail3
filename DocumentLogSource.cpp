#include "DocumentLogSource.h"
#include <QFile>
#include <QFileInfo>

DocumentLogSource::DocumentLogSource(const QString& path, std::unique_ptr<TextExtractor> extractor,
                                     QObject* parent)
    : LogSource(parent), m_path(path), m_extractor(std::move(extractor)) {}

void DocumentLogSource::poll() {
    const QFileInfo info(m_path);
    if (!info.exists()) {
        if (!m_errorReported) {
            m_errorReported = true;
            emit errorOccurred(tr("File does not exist: %1").arg(m_path));
        }
        return;
    }
    // Unchanged since the last load: nothing to do.
    if (m_loaded && info.size() == m_size && info.lastModified() == m_modified)
        return;

    // Read everything and close the file at once (no lock while decoding).
    QByteArray bytes;
    {
        QFile f(m_path);
        if (!f.open(QIODevice::ReadOnly)) {
            if (!m_errorReported) {
                m_errorReported = true;
                emit errorOccurred(tr("Cannot open %1").arg(m_path));
            }
            return;
        }
        bytes = f.readAll();
    }

    QStringList fresh;
    QString err;
    if (!m_extractor->extract(bytes, m_path, fresh, &err)) {
        // Usually the writer is still saving; try again on the next poll.
        if (!m_errorReported) {
            m_errorReported = true;
            emit errorOccurred(tr("%1: %2").arg(QFileInfo(m_path).fileName(), err));
        }
        return;
    }
    if (fresh.isEmpty())
        fresh << tr("(%1 with no readable text - it may contain only images.)").arg(m_extractor->formatName());
    m_errorReported = false;
    m_size = info.size();
    m_modified = info.lastModified();

    if (!m_loaded) {
        m_loaded = true;
        m_lines = fresh;
        notifyAppended(m_lines);
        return;
    }

    // Text only grew at the end: append just the new lines (true "tail" behaviour).
    bool appendOnly = fresh.size() >= m_lines.size();
    for (int i = 0; appendOnly && i < m_lines.size(); ++i)
        appendOnly = (fresh[i] == m_lines[i]);

    if (appendOnly) {
        const QStringList added = fresh.mid(m_lines.size());
        m_lines = fresh;
        if (!added.isEmpty()) notifyAppended(added);
    } else {
        m_lines = fresh;
        notifyReset(m_path);
        notifyAppended(m_lines);
    }
}
