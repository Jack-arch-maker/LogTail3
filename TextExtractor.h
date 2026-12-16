#pragma once
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <memory>

/**
 * STRATEGY PATTERN (behavioral) - turning a non-text file into readable lines.
 *
 * Plain-text logs are tailed byte-by-byte by FileLogSource. Every other kind
 * of file (PDF, Word, Excel, PowerPoint, OpenDocument, RTF, HTML, UTF-16 text,
 * zip archives, images, other binaries) is handled by DocumentLogSource, which
 * delegates the "how do I get text out of this format?" step to one of these
 * interchangeable strategies. Adding a new format means adding one subclass;
 * DocumentLogSource and the GUI do not change.
 */
class TextExtractor {
public:
    virtual ~TextExtractor() = default;

    /// Short human-readable name of the format, e.g. "PDF document".
    virtual QString formatName() const = 0;

    /**
     * Convert the complete file contents into display lines.
     * @param bytes  the whole file (already read and closed by the caller)
     * @param path   file path (used for type detection / messages only)
     * @param lines  receives the text, one entry per line
     * @param error  set when the data cannot be decoded (e.g. a half-written file)
     * @return false on failure
     */
    virtual bool extract(const QByteArray& bytes, const QString& path,
                         QStringList& lines, QString* error) const = 0;
};

/// PDF text via the Qt PDF module (only built when Qt PDF is available).
class PdfTextExtractor : public TextExtractor {
public:
    QString formatName() const override { return QStringLiteral("PDF document"); }
    bool extract(const QByteArray& bytes, const QString& path,
                 QStringList& lines, QString* error) const override;
};

/**
 * Zip-based files. Office Open XML (.docx/.xlsx/.pptx) and OpenDocument
 * (.odt/.ods/.odp) are unpacked and their XML text is extracted (paragraphs,
 * spreadsheet rows, slides). Any other zip shows a listing of its contents.
 */
class ZipDocumentExtractor : public TextExtractor {
public:
    QString formatName() const override { return QStringLiteral("Zip-based document"); }
    bool extract(const QByteArray& bytes, const QString& path,
                 QStringList& lines, QString* error) const override;
};

/// Rich Text Format: control words and groups are stripped, text kept.
class RtfTextExtractor : public TextExtractor {
public:
    QString formatName() const override { return QStringLiteral("RTF document"); }
    bool extract(const QByteArray& bytes, const QString& path,
                 QStringList& lines, QString* error) const override;
};

/// HTML: tags removed, visible text kept.
class HtmlTextExtractor : public TextExtractor {
public:
    QString formatName() const override { return QStringLiteral("HTML page"); }
    bool extract(const QByteArray& bytes, const QString& path,
                 QStringList& lines, QString* error) const override;
};

/// Text saved as UTF-16 (common for Windows tools such as PowerShell).
class Utf16TextExtractor : public TextExtractor {
public:
    QString formatName() const override { return QStringLiteral("UTF-16 text"); }
    bool extract(const QByteArray& bytes, const QString& path,
                 QStringList& lines, QString* error) const override;
};

/**
 * Fallback for any other binary file (images, executables, audio, old .doc,
 * ...): a short description of the file, then the readable text runs found
 * inside it (like the Unix "strings" tool).
 */
class BinaryTextExtractor : public TextExtractor {
public:
    QString formatName() const override { return QStringLiteral("Binary file"); }
    bool extract(const QByteArray& bytes, const QString& path,
                 QStringList& lines, QString* error) const override;

    static constexpr int kMinRun = 5;        ///< shortest text run worth showing
    static constexpr int kMaxLines = 20000;  ///< cap so huge binaries stay responsive
};

/**
 * FACTORY for extractors: inspects a file's name and first bytes and returns
 * the matching strategy, or nullptr when the file is plain text (which
 * FileLogSource tails directly).
 */
class TextExtractorFactory {
public:
    static std::unique_ptr<TextExtractor> forFile(const QString& path);
    /// Same decision from the file name and its first bytes (used by tests).
    static std::unique_ptr<TextExtractor> forHead(const QString& path, const QByteArray& head);
};
