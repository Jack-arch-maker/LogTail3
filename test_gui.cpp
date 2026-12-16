// GUI integration tests: drive the real MainWindow and dialogs.
#include <QtTest>
#include <QTemporaryDir>
#include <QApplication>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QSettings>
#include <QScrollBar>
#include "MainWindow.h"
#include "LogView.h"
#include "CaptureWindow.h"
#include "RuleEditorDialog.h"
#include "SettingsDialog.h"
#include "RuleSet.h"
#include "RegexRule.h"
#include "AppSettings.h"
#include "TextExtractor.h"
#include <QImage>
#include <QtCore/private/qzipwriter_p.h>
#ifdef LOGTAIL_HAVE_PDF
#include <QPdfWriter>
#include <QPainter>
#endif

/// Write a zip file with the given (name, content) entries.
static void writeZip(const QString& path, const QList<QPair<QString, QByteArray>>& entries) {
    QZipWriter zip(path);
    for (const auto& e : entries) zip.addFile(e.first, e.second);
    zip.close();
}

/// Run the extractor the factory picks for @p path and return the joined text.
static QString extracted(const QString& path, QString* format = nullptr) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QStringLiteral("<cannot open>");
    const QByteArray bytes = f.readAll();
    auto ex = TextExtractorFactory::forHead(path, bytes.left(4096));
    if (!ex) return QStringLiteral("<plain text>");
    if (format) *format = ex->formatName();
    QStringList lines;
    QString err;
    if (!ex->extract(bytes, path, lines, &err)) return QStringLiteral("<error: %1>").arg(err);
    return lines.join('\n');
}

static void append(const QString& path, const QByteArray& data) {
    QFile f(path);
    QVERIFY(f.open(QIODevice::Append));
    f.write(data);
}

static QPushButton* button(QWidget* w, const QString& text) {
    for (auto* b : w->findChildren<QPushButton*>())
        if (b->text() == text) return b;
    return nullptr;
}

static QList<CaptureWindow*> captureWindows() {
    QList<CaptureWindow*> out;
    for (QWidget* w : QApplication::topLevelWidgets())
        if (auto* c = qobject_cast<CaptureWindow*>(w)) if (c->isVisible()) out << c;
    return out;
}

class GuiTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QSettings().clear();
        AppSettings::instance().setPollIntervalMs(50);
        QFile::remove(AppSettings::instance().rulesFilePath());
    }

    void tailsFileAndAutoScrolls() {
        QTemporaryDir dir;
        const QString p = dir.filePath("a.log");
        append(p, "first\nsecond\n");
        MainWindow w;
        w.show();
        w.openPath(p);
        auto* view = w.findChild<LogView*>();
        QVERIFY(view);
        QTRY_COMPARE(view->totalLines(), 2);
        QByteArray more;
        for (int i = 0; i < 200; ++i) more += "line " + QByteArray::number(i) + "\n";
        append(p, more);
        QTRY_COMPARE(view->totalLines(), 202);
        QTRY_COMPARE(view->verticalScrollBar()->value(), view->verticalScrollBar()->maximum());
        QVERIFY(w.windowTitle().contains("a.log"));
    }

    void autoLoadSwitchesToNewestFile() {
        QTemporaryDir dir;
        append(dir.filePath("old.log"), "old\n");
        MainWindow w;
        w.show();
        w.openPath(dir.path());
        auto* view = w.findChild<LogView*>();
        QTRY_VERIFY(w.windowTitle().contains("old.log"));
        QTest::qWait(1100);                      // make the new file's mtime strictly newer
        append(dir.filePath("new.log"), "fresh 1\nfresh 2\n");
        QTRY_VERIFY(w.windowTitle().contains("new.log"));
        QTRY_COMPARE(view->totalLines(), 2);
        QVERIFY(view->toPlainText().contains("fresh 2"));
    }

    void quickFilterHidesLines() {
        QTemporaryDir dir;
        const QString p = dir.filePath("q.log");
        append(p, "INFO a\nERROR b\nINFO c\nERROR d\n");
        MainWindow w;
        w.show();
        w.openPath(p);
        auto* view = w.findChild<LogView*>();
        QTRY_COMPARE(view->totalLines(), 4);
        auto* qf = w.findChild<QLineEdit*>("quickFilter");
        QVERIFY(qf);
        qf->setText("ERROR");
        QCOMPARE(view->shownLines(), 2);
        qf->setText("(unclosed");                // invalid: previous filter kept
        QCOMPARE(view->shownLines(), 2);
        qf->clear();
        QCOMPARE(view->shownLines(), 4);
    }

    void ruleEditorAddsAndRemovesRules() {
        RuleSet rules;
        RuleEditorDialog dlg(rules);
        int changes = 0;
        connect(&dlg, &RuleEditorDialog::rulesChanged, [&] { ++changes; });
        auto* pattern = dlg.findChild<QLineEdit*>();
        auto* add = button(&dlg, "Add as New");
        QVERIFY(pattern && add);
        pattern->setText("(bad");
        QVERIFY(!add->isEnabled());              // invalid regex can't be added
        pattern->setText("DEBUG");
        dlg.findChild<QComboBox*>()->setCurrentIndex(2);   // exclude
        QVERIFY(add->isEnabled());
        add->click();
        QCOMPARE(rules.size(), 1);
        QVERIFY(rules.evaluate("DEBUG x").excluded);
        auto* list = dlg.findChild<QListWidget*>();
        list->setCurrentRow(0);
        button(&dlg, "Remove")->click();
        QCOMPARE(rules.size(), 0);
        QCOMPARE(changes, 2);
    }

    void captureSelectionPopsOutWindow() {
        QTemporaryDir dir;
        const QString p = dir.filePath("c.log");
        append(p, "one\ntwo\nthree\n");
        MainWindow w;
        w.show();
        w.openPath(p);
        auto* view = w.findChild<LogView*>();
        QTRY_COMPARE(view->totalLines(), 3);
        QTextCursor c(view->document());
        c.movePosition(QTextCursor::NextBlock);
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        view->setTextCursor(c);                  // select "two"
        QVERIFY(QMetaObject::invokeMethod(&w, "capture"));
        auto caps = captureWindows();
        QCOMPARE(caps.size(), 1);
        QCOMPARE(caps.first()->findChild<QPlainTextEdit*>()->toPlainText(), QString("two"));
        // The capture is a snapshot: new log lines don't change it.
        append(p, "four\n");
        QTRY_COMPARE(view->totalLines(), 4);
        QCOMPARE(caps.first()->findChild<QPlainTextEdit*>()->toPlainText(), QString("two"));
        caps.first()->close();
    }

    void pauseStopsUpdatesAndResumeCatchesUp() {
        QTemporaryDir dir;
        const QString p = dir.filePath("p.log");
        append(p, "a\n");
        MainWindow w;
        w.show();
        w.openPath(p);
        auto* view = w.findChild<LogView*>();
        QTRY_COMPARE(view->totalLines(), 1);
        QVERIFY(QMetaObject::invokeMethod(&w, "togglePause", Q_ARG(bool, true)));
        append(p, "b\nc\n");
        QTest::qWait(300);
        QCOMPARE(view->totalLines(), 1);
        QVERIFY(QMetaObject::invokeMethod(&w, "togglePause", Q_ARG(bool, false)));
        QTRY_COMPARE(view->totalLines(), 3);
    }

#ifdef LOGTAIL_HAVE_PDF
    // A PDF must show its readable text, not raw "%PDF-1.x" bytes.
    void pdfShowsTextNotRawBytes() {
        QTemporaryDir dir;
        const QString p = dir.filePath("report.pdf");
        {
            QPdfWriter pdf(p);
            QPainter painter(&pdf);
            painter.setFont(QFont("Arial", 12));
            painter.drawText(QPointF(200, 400), "ERROR disk full on node-7");
            pdf.newPage();
            painter.drawText(QPointF(200, 400), "Second page text");
        }
        MainWindow w;
        w.show();
        w.openPath(p);
        auto* view = w.findChild<LogView*>();
        QTRY_VERIFY(view->toPlainText().contains("disk full"));
        QVERIFY(view->toPlainText().contains("Second page text"));
        QVERIFY(view->toPlainText().contains("--- Page 2 of 2 ---"));
        QVERIFY(!view->toPlainText().contains("%PDF"));
    }
#endif

    // Every common non-text format shows readable content instead of raw bytes.
    void otherFileTypesShowReadableText() {
        QTemporaryDir dir;
        const QString docx = dir.filePath("letter.docx");
        writeZip(docx, {{"[Content_Types].xml", "<Types/>"},
                        {"word/document.xml",
                         "<w:document xmlns:w=\"w\"><w:body><w:p><w:r><w:t>Hello from Word</w:t></w:r></w:p>"
                         "<w:p><w:r><w:t>Second</w:t></w:r><w:r><w:tab/><w:t>para</w:t></w:r></w:p></w:body></w:document>"}});
        QString t = extracted(docx);
        QVERIFY2(t.contains("Hello from Word") && t.contains("Second\tpara"), qPrintable(t));

        const QString xlsx = dir.filePath("data.xlsx");
        writeZip(xlsx, {{"xl/workbook.xml", "<workbook><sheets><sheet name=\"Budget\"/></sheets></workbook>"},
                        {"xl/sharedStrings.xml", "<sst><si><t>Item</t></si><si><t>Cost</t></si><si><t>Rent</t></si></sst>"},
                        {"xl/worksheets/sheet1.xml",
                         "<worksheet><sheetData><row><c t=\"s\"><v>0</v></c><c t=\"s\"><v>1</v></c></row>"
                         "<row><c t=\"s\"><v>2</v></c><c><v>1200</v></c></row></sheetData></worksheet>"}});
        t = extracted(xlsx);
        QVERIFY2(t.contains("--- Budget ---") && t.contains("Item\tCost") && t.contains("Rent\t1200"), qPrintable(t));

        const QString pptx = dir.filePath("talk.pptx");
        writeZip(pptx, {{"ppt/presentation.xml", "<p/>"},
                        {"ppt/slides/slide1.xml", "<p:sld xmlns:a=\"a\" xmlns:p=\"p\"><a:p><a:r><a:t>Title slide</a:t></a:r></a:p></p:sld>"},
                        {"ppt/slides/slide2.xml", "<p:sld xmlns:a=\"a\" xmlns:p=\"p\"><a:p><a:r><a:t>Results</a:t></a:r></a:p></p:sld>"}});
        t = extracted(pptx);
        QVERIFY2(t.contains("--- Slide 2 of 2 ---") && t.contains("Results"), qPrintable(t));

        const QString odt = dir.filePath("notes.odt");
        writeZip(odt, {{"mimetype", "application/vnd.oasis.opendocument.text"},
                       {"content.xml", "<office:document-content xmlns:office=\"o\" xmlns:text=\"t\"><office:body><office:text>"
                                       "<text:p>Open<text:s/>Document text</text:p></office:text></office:body></office:document-content>"}});
        t = extracted(odt);
        QVERIFY2(t.contains("Open Document text"), qPrintable(t));

        const QString zip = dir.filePath("bundle.zip");
        writeZip(zip, {{"logs/app.log", "x"}, {"readme.txt", "y"}});
        t = extracted(zip);
        QVERIFY2(t.contains("2 entries") && t.contains("logs/app.log"), qPrintable(t));

        const QString rtf = dir.filePath("memo.rtf");
        append(rtf, "{\\rtf1\\ansi{\\fonttbl{\\f0 Arial;}}\\f0 Hello \\b RTF\\b0\\par Caf\\'e9 line\\par}");
        t = extracted(rtf);
        QVERIFY2(t.contains("Hello RTF") && t.contains(QString::fromUtf8("Café line")) && !t.contains("fonttbl") && !t.contains("Arial"), qPrintable(t));

        const QString html = dir.filePath("page.html");
        append(html, "<html><head><style>p{color:red}</style></head><body><h1>Status</h1><p>All <b>good</b></p></body></html>");
        t = extracted(html);
        QVERIFY2(t.contains("Status") && t.contains("All good") && !t.contains("<p>") && !t.contains("color"), qPrintable(t));

        const QString u16 = dir.filePath("ps.log");
        {
            QFile f(u16);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("\xFF\xFE");
            const QString s = "PowerShell line 1\r\nline 2\r\n";
            f.write(reinterpret_cast<const char*>(s.utf16()), s.size() * 2);
        }
        t = extracted(u16);
        QVERIFY2(t.contains("PowerShell line 1") && t.contains("line 2"), qPrintable(t));

        const QString png = dir.filePath("pic.png");
        QImage(40, 30, QImage::Format_RGB32).save(png);
        t = extracted(png);
        QVERIFY2(t.contains("image") && t.contains("40 x 30"), qPrintable(t));

        const QString bin = dir.filePath("tool.bin");
        append(bin, QByteArray("\x00\x01\x02MZ\x00secret message inside\x00\x7F\x03", 30));
        t = extracted(bin);
        QVERIFY2(t.contains("secret message inside"), qPrintable(t));

        const QString log = dir.filePath("plain.log");
        append(log, "just text\n");
        QCOMPARE(extracted(log), QString("<plain text>"));

        // End to end: the main window shows the Word text, not "PK..." bytes.
        MainWindow w;
        w.show();
        w.openPath(docx);
        auto* view = w.findChild<LogView*>();
        QTRY_VERIFY(view->toPlainText().contains("Hello from Word"));
        QVERIFY(!view->toPlainText().contains("PK"));
    }

    void settingsDialogPersists() {
        SettingsDialog dlg;
        auto* filter = dlg.findChild<QLineEdit*>();
        filter->setText("*.log");
        dlg.accept();
        QCOMPARE(AppSettings::instance().nameFilter(), QString("*.log"));
        AppSettings::instance().setNameFilter("*");
    }
};

QTEST_MAIN(GuiTests)
#include "test_gui.moc"
