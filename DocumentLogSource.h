#pragma once
#include "LogSource.h"
#include "TextExtractor.h"
#include <QDateTime>
#include <QStringList>
#include <memory>

/**
 * Shows the readable content of a non-text file (PDF, Word, Excel,
 * PowerPoint, OpenDocument, RTF, HTML, UTF-16 text, zip, image, other
 * binary) instead of its raw bytes.
 *
 * The format-specific work is delegated to a TextExtractor strategy chosen by
 * TextExtractorFactory. Like FileLogSource, the file keeps being watched: each
 * poll compares size and modification time, and when the file changes it is
 * re-read. If the new text simply continues the old text only the new lines
 * are appended; otherwise observers get onSourceReset() and the full text.
 *
 * The file is read into memory and closed immediately, so the program that
 * writes it is never locked out.
 */
class DocumentLogSource : public LogSource {
    Q_OBJECT
public:
    DocumentLogSource(const QString& path, std::unique_ptr<TextExtractor> extractor,
                      QObject* parent = nullptr);

    QString displayName() const override { return m_path; }
    QString path() const { return m_path; }
    QString formatName() const { return m_extractor->formatName(); }
    void poll() override;

private:
    QString m_path;
    std::unique_ptr<TextExtractor> m_extractor;
    QStringList m_lines;          ///< text currently shown
    qint64 m_size = -1;           ///< size at last load
    QDateTime m_modified;         ///< modification time at last load
    bool m_loaded = false;
    bool m_errorReported = false;
};
