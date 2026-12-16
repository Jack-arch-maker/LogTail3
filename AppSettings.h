#pragma once
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QByteArray>

/**
 * SINGLETON PATTERN (creational).
 * One global, lazily-created access point for all persisted user preferences
 * (poll interval, line cap, name filter, recent files, window geometry, ...).
 * Having exactly one instance guarantees every component sees the same values
 * and that only one QSettings object writes to the config store.
 */
class AppSettings {
public:
    static AppSettings& instance();
    AppSettings(const AppSettings&) = delete;
    AppSettings& operator=(const AppSettings&) = delete;

    int  pollIntervalMs() const;            void setPollIntervalMs(int ms);
    int  maxLines() const;                  void setMaxLines(int n);
    /// How much of a big file to load initially (0 = whole file).
    int  initialTailKb() const;             void setInitialTailKb(int kb);
    /// Auto-Load name filter, e.g. "*.log *.txt".
    QString nameFilter() const;             void setNameFilter(const QString& f);
    bool autoScroll() const;                void setAutoScroll(bool on);
    QByteArray windowGeometry() const;      void setWindowGeometry(const QByteArray& g);
    QStringList recentPaths() const;
    void addRecentPath(const QString& path);
    void clearRecentPaths();
    QString lastBrowseDir() const;          void setLastBrowseDir(const QString& d);
    /// Where the user's regex rules are auto-saved.
    QString rulesFilePath() const;

    static constexpr int kDefaultPollMs = 500;
    static constexpr int kDefaultMaxLines = 100000;
    static constexpr int kDefaultTailKb = 1024;

private:
    AppSettings();
    QSettings m_settings;
};
