#pragma once
#include "LogSource.h"
#include <QByteArray>
#include <QDateTime>

class QFile;

/**
 * Tails a single file. Each poll opens the file read-only, reads only the
 * bytes added since the last poll, and closes it again, so the writer is
 * never locked out. Raw bytes are buffered (not QString) so a multi-byte
 * UTF-8 character split across two polls is decoded correctly.
 *
 * Replacement detection: the file is treated as "new" (observers get
 * onSourceReset and reading restarts at 0) when it shrinks, when its first
 * bytes no longer match what we saw before, or when its creation time changes.
 * This catches log rotation and delete-and-recreate even if the new file is
 * already larger than our old read position.
 *
 * Responsiveness: at most maxBytesPerPoll() bytes are read per slice; any
 * backlog is drained by further slices queued on the event loop, so a huge
 * burst cannot freeze the GUI.
 */
class FileLogSource : public LogSource {
    Q_OBJECT
public:
    /// @param initialTailBytes if > 0 and the file is bigger, only the last
    ///        that-many bytes are loaded on the first poll (0 = whole file).
    explicit FileLogSource(const QString& path, qint64 initialTailBytes = 0,
                           QObject* parent = nullptr);

    QString displayName() const override { return m_path; }
    QString path() const { return m_path; }
    void poll() override;

    qint64 maxBytesPerPoll() const { return m_maxPerPoll; }
    void setMaxBytesPerPoll(qint64 n) { m_maxPerPoll = n > 0 ? n : kDefaultMaxPerPoll; }

    static constexpr qint64 kDefaultMaxPerPoll = 8 * 1024 * 1024;
    static constexpr int kHeadBytes = 256;     ///< size of the start-of-file fingerprint

private:
    bool identityChanged(QFile& f, const QDateTime& birth, qint64 size) const;
    void resetState();
    void processChunk(QByteArray data);

    QString m_path;
    qint64 m_offset = 0;          ///< bytes already consumed
    qint64 m_initialTail;
    qint64 m_maxPerPoll = kDefaultMaxPerPoll;
    bool m_firstPoll = true;
    bool m_skipToNewline = false; ///< discard the cut-off first line of a tail load
    bool m_errorReported = false;
    QByteArray m_partial;         ///< trailing bytes without a newline yet
    QByteArray m_head;            ///< fingerprint: first bytes of the file
    QDateTime m_birth;            ///< creation time, when the filesystem provides it
};
