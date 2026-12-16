#include "FileLogSource.h"
#include <QFile>
#include <QFileInfo>
#include <QTimer>
#include <algorithm>

FileLogSource::FileLogSource(const QString& path, qint64 initialTailBytes, QObject* parent)
    : LogSource(parent), m_path(path), m_initialTail(initialTailBytes) {}

void FileLogSource::resetState() {
    m_offset = 0;
    m_partial.clear();
    m_head.clear();
    m_skipToNewline = false;
}

bool FileLogSource::identityChanged(QFile& f, const QDateTime& birth, qint64 size) const {
    if (size < m_offset) return true;                                   // shrank / truncated
    if (m_birth.isValid() && birth.isValid() && birth != m_birth) return true;  // recreated
    if (!m_head.isEmpty()) {                                            // different content at the start
        f.seek(0);
        if (f.read(m_head.size()) != m_head) return true;
    }
    return false;
}

void FileLogSource::poll() {
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly)) {      // read-only: does not lock the writer
        if (!m_errorReported) {
            m_errorReported = true;
            emit errorOccurred(tr("Cannot open %1: %2").arg(m_path, f.errorString()));
        }
        return;                              // keep state; if it comes back we compare identity
    }
    m_errorReported = false;

    const QDateTime birth = QFileInfo(m_path).birthTime();
    const qint64 size = f.size();

    if (m_firstPoll) {
        m_firstPoll = false;
        m_birth = birth;
        if (m_initialTail > 0 && size > m_initialTail) {
            m_offset = size - m_initialTail;
            m_skipToNewline = true;          // we start mid-line; drop that fragment
        }
    } else if (identityChanged(f, birth, size)) {
        resetState();                        // rotated, replaced, or truncated
        m_birth = birth;
        notifyReset(displayName());
    }
    if (size == m_offset) return;            // nothing new

    // Read one slice only; the rest is drained by a follow-up slice below.
    f.seek(m_offset);
    QByteArray data = f.read(std::min(size - m_offset, m_maxPerPoll));
    m_offset += data.size();

    // Fingerprint of the file start (bytes we know about), used to spot replacement.
    if (m_head.size() < kHeadBytes) {
        f.seek(0);
        m_head = f.read(std::min<qint64>(kHeadBytes, m_offset));
    }
    f.close();

    processChunk(std::move(data));

    if (m_offset < size) {                   // backlog: continue after the event loop breathes
        QTimer::singleShot(0, this, [this] { if (!isPaused()) poll(); });
    }
}

void FileLogSource::processChunk(QByteArray data) {
    if (m_skipToNewline) {
        const int nl = data.indexOf('\n');
        if (nl < 0) return;                  // still inside the cut-off line
        data.remove(0, nl + 1);
        m_skipToNewline = false;
    }

    data.prepend(m_partial);
    const int lastNl = data.lastIndexOf('\n');
    if (lastNl < 0) {                        // no complete line yet
        m_partial = data;
        return;
    }
    // A final line with no newline waits here until its newline arrives, so we
    // never show half-written lines.
    m_partial = data.mid(lastNl + 1);

    QStringList lines = QString::fromUtf8(data.left(lastNl)).split('\n');
    for (QString& l : lines)
        if (l.endsWith('\r')) l.chop(1);
    notifyAppended(lines);
}
