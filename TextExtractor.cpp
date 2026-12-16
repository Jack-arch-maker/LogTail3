#include "TextExtractor.h"
#include <QBuffer>
#include <QCollator>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QLocale>
#include <QMimeDatabase>
#include <QRegularExpression>
#include <QStringDecoder>
#include <QTextDocumentFragment>
#include <QXmlStreamReader>
#include <QtCore/private/qzipreader_p.h>
#ifdef LOGTAIL_HAVE_PDF
#include <QPdfDocument>
#include <QPdfSelection>
#endif
#include <algorithm>

namespace {

/// Split text into lines on any line-break style, trimming trailing blanks.
QStringList splitLines(const QString& text) {
    static const QRegularExpression br(QStringLiteral("\\r\\n|\\r|\\n|\\x{2028}|\\x{2029}"));
    QStringList out = text.split(br);
    for (QString& l : out) {
        while (!l.isEmpty() && l.back().isSpace()) l.chop(1);
    }
    while (!out.isEmpty() && out.back().isEmpty()) out.removeLast();
    return out;
}

QString humanSize(qint64 n) { return QLocale().formattedDataSize(n); }

/// Entries such as "ppt/slides/slide10.xml" sorted by their number, not as text.
QStringList naturalSorted(QStringList names) {
    QCollator c;
    c.setNumericMode(true);
    std::sort(names.begin(), names.end(), [&](const QString& a, const QString& b) { return c.compare(a, b) < 0; });
    return names;
}

// ---------------- Office Open XML (.docx / .pptx) ----------------

/// Text of a WordprocessingML / DrawingML part: one line per paragraph.
QStringList paragraphsFromXml(const QByteArray& xml, const QString& paraTag, const QString& textTag) {
    QStringList lines;
    QString current;
    QXmlStreamReader r(xml);
    while (!r.atEnd()) {
        r.readNext();
        const QStringView n = r.name();
        if (r.isStartElement()) {
            if (n == textTag) current += r.readElementText(QXmlStreamReader::IncludeChildElements);
            else if (n == QLatin1String("tab")) current += QLatin1Char('\t');
            else if (n == QLatin1String("br") || n == QLatin1String("cr")) { lines << current; current.clear(); }
        } else if (r.isEndElement() && n == paraTag) {
            lines << current;
            current.clear();
        }
    }
    if (!current.isEmpty()) lines << current;
    return lines;
}

// ---------------- Excel (.xlsx) ----------------

QStringList sharedStrings(QZipReader& zip) {
    QStringList strings;
    QXmlStreamReader r(zip.fileData(QStringLiteral("xl/sharedStrings.xml")));
    QString cur;
    bool inSi = false;
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement() && r.name() == QLatin1String("si")) { inSi = true; cur.clear(); }
        else if (r.isStartElement() && inSi && r.name() == QLatin1String("t")) cur += r.readElementText();
        else if (r.isEndElement() && r.name() == QLatin1String("si")) { inSi = false; strings << cur; }
    }
    return strings;
}

QStringList sheetNames(QZipReader& zip) {
    QStringList names;
    QXmlStreamReader r(zip.fileData(QStringLiteral("xl/workbook.xml")));
    while (!r.atEnd()) {
        r.readNext();
        if (r.isStartElement() && r.name() == QLatin1String("sheet"))
            names << r.attributes().value(QLatin1String("name")).toString();
    }
    return names;
}

/// One line per spreadsheet row, cells separated by tabs.
QStringList rowsFromSheet(const QByteArray& xml, const QStringList& shared) {
    QStringList lines;
    QStringList cells;
    QString type, value;
    QXmlStreamReader r(xml);
    while (!r.atEnd()) {
        r.readNext();
        const QStringView n = r.name();
        if (r.isStartElement()) {
            if (n == QLatin1String("row")) cells.clear();
            else if (n == QLatin1String("c")) { type = r.attributes().value(QLatin1String("t")).toString(); value.clear(); }
            else if (n == QLatin1String("v")) value = r.readElementText();
            else if (n == QLatin1String("t")) value += r.readElementText();   // inline strings
        } else if (r.isEndElement()) {
            if (n == QLatin1String("c")) {
                if (type == QLatin1String("s")) {
                    const int i = value.toInt();
                    value = (i >= 0 && i < shared.size()) ? shared[i] : QString();
                } else if (type == QLatin1String("b")) {
                    value = value == QLatin1String("1") ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
                }
                cells << value;
            } else if (n == QLatin1String("row")) {
                while (!cells.isEmpty() && cells.back().isEmpty()) cells.removeLast();
                lines << cells.join(QLatin1Char('\t'));
            }
        }
    }
    return lines;
}

// ---------------- OpenDocument (.odt / .ods / .odp) ----------------

QStringList openDocumentText(const QByteArray& xml) {
    QStringList lines, cells;
    QString para;
    int cellDepth = 0;
    QXmlStreamReader r(xml);
    auto finishPara = [&]() {
        if (cellDepth > 0) {
            if (!para.isEmpty()) cells << para;   // collected into the cell
        } else {
            lines << para;
        }
        para.clear();
    };
    while (!r.atEnd()) {
        r.readNext();
        const QStringView n = r.name();
        const QStringView ns = r.prefix();
        if (r.isStartElement()) {
            if (ns == QLatin1String("table") && n == QLatin1String("table"))
                lines << QStringLiteral("--- %1 ---").arg(r.attributes().value(QLatin1String("table:name")).toString());
            else if (n == QLatin1String("table-row")) cells.clear();
            else if (n == QLatin1String("table-cell")) { ++cellDepth; cells << QString(); }
            else if (ns == QLatin1String("draw") && n == QLatin1String("page"))
                lines << QStringLiteral("--- %1 ---").arg(r.attributes().value(QLatin1String("draw:name")).toString());
            else if (n == QLatin1String("s")) para += QLatin1Char(' ');
            else if (n == QLatin1String("tab")) para += QLatin1Char('\t');
            else if (n == QLatin1String("line-break")) { lines << para; para.clear(); }
        } else if (r.isCharacters() && !r.isWhitespace()) {
            para += r.text();
        } else if (r.isCharacters()) {
            if (!para.isEmpty()) para += r.text();
        } else if (r.isEndElement()) {
            if (ns == QLatin1String("text") && (n == QLatin1String("p") || n == QLatin1String("h"))) finishPara();
            else if (n == QLatin1String("table-cell")) {
                --cellDepth;
                // merge the paragraphs pushed for this cell into one value
                QStringList parts;
                while (!cells.isEmpty() && !cells.back().isNull()) parts.prepend(cells.takeLast());
                if (!cells.isEmpty()) cells.back() = parts.join(QLatin1Char(' '));
            } else if (n == QLatin1String("table-row")) {
                while (!cells.isEmpty() && cells.back().isEmpty()) cells.removeLast();
                if (!cells.isEmpty()) lines << cells.join(QLatin1Char('\t'));
            }
        }
    }
    return lines;
}

}  // namespace

// =====================================================================
#ifdef LOGTAIL_HAVE_PDF
bool PdfTextExtractor::extract(const QByteArray& bytes, const QString&, QStringList& lines,
                               QString* error) const {
    QByteArray copy = bytes;            // QBuffer needs a non-const array
    QBuffer buffer(&copy);
    buffer.open(QIODevice::ReadOnly);
    QPdfDocument doc;
    doc.load(&buffer);
    if (doc.status() != QPdfDocument::Status::Ready) {
        if (error) *error = QObject::tr("Could not read the PDF (it may be incomplete or password-protected)");
        return false;
    }
    for (int page = 0; page < doc.pageCount(); ++page) {
        if (doc.pageCount() > 1)
            lines << QStringLiteral("--- Page %1 of %2 ---").arg(page + 1).arg(doc.pageCount());
        lines << splitLines(doc.getAllText(page).text());
    }
    return true;
}
#else
bool PdfTextExtractor::extract(const QByteArray& bytes, const QString& path, QStringList& lines,
                               QString* error) const {
    return BinaryTextExtractor().extract(bytes, path, lines, error);   // no Qt PDF: best effort
}
#endif

// =====================================================================
bool ZipDocumentExtractor::extract(const QByteArray& bytes, const QString& path, QStringList& lines,
                                   QString* error) const {
    QByteArray copy = bytes;
    QBuffer buffer(&copy);
    buffer.open(QIODevice::ReadOnly);
    QZipReader zip(&buffer);
    if (zip.status() != QZipReader::NoError || !zip.isReadable()) {
        if (error) *error = QObject::tr("Could not read the zip data (the file may be incomplete)");
        return false;
    }
    QStringList names;
    for (const QZipReader::FileInfo& fi : zip.fileInfoList()) names << fi.filePath;

    // Word
    if (names.contains(QStringLiteral("word/document.xml"))) {
        lines << paragraphsFromXml(zip.fileData(QStringLiteral("word/document.xml")),
                                   QStringLiteral("p"), QStringLiteral("t"));
        return true;
    }
    // Excel
    if (names.contains(QStringLiteral("xl/workbook.xml"))) {
        const QStringList shared = sharedStrings(zip);
        const QStringList titles = sheetNames(zip);
        QStringList sheets;
        for (const QString& n : names)
            if (n.startsWith(QLatin1String("xl/worksheets/sheet")) && n.endsWith(QLatin1String(".xml"))) sheets << n;
        sheets = naturalSorted(sheets);
        for (int i = 0; i < sheets.size(); ++i) {
            lines << QStringLiteral("--- %1 ---").arg(i < titles.size() ? titles[i] : QStringLiteral("Sheet %1").arg(i + 1));
            lines << rowsFromSheet(zip.fileData(sheets[i]), shared);
        }
        return true;
    }
    // PowerPoint
    if (names.contains(QStringLiteral("ppt/presentation.xml"))) {
        QStringList slides;
        for (const QString& n : names)
            if (n.startsWith(QLatin1String("ppt/slides/slide")) && n.endsWith(QLatin1String(".xml"))) slides << n;
        slides = naturalSorted(slides);
        for (int i = 0; i < slides.size(); ++i) {
            lines << QStringLiteral("--- Slide %1 of %2 ---").arg(i + 1).arg(slides.size());
            lines << paragraphsFromXml(zip.fileData(slides[i]), QStringLiteral("p"), QStringLiteral("t"));
        }
        return true;
    }
    // OpenDocument (LibreOffice / OpenOffice)
    if (names.contains(QStringLiteral("content.xml")) && names.contains(QStringLiteral("mimetype"))) {
        lines << openDocumentText(zip.fileData(QStringLiteral("content.xml")));
        return true;
    }
    // Any other zip archive: list what is inside.
    lines << QObject::tr("Zip archive %1 - %2 entries:").arg(QFileInfo(path).fileName()).arg(names.size());
    for (const QZipReader::FileInfo& fi : zip.fileInfoList())
        lines << (fi.isDir ? QStringLiteral("  [folder] %1").arg(fi.filePath)
                           : QStringLiteral("  %1  (%2)").arg(fi.filePath, humanSize(fi.size)));
    return true;
}

// =====================================================================
bool RtfTextExtractor::extract(const QByteArray& bytes, const QString&, QStringList& lines,
                               QString*) const {
    // Groups whose content is not visible text.
    static const QStringList skipped = {"fonttbl", "colortbl", "stylesheet", "info", "pict",
                                        "header", "footer", "listtable", "listoverridetable",
                                        "rsidtbl", "generator", "themedata", "datastore", "latentstyles"};
    QString out;
    QList<bool> skipStack{false};
    int ucSkip = 1;          // characters to skip after \uN
    int pendingSkip = 0;
    QStringDecoder cp1252("windows-1252");
    for (qsizetype i = 0; i < bytes.size(); ++i) {
        const char c = bytes[i];
        const bool skipping = skipStack.back();
        if (c == '{') { skipStack << skipping; continue; }
        if (c == '}') { if (skipStack.size() > 1) skipStack.removeLast(); continue; }
        if (c == '\\') {
            if (i + 1 >= bytes.size()) break;
            const char n = bytes[i + 1];
            if (n == '\\' || n == '{' || n == '}') { if (!skipping) out += QLatin1Char(n); ++i; continue; }
            if (n == '*') { skipStack.back() = true; ++i; continue; }
            if (n == '\'') {                     // \'hh = one byte in the ANSI code page
                const QByteArray hex = bytes.mid(i + 2, 2);
                i += 3;
                if (pendingSkip > 0) { --pendingSkip; continue; }
                if (!skipping) out += cp1252.decode(QByteArray(1, char(hex.toInt(nullptr, 16))));
                continue;
            }
            if (n == '~') { if (!skipping) out += QChar(0xA0); ++i; continue; }
            // control word: letters, optional signed number, optional single space
            qsizetype j = i + 1;
            while (j < bytes.size() && std::isalpha(static_cast<unsigned char>(bytes[j]))) ++j;
            const QString word = QString::fromLatin1(bytes.mid(i + 1, j - i - 1));
            qsizetype k = j;
            if (k < bytes.size() && (bytes[k] == '-' || std::isdigit(static_cast<unsigned char>(bytes[k])))) {
                ++k;
                while (k < bytes.size() && std::isdigit(static_cast<unsigned char>(bytes[k]))) ++k;
            }
            const int param = bytes.mid(j, k - j).toInt();
            if (k < bytes.size() && bytes[k] == ' ') ++k;
            i = k - 1;
            if (skipped.contains(word)) { skipStack.back() = true; continue; }
            if (skipping) continue;
            if (word == QLatin1String("par") || word == QLatin1String("line") || word == QLatin1String("row")) out += QLatin1Char('\n');
            else if (word == QLatin1String("tab") || word == QLatin1String("cell")) out += QLatin1Char('\t');
            else if (word == QLatin1String("uc")) ucSkip = param;
            else if (word == QLatin1String("u")) { out += QChar(char16_t(param < 0 ? param + 65536 : param)); pendingSkip = ucSkip; }
            continue;
        }
        if (c == '\r' || c == '\n') continue;
        if (pendingSkip > 0) { --pendingSkip; continue; }
        if (!skipping) out += QLatin1Char(c);
    }
    lines << splitLines(out);
    return true;
}

// =====================================================================
bool HtmlTextExtractor::extract(const QByteArray& bytes, const QString&, QStringList& lines,
                                QString*) const {
    QString html = QString::fromUtf8(bytes);
    // Drop script/style blocks; their content is never visible.
    static const QRegularExpression hidden(QStringLiteral("<(script|style)[^>]*>.*?</\\1>"),
                                           QRegularExpression::CaseInsensitiveOption |
                                           QRegularExpression::DotMatchesEverythingOption);
    html.remove(hidden);
    lines << splitLines(QTextDocumentFragment::fromHtml(html).toPlainText());
    return true;
}

// =====================================================================
bool Utf16TextExtractor::extract(const QByteArray& bytes, const QString&, QStringList& lines,
                                 QString*) const {
    const bool bigEndian = bytes.startsWith("\xFE\xFF");
    QStringDecoder dec(bigEndian ? QStringConverter::Utf16BE : QStringConverter::Utf16LE);
    lines << splitLines(dec.decode(bytes));
    return true;
}

// =====================================================================
bool BinaryTextExtractor::extract(const QByteArray& bytes, const QString& path, QStringList& lines,
                                  QString*) const {
    const QMimeType mime = QMimeDatabase().mimeTypeForFileNameAndData(path, bytes.left(4096));
    lines << QObject::tr("[%1 - %2, %3]").arg(QFileInfo(path).fileName(), mime.comment(), humanSize(bytes.size()));

    // Images: report what the picture is; there is no text to show.
    QByteArray copy = bytes;
    QBuffer buf(&copy);
    buf.open(QIODevice::ReadOnly);
    QImageReader img(&buf);
    if (img.canRead()) {
        const QSize s = img.size();
        lines << QObject::tr("This is an image (%1, %2 x %3 pixels). Images contain no text to show.")
                     .arg(QString::fromLatin1(img.format()).toUpper()).arg(s.width()).arg(s.height());
        return true;
    }

    // Everything else: show the readable text runs inside the file.
    lines << QObject::tr("Binary file - showing the readable text found inside it:");
    const int before = lines.size();
    QByteArray run;
    auto flush = [&]() {
        if (run.size() >= kMinRun && lines.size() < kMaxLines) lines << QString::fromUtf8(run).trimmed();
        run.clear();
    };
    for (char ch : bytes) {
        const unsigned char u = static_cast<unsigned char>(ch);
        if (u == '\t' || (u >= 0x20 && u < 0x7F) || u >= 0xC2) run += ch;
        else flush();
        if (lines.size() >= kMaxLines) break;
    }
    flush();
    if (lines.size() == before) lines << QObject::tr("(no readable text found)");
    if (lines.size() >= kMaxLines) lines << QObject::tr("... (stopped after %1 lines)").arg(kMaxLines);
    return true;
}

// =====================================================================
std::unique_ptr<TextExtractor> TextExtractorFactory::forFile(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return nullptr;   // FileLogSource reports the error
    return forHead(path, f.read(4096));
}

std::unique_ptr<TextExtractor> TextExtractorFactory::forHead(const QString& path, const QByteArray& head) {
    const QString ext = QFileInfo(path).suffix().toLower();
    static const QStringList zipDocs = {"docx", "docm", "xlsx", "xlsm", "pptx", "pptm",
                                        "odt", "ods", "odp", "zip", "jar", "epub"};
    static const QStringList htmlExt = {"html", "htm", "xhtml"};

    if (head.startsWith("%PDF-") || (ext == QLatin1String("pdf") && !head.isEmpty()))
        return std::make_unique<PdfTextExtractor>();
    if (head.startsWith("PK\x03\x04") || (zipDocs.contains(ext) && head.startsWith("PK")))
        return std::make_unique<ZipDocumentExtractor>();
    if (head.startsWith("{\\rtf"))
        return std::make_unique<RtfTextExtractor>();
    if (head.startsWith("\xFF\xFE") || head.startsWith("\xFE\xFF"))
        return std::make_unique<Utf16TextExtractor>();
    const QByteArray start = head.left(512).trimmed().toLower();
    if (htmlExt.contains(ext) || start.startsWith("<!doctype html") || start.startsWith("<html"))
        return std::make_unique<HtmlTextExtractor>();
    if (head.contains('\0'))
        return std::make_unique<BinaryTextExtractor>();
    return nullptr;   // plain text: tail it directly
}
