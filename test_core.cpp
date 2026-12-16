#include <QtTest>
#include <QTemporaryDir>
#include <QRegularExpression>
#include "RuleSet.h"
#include "RegexRule.h"
#include "RuleSerializer.h"
#include "FileLogSource.h"
#include "DirectoryLogSource.h"
#include "LogSourceFactory.h"
#include "AppSettings.h"

/// Test observer: remembers what it was told (clears its lines on reset, like the view).
class Recorder : public LogObserver {
public:
    QStringList lines;
    int resets = 0;
    void onLinesAppended(const QStringList& l) override { lines += l; }
    void onSourceReset(const QString&) override { ++resets; lines.clear(); }
};

static void writeFile(const QString& path, const QByteArray& data,
                      QIODevice::OpenMode mode = QIODevice::WriteOnly,
                      const QDateTime& mtime = QDateTime()) {
    {
        QFile f(path);
        QVERIFY(f.open(mode));
        f.write(data);
    }                                   // closed + flushed here
    if (mtime.isValid()) {              // set the timestamp *after* the flush
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadWrite | QIODevice::ExistingOnly));
        QVERIFY(f.setFileTime(mtime, QFileDevice::FileModificationTime));
    }
}

class CoreTests : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("LogTailTest");
        QCoreApplication::setApplicationName("LogTailTest");
    }

    // ---------------- rules ----------------
    void highlightRule() {
        RuleSet set;
        set.add(std::make_unique<RegexRule>("ERROR", RegexRule::Action::Highlight, QColor("#ff0000")));
        LineResult hit = set.evaluate("an ERROR here");
        QVERIFY(hit.hasColor);
        QCOMPARE(hit.color, QColor("#ff0000"));
        QVERIFY(hit.visible());
        QVERIFY(!set.evaluate("all fine").hasColor);
    }
    void excludeRule() {
        RuleSet set;
        set.add(std::make_unique<RegexRule>("noise", RegexRule::Action::Exclude));
        QVERIFY(!set.evaluate("some noise").visible());
        QVERIFY(set.evaluate("signal").visible());
    }
    void includeRule() {
        RuleSet set;
        set.add(std::make_unique<RegexRule>("keep", RegexRule::Action::Include));
        QVERIFY(set.evaluate("please keep this").visible());
        QVERIFY(!set.evaluate("drop this").visible());
    }
    void excludeBeatsInclude() {
        RuleSet set;
        set.add(std::make_unique<RegexRule>("keep", RegexRule::Action::Include));
        set.add(std::make_unique<RegexRule>("secret", RegexRule::Action::Exclude));
        QVERIFY(!set.evaluate("keep secret").visible());
    }
    void lastHighlightWins() {
        RuleSet set;
        set.add(std::make_unique<RegexRule>("x", RegexRule::Action::Highlight, QColor("#111111")));
        set.add(std::make_unique<RegexRule>("x", RegexRule::Action::Highlight, QColor("#222222")));
        QCOMPARE(set.evaluate("x").color, QColor("#222222"));
    }
    void caseSensitivity() {
        RegexRule insensitive("error", RegexRule::Action::Exclude, Qt::yellow, false);
        RegexRule sensitive("error", RegexRule::Action::Exclude, Qt::yellow, true);
        LineResult a, b;
        insensitive.apply("ERROR", a);
        sensitive.apply("ERROR", b);
        QVERIFY(a.excluded);
        QVERIFY(!b.excluded);
    }
    void disabledRuleIgnored() {
        RuleSet set;
        auto rule = std::make_unique<RegexRule>("x", RegexRule::Action::Exclude);
        rule->setEnabled(false);
        set.add(std::move(rule));
        QVERIFY(set.evaluate("x").visible());
    }
    void invalidRegexRejected() {
        QVERIFY(!RegexRule("(", RegexRule::Action::Highlight).isValid());
        QVERIFY(!RegexRule("", RegexRule::Action::Highlight).isValid());
        // An invalid rule must never hide anything.
        RuleSet set;
        set.add(std::make_unique<RegexRule>("(", RegexRule::Action::Exclude));
        QVERIFY(set.evaluate("anything").visible());
    }
    void ruleSetEditing() {
        RuleSet set;
        set.add(std::make_unique<RegexRule>("a", RegexRule::Action::Include));
        set.add(std::make_unique<RegexRule>("b", RegexRule::Action::Include));
        set.add(std::make_unique<RegexRule>("c", RegexRule::Action::Include));
        set.move(0, 2);
        QVERIFY(set.descriptionAt(2).contains("a"));
        QVERIFY(set.descriptionAt(0).contains("b"));
        set.replaceAt(1, std::make_unique<RegexRule>("z", RegexRule::Action::Exclude));
        QVERIFY(set.descriptionAt(1).contains("z"));
        set.removeAt(0);
        QCOMPARE(set.size(), 2);
        QVERIFY(set.at(5) == nullptr);
    }
    void compositeNesting() {
        auto inner = std::make_unique<RuleSet>();
        inner->add(std::make_unique<RegexRule>("x", RegexRule::Action::Exclude));
        RuleSet outer;
        outer.add(std::move(inner));
        QVERIFY(!outer.evaluate("x").visible());
    }
    void jsonRoundTrip() {
        QTemporaryDir dir;
        RuleSet original;
        original.add(std::make_unique<RegexRule>("ERR|FATAL", RegexRule::Action::Highlight, QColor("#abcdef"), true));
        auto off = std::make_unique<RegexRule>("debug", RegexRule::Action::Exclude);
        off->setEnabled(false);
        original.add(std::move(off));

        const QString path = dir.filePath("sub/rules.json");   // also tests directory creation
        QString err;
        QVERIFY2(RuleSerializer::save(original, path, &err), qPrintable(err));

        RuleSet loaded;
        QVERIFY2(RuleSerializer::load(loaded, path, &err), qPrintable(err));
        QCOMPARE(loaded.size(), 2);
        QCOMPARE(loaded.descriptionAt(0), original.descriptionAt(0));
        QVERIFY(loaded.at(0)->isEnabled());
        QVERIFY(!loaded.at(1)->isEnabled());
        auto* rx = dynamic_cast<RegexRule*>(loaded.at(0));
        QVERIFY(rx);
        QCOMPARE(rx->color(), QColor("#abcdef"));
        QVERIFY(rx->caseSensitive());
    }
    void badRulesFileLeavesRulesUntouched() {
        QTemporaryDir dir;
        writeFile(dir.filePath("bad.json"), "{ this is not json");
        RuleSet set;
        set.add(std::make_unique<RegexRule>("keep me", RegexRule::Action::Include));
        QString err;
        QVERIFY(!RuleSerializer::load(set, dir.filePath("bad.json"), &err));
        QVERIFY(!err.isEmpty());
        QCOMPARE(set.size(), 1);
        QVERIFY(!RuleSerializer::load(set, dir.filePath("missing.json"), &err));
    }

    // ---------------- file tailing ----------------
    void tailsAppendedLines() {
        QTemporaryDir dir;
        const QString p = dir.filePath("a.log");
        writeFile(p, "a\nb\n");
        FileLogSource src(p);
        Recorder rec;
        src.attach(&rec);

        src.poll();
        QCOMPARE(rec.lines, QStringList({"a", "b"}));

        writeFile(p, "c\nd", QIODevice::Append);          // 'd' has no newline yet
        src.poll();
        QCOMPARE(rec.lines, QStringList({"a", "b", "c"}));

        writeFile(p, "\n", QIODevice::Append);
        src.poll();
        QCOMPARE(rec.lines, QStringList({"a", "b", "c", "d"}));

        src.poll();                                        // nothing new: no duplicates
        QCOMPARE(rec.lines.size(), 4);
    }
    void stripsCarriageReturns() {
        QTemporaryDir dir;
        writeFile(dir.filePath("w.log"), "one\r\ntwo\r\n");
        FileLogSource src(dir.filePath("w.log"));
        Recorder rec;
        src.attach(&rec);
        src.poll();
        QCOMPARE(rec.lines, QStringList({"one", "two"}));
    }
    void utf8SplitAcrossPolls() {
        QTemporaryDir dir;
        const QString p = dir.filePath("u.log");
        const QByteArray cafe = QStringLiteral("caf\u00e9").toUtf8();   // 'é' = 2 bytes
        writeFile(p, cafe.left(cafe.size() - 1));          // cut in the middle of 'é'
        FileLogSource src(p);
        Recorder rec;
        src.attach(&rec);
        src.poll();
        QVERIFY(rec.lines.isEmpty());
        writeFile(p, cafe.right(1) + "\n", QIODevice::Append);
        src.poll();
        QCOMPARE(rec.lines, QStringList({QStringLiteral("caf\u00e9")}));
    }
    void truncationResets() {
        QTemporaryDir dir;
        const QString p = dir.filePath("t.log");
        writeFile(p, "first line\nsecond line\n");
        FileLogSource src(p);
        Recorder rec;
        src.attach(&rec);
        src.poll();
        QCOMPARE(rec.lines.size(), 2);

        writeFile(p, "x\n");                               // truncate + rewrite (shorter)
        src.poll();
        QCOMPARE(rec.resets, 1);
        QCOMPARE(rec.lines, QStringList({"x"}));
    }
    void doesNotLockFile() {
        QTemporaryDir dir;
        const QString p = dir.filePath("l.log");
        writeFile(p, "x\n");
        FileLogSource src(p);
        src.poll();
        // After a poll the file must be writable/removable (no handle held open).
        QVERIFY(QFile::remove(p));
    }
    void missingFileReportsErrorOnce() {
        FileLogSource src("/definitely/not/here.log");
        QSignalSpy spy(&src, &LogSource::errorOccurred);
        src.poll();
        src.poll();
        QCOMPARE(spy.count(), 1);
    }
    void initialTailSkipsPartialLine() {
        QTemporaryDir dir;
        const QString p = dir.filePath("big.log");
        QByteArray data;
        for (int i = 0; i < 100; ++i) data += "line " + QByteArray::number(i) + "\n";
        writeFile(p, data);

        FileLogSource src(p, 50);                          // only the last ~50 bytes
        Recorder rec;
        src.attach(&rec);
        src.poll();
        QVERIFY(!rec.lines.isEmpty());
        QVERIFY(rec.lines.size() < 100);
        QCOMPARE(rec.lines.last(), QString("line 99"));
        const QRegularExpression whole("^line \\d+$");
        for (const QString& l : rec.lines) QVERIFY2(whole.match(l).hasMatch(), qPrintable(l));

        writeFile(p, "line 100\n", QIODevice::Append);     // later polls continue normally
        src.poll();
        QCOMPARE(rec.lines.last(), QString("line 100"));
    }

    // ---------------- rotation / replacement / slicing ----------------
    void replacedLargerFileIsDetected() {
        // The case a size check alone misses: same name, new content, already
        // bigger than the old read position by the next poll.
        QTemporaryDir dir;
        const QString p = dir.filePath("r.log");
        writeFile(p, "old1\nold2\n");
        FileLogSource src(p);
        Recorder rec;
        src.attach(&rec);
        src.poll();
        QCOMPARE(rec.lines, QStringList({"old1", "old2"}));

        QByteArray fresh;
        for (int i = 0; i < 20; ++i) fresh += "brand new content " + QByteArray::number(i) + "\n";
        QVERIFY(fresh.size() > 10);
        writeFile(p, fresh);                               // truncate + rewrite, now larger
        src.poll();
        QCOMPARE(rec.resets, 1);
        QCOMPARE(rec.lines.size(), 20);
        QCOMPARE(rec.lines.first(), QString("brand new content 0"));
    }
    void deletedAndRecreatedFileIsDetected() {
        QTemporaryDir dir;
        const QString p = dir.filePath("d.log");
        writeFile(p, "aaa\nbbb\n");
        FileLogSource src(p);
        Recorder rec;
        src.attach(&rec);
        QSignalSpy errors(&src, &LogSource::errorOccurred);
        src.poll();

        QVERIFY(QFile::remove(p));
        src.poll();
        src.poll();
        QCOMPARE(errors.count(), 1);                       // reported once while missing

        writeFile(p, "zzz zzz zzz\nyyy yyy yyy\nxxx xxx xxx\n");   // longer, different
        src.poll();
        QCOMPARE(rec.resets, 1);
        QCOMPARE(rec.lines, QStringList({"zzz zzz zzz", "yyy yyy yyy", "xxx xxx xxx"}));
    }
    void normalAppendsNeverTriggerReset() {
        QTemporaryDir dir;
        const QString p = dir.filePath("n.log");
        writeFile(p, "short\n");                           // fingerprint is < kHeadBytes at first
        FileLogSource src(p);
        Recorder rec;
        src.attach(&rec);
        src.poll();
        for (int round = 0; round < 5; ++round) {
            QByteArray more;
            for (int i = 0; i < 20; ++i) more += "line " + QByteArray::number(round * 20 + i) + " padding padding\n";
            writeFile(p, more, QIODevice::Append);
            src.poll();
        }
        QCOMPARE(rec.resets, 0);
        QCOMPARE(rec.lines.size(), 101);
    }
    void largeBacklogIsReadInSlices() {
        QTemporaryDir dir;
        const QString p = dir.filePath("big.log");
        QStringList expected;
        QByteArray data;
        for (int i = 0; i < 2000; ++i) {
            const QString line = QString("entry %1 caf\u00e9").arg(i);   // multi-byte chars straddle slices
            expected << line;
            data += line.toUtf8() + "\n";
        }
        writeFile(p, data);

        FileLogSource src(p);
        src.setMaxBytesPerPoll(1000);                      // force many slices
        Recorder rec;
        src.attach(&rec);
        src.poll();
        QVERIFY2(rec.lines.size() < 2000, "first poll must not read the whole backlog");

        QTRY_COMPARE_WITH_TIMEOUT(rec.lines.size(), 2000, 5000);   // drained via the event loop
        QCOMPARE(rec.lines, expected);                     // nothing lost, reordered, or garbled
    }
    void slicingAndInitialTailCombine() {
        QTemporaryDir dir;
        const QString p = dir.filePath("c.log");
        QByteArray data;
        for (int i = 0; i < 500; ++i) data += "row " + QByteArray::number(i) + "\n";
        writeFile(p, data);

        FileLogSource src(p, 1500);                        // tail ~1.5 KB ...
        src.setMaxBytesPerPoll(200);                       // ... in 200-byte slices
        Recorder rec;
        src.attach(&rec);
        src.poll();
        QTRY_COMPARE_WITH_TIMEOUT(rec.lines.last(), QString("row 499"), 5000);
        const QRegularExpression whole("^row \\d+$");
        for (const QString& l : rec.lines) QVERIFY2(whole.match(l).hasMatch(), qPrintable(l));
        QVERIFY(rec.lines.size() < 500);
    }
    void pausedSourceDoesNotDrainBacklog() {
        QTemporaryDir dir;
        const QString p = dir.filePath("pb.log");
        QByteArray data;
        for (int i = 0; i < 500; ++i) data += "row " + QByteArray::number(i) + "\n";
        writeFile(p, data);
        FileLogSource src(p);
        src.setMaxBytesPerPoll(300);
        Recorder rec;
        src.attach(&rec);
        src.start(10000);                                  // timer far away; slices come from the queue
        src.pause();
        const int atPause = rec.lines.size();
        QTest::qWait(200);
        QCOMPARE(rec.lines.size(), atPause);               // paused: backlog frozen
        src.resume();
        QTRY_COMPARE_WITH_TIMEOUT(rec.lines.size(), 500, 5000);
        src.stop();
    }

    // ---------------- pause / resume ----------------
    void pauseResumeCatchesUp() {
        QTemporaryDir dir;
        const QString p = dir.filePath("p.log");
        writeFile(p, "1\n");
        FileLogSource src(p);
        Recorder rec;
        src.attach(&rec);
        src.start(20);
        QCOMPARE(rec.lines.size(), 1);

        src.pause();
        QVERIFY(src.isPaused());
        writeFile(p, "2\n", QIODevice::Append);
        QTest::qWait(100);
        QCOMPARE(rec.lines.size(), 1);                     // nothing while paused

        src.resume();                                      // catches up immediately
        QCOMPARE(rec.lines, QStringList({"1", "2"}));

        writeFile(p, "3\n", QIODevice::Append);
        QTRY_COMPARE_WITH_TIMEOUT(rec.lines.size(), 3, 2000);   // timer is polling again
        src.stop();
    }
    void detachStopsNotifications() {
        QTemporaryDir dir;
        writeFile(dir.filePath("d.log"), "a\n");
        FileLogSource src(dir.filePath("d.log"));
        Recorder rec;
        src.attach(&rec);
        src.detach(&rec);
        src.poll();
        QVERIFY(rec.lines.isEmpty());
    }

    // ---------------- directory auto-load ----------------
    void directorySwitchesToNewestFile() {
        QTemporaryDir dir;
        const QDateTime now = QDateTime::currentDateTime();
        writeFile(dir.filePath("a.log"), "a1\n", QIODevice::WriteOnly, now.addSecs(-30));

        DirectoryLogSource src(dir.path(), "*.log");
        Recorder rec;
        src.attach(&rec);
        src.poll();
        QCOMPARE(rec.lines, QStringList({"a1"}));
        QVERIFY(src.displayName().endsWith("a.log"));

        writeFile(dir.filePath("b.log"), "b1\n", QIODevice::WriteOnly, now);
        src.poll();                                        // newer file appears -> switch
        QCOMPARE(rec.lines, QStringList({"b1"}));          // view was reset
        QVERIFY(src.displayName().endsWith("b.log"));

        writeFile(dir.filePath("b.log"), "b2\n", QIODevice::Append, now);
        src.poll();
        QCOMPARE(rec.lines, QStringList({"b1", "b2"}));
    }
    void directoryHonoursNameFilter() {
        QTemporaryDir dir;
        const QDateTime now = QDateTime::currentDateTime();
        writeFile(dir.filePath("app.log"), "log\n", QIODevice::WriteOnly, now.addSecs(-30));
        writeFile(dir.filePath("notes.txt"), "txt\n", QIODevice::WriteOnly, now);

        DirectoryLogSource src(dir.path(), "*.log");
        Recorder rec;
        src.attach(&rec);
        src.poll();
        QCOMPARE(rec.lines, QStringList({"log"}));         // newer notes.txt ignored
    }
    void directoryIgnoresTimestampTie() {
        QTemporaryDir dir;
        const QDateTime t = QDateTime::currentDateTime().addSecs(-5);
        writeFile(dir.filePath("a.log"), "a\n", QIODevice::WriteOnly, t);
        DirectoryLogSource src(dir.path(), "*.log");
        src.poll();
        const QString first = src.displayName();
        writeFile(dir.filePath("b.log"), "b\n", QIODevice::WriteOnly, t);   // same mtime
        src.poll();
        QCOMPARE(src.displayName(), first);                // no flip-flop
    }
    void directoryHandlesMissingDir() {
        DirectoryLogSource src("/no/such/dir");
        QSignalSpy spy(&src, &LogSource::errorOccurred);
        src.poll();
        src.poll();
        QCOMPARE(spy.count(), 1);
    }
    void directoryFirstFileTailsLaterFilesReadFully() {
        QTemporaryDir dir;
        const QDateTime now = QDateTime::currentDateTime();
        QByteArray big;
        for (int i = 0; i < 200; ++i) big += "old " + QByteArray::number(i) + "\n";
        writeFile(dir.filePath("a.log"), big, QIODevice::WriteOnly, now.addSecs(-30));

        DirectoryLogSource src(dir.path(), "*.log", 100);  // tail only ~100 bytes of first file
        Recorder rec;
        src.attach(&rec);
        src.poll();
        QVERIFY(rec.lines.size() < 200);

        QByteArray fresh;
        for (int i = 0; i < 50; ++i) fresh += "new " + QByteArray::number(i) + "\n";
        writeFile(dir.filePath("b.log"), fresh, QIODevice::WriteOnly, now);
        src.poll();
        QCOMPARE(rec.lines.size(), 50);                    // new file read from the start
        QCOMPARE(rec.lines.first(), QString("new 0"));
    }
    void directoryForwardsInnerErrors() {
        QTemporaryDir dir;
        writeFile(dir.filePath("a.log"), "a\n");
        DirectoryLogSource src(dir.path(), "*.log");
        QSignalSpy spy(&src, &LogSource::errorOccurred);
        src.poll();
        QCOMPARE(spy.count(), 0);
    }

    // ---------------- factory & settings ----------------
    void factoryPicksConcreteType() {
        QTemporaryDir dir;
        writeFile(dir.filePath("f.log"), "x\n");
        auto forFile = LogSourceFactory::create(dir.filePath("f.log"));
        auto forDir = LogSourceFactory::create(dir.path());
        QVERIFY(dynamic_cast<FileLogSource*>(forFile.get()));
        QVERIFY(dynamic_cast<DirectoryLogSource*>(forDir.get()));
    }
    void settingsIsSingletonAndPersists() {
        QVERIFY(&AppSettings::instance() == &AppSettings::instance());
        AppSettings& s = AppSettings::instance();
        s.setPollIntervalMs(250);
        QCOMPARE(s.pollIntervalMs(), 250);
        s.setPollIntervalMs(1);                            // out of range -> clamped on read
        QCOMPARE(s.pollIntervalMs(), 50);
        s.setPollIntervalMs(AppSettings::kDefaultPollMs);

        s.clearRecentPaths();
        for (int i = 0; i < 12; ++i) s.addRecentPath(QString("/p%1").arg(i));
        s.addRecentPath("/p5");                            // re-adding moves it to the front
        QCOMPARE(s.recentPaths().size(), 8);
        QCOMPARE(s.recentPaths().first(), QString("/p5"));
        s.clearRecentPaths();
        QVERIFY(s.recentPaths().isEmpty());

        s.setNameFilter("   ");
        QCOMPARE(s.nameFilter(), QString("*"));
        s.setNameFilter("*");
    }
};

QTEST_GUILESS_MAIN(CoreTests)
#include "test_core.moc"
