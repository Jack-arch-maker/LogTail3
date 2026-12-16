#pragma once
#include <QMainWindow>
#include <memory>
#include "LogSource.h"
#include "RuleSet.h"

class LogView;
class FindBar;
class QAction;
class QMenu;
class QLabel;
class QLineEdit;
class QStackedWidget;
class WelcomeWidget;

/// Main GUI window; wires together the view, the current source, and the rules.
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

    /// Start tailing a file or an auto-loaded directory.
    void openPath(const QString& path);

protected:
    void closeEvent(QCloseEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private slots:
    void openFile();
    void openDirectory();
    void editRules();
    void openSettings();
    void importRules();
    void exportRules();
    void capture();
    void toggleAutoScroll(bool on);
    void togglePause(bool on);
    void closeSource();
    void clearDisplay();
    void showFindBar();
    void onFind(const QString& text, bool backwards, bool regex, bool caseSensitive);
    void onRulesChanged();
    void onStatsChanged(int total, int shown);
    void showAbout();

private:
    void buildUi();
    void buildMenus();
    void updateRecentMenu();
    void updateState();
    void loadRules();
    void saveRules();
    void loadSource(const QString& path);

    LogView* m_view = nullptr;
    FindBar* m_findBar = nullptr;
    QLabel* m_sourceLabel = nullptr;
    QLabel* m_statsLabel = nullptr;
    QLabel* m_stateLabel = nullptr;
    QMenu* m_recentMenu = nullptr;
    QLineEdit* m_quickFilter = nullptr;
    QAction* m_closeAct = nullptr;
    QStackedWidget* m_pages = nullptr;     ///< 0 = start screen, 1 = log page
    WelcomeWidget* m_welcome = nullptr;
    QAction* m_pauseAct = nullptr;
    QAction* m_autoScrollAct = nullptr;

    RuleSet m_rules;                       // declared before m_source: outlives it
    std::unique_ptr<LogSource> m_source;
    QString m_currentPath;
};
