#include "MainWindow.h"
#include "LogView.h"
#include "FindBar.h"
#include "TextSearch.h"
#include "CaptureWindow.h"
#include "RuleEditorDialog.h"
#include "SettingsDialog.h"
#include "LogSourceFactory.h"
#include "RuleSerializer.h"
#include "RegexRule.h"
#include "AppSettings.h"

#include <QAction>
#include <QMenuBar>
#include <QMenu>
#include <QToolBar>
#include <QStatusBar>
#include <QLabel>
#include <QVBoxLayout>
#include <QFileDialog>
#include <QMessageBox>
#include <QCloseEvent>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QFileInfo>
#include <QFile>
#include <QStyle>
#include <QUrl>
#include <QScrollBar>
#include <QLineEdit>
#include <QWidgetAction>
#include <QStackedWidget>
#include <QFrame>
#include "WelcomeWidget.h"
#include "Theme.h"

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("LogTail");
    resize(1000, 650);
    setAcceptDrops(true);

    loadRules();
    buildUi();
    buildMenus();

    const QByteArray geometry = AppSettings::instance().windowGeometry();
    if (!geometry.isEmpty()) restoreGeometry(geometry);
    updateState();
}

// ---------------------------------------------------------------- UI building
void MainWindow::buildUi() {
    // Two pages: the start screen, and the log page (log view inside a card).
    m_pages = new QStackedWidget(this);
    m_welcome = new WelcomeWidget(m_pages);
    connect(m_welcome, &WelcomeWidget::openRequested, this, &MainWindow::openPath);

    auto* logPage = new QWidget(m_pages);
    logPage->setObjectName("logPage");
    logPage->setAttribute(Qt::WA_StyledBackground);
    auto* pageLayout = new QVBoxLayout(logPage);
    pageLayout->setContentsMargins(16, 14, 16, 12);

    auto* card = new QFrame(logPage);
    card->setObjectName("card");
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(4);

    m_view = new LogView(card);
    m_view->setRuleSet(&m_rules);
    m_view->setMaxLines(AppSettings::instance().maxLines());
    m_findBar = new FindBar(card);
    layout->addWidget(m_view, 1);
    layout->addWidget(m_findBar);
    pageLayout->addWidget(card);

    m_pages->addWidget(m_welcome);
    m_pages->addWidget(logPage);
    setCentralWidget(m_pages);

    m_sourceLabel = new QLabel(tr("No log open"), this);
    m_statsLabel = new QLabel(this);
    m_stateLabel = new QLabel(this);
    m_stateLabel->setObjectName("statePill");
    statusBar()->setSizeGripEnabled(false);
    statusBar()->addWidget(m_sourceLabel, 1);
    statusBar()->addPermanentWidget(m_statsLabel);
    statusBar()->addPermanentWidget(m_stateLabel);

    connect(m_view, &LogView::statsChanged, this, &MainWindow::onStatsChanged);
    connect(m_view, &LogView::captureRequested, this, &MainWindow::capture);
    connect(m_view, &LogView::sourceNameChanged, this, [this](const QString& name) {
        setWindowTitle(QFileInfo(name).fileName() + " - LogTail");
        m_sourceLabel->setText(name);
    });
    connect(m_findBar, &FindBar::findRequested, this, &MainWindow::onFind);
    connect(m_findBar, &FindBar::closeRequested, this, [this] {
        m_findBar->hide();
        m_view->setFocus();
    });
    onStatsChanged(0, 0);
}

void MainWindow::buildMenus() {
    auto make = [this](const QString& text, auto slot,
                       const QKeySequence& key = QKeySequence(),
                       QStyle::StandardPixmap icon = QStyle::SP_CustomBase) {
        auto* a = new QAction(text, this);
        Q_UNUSED(icon);   // flat, text-only design: no legacy stock icons
        if (!key.isEmpty()) a->setShortcut(key);
        connect(a, &QAction::triggered, this, slot);
        return a;
    };

    QAction* openFileAct = make(tr("Open &File..."), &MainWindow::openFile,
                                QKeySequence::Open, QStyle::SP_FileIcon);
    QAction* openDirAct = make(tr("Open &Directory (Auto-Load)..."), &MainWindow::openDirectory,
                               QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O), QStyle::SP_DirOpenIcon);
    QAction* importAct = make(tr("&Import Rules..."), &MainWindow::importRules);
    QAction* exportAct = make(tr("E&xport Rules..."), &MainWindow::exportRules);
    m_closeAct = make(tr("&Close Log"), &MainWindow::closeSource, QKeySequence::Close);
    QAction* exitAct = make(tr("E&xit"), &QWidget::close, QKeySequence::Quit);

    QAction* rulesAct = make(tr("Edit &Rules..."), &MainWindow::editRules,
                             QKeySequence(Qt::CTRL | Qt::Key_R), QStyle::SP_FileDialogDetailedView);
    QAction* settingsAct = make(tr("&Settings..."), &MainWindow::openSettings,
                                QKeySequence::Preferences);
    QAction* captureAct = make(tr("&Capture to New Window"), &MainWindow::capture,
                               QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C), QStyle::SP_FileDialogNewFolder);
    QAction* findAct = make(tr("&Find..."), &MainWindow::showFindBar, QKeySequence::Find);
    QAction* clearAct = make(tr("C&lear Display"), &MainWindow::clearDisplay,
                             QKeySequence(Qt::CTRL | Qt::Key_L), QStyle::SP_DialogResetButton);
    QAction* aboutAct = make(tr("&About"), &MainWindow::showAbout);

    m_pauseAct = new QAction(tr("&Pause"), this);
    m_pauseAct->setCheckable(true);
    m_pauseAct->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_P));
    connect(m_pauseAct, &QAction::toggled, this, &MainWindow::togglePause);

    m_autoScrollAct = new QAction(tr("Auto-&scroll"), this);
    m_autoScrollAct->setCheckable(true);
    m_autoScrollAct->setChecked(AppSettings::instance().autoScroll());
    connect(m_autoScrollAct, &QAction::toggled, this, &MainWindow::toggleAutoScroll);
    m_view->setAutoScroll(m_autoScrollAct->isChecked());

    QMenu* file = menuBar()->addMenu(tr("&File"));
    file->addAction(openFileAct);
    file->addAction(openDirAct);
    m_recentMenu = file->addMenu(tr("Open &Recent"));
    file->addAction(m_closeAct);
    file->addSeparator();
    file->addAction(importAct);
    file->addAction(exportAct);
    file->addSeparator();
    file->addAction(exitAct);

    QMenu* view = menuBar()->addMenu(tr("&View"));
    view->addAction(m_pauseAct);
    view->addAction(m_autoScrollAct);
    view->addAction(findAct);
    view->addAction(clearAct);

    QMenu* tools = menuBar()->addMenu(tr("&Tools"));
    tools->addAction(rulesAct);
    tools->addAction(captureAct);
    tools->addSeparator();
    tools->addAction(settingsAct);

    menuBar()->addMenu(tr("&Help"))->addAction(aboutAct);

    // Short labels for the toolbar; menus keep the full text.
    openFileAct->setIconText(tr("Open File"));
    openFileAct->setIconText(tr("Open File"));
    openDirAct->setIconText(tr("Auto-Load Folder"));
    rulesAct->setIconText(tr("Rules"));
    captureAct->setIconText(tr("Capture"));
    clearAct->setIconText(tr("Clear"));
    openFileAct->setToolTip(tr("Select a log file to tail (Ctrl+O)"));
    openDirAct->setToolTip(tr("Follow the newest file in a directory (Ctrl+Shift+O)"));
    rulesAct->setToolTip(tr("Edit highlight / filter regular expressions (Ctrl+R)"));
    captureAct->setToolTip(tr("Pop the selection (or all visible lines) out into a new window (Ctrl+Shift+C)"));

    QToolBar* tb = addToolBar(tr("Main"));
    tb->setObjectName("mainToolBar");
    tb->setToolButtonStyle(Qt::ToolButtonTextOnly);
    tb->setMovable(false);
    tb->setFloatable(false);
    tb->setContextMenuPolicy(Qt::PreventContextMenu);
    auto* brand = new QLabel(tb);
    brand->setPixmap(Theme::logo(26));
    brand->setContentsMargins(0, 0, 6, 0);
    tb->addWidget(brand);
    tb->addAction(openFileAct);
    if (QWidget* w = tb->widgetForAction(openFileAct)) w->setObjectName("primaryTool");
    tb->addAction(openDirAct);
    tb->addSeparator();
    tb->addAction(m_pauseAct);
    tb->addAction(m_autoScrollAct);
    tb->addSeparator();
    tb->addAction(rulesAct);
    tb->addAction(captureAct);
    tb->addAction(clearAct);
    auto* spacer = new QWidget(tb);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    tb->addWidget(spacer);

    // Quick filter: type a regex to temporarily show only matching lines.
    m_quickFilter = new QLineEdit(tb);
    m_quickFilter->setObjectName("quickFilter");
    m_quickFilter->setPlaceholderText(tr("Quick filter (regex)..."));
    m_quickFilter->setClearButtonEnabled(true);
    m_quickFilter->setMinimumWidth(240);
    m_quickFilter->setMaximumWidth(360);
    m_quickFilter->setToolTip(tr("Show only lines matching this regular expression "
                                 "(applied on top of the rule list)"));
    tb->addWidget(m_quickFilter);
    connect(m_quickFilter, &QLineEdit::textChanged, this, [this](const QString& text) {
        const bool ok = m_view->setQuickFilter(text);
        m_quickFilter->setStyleSheet(ok ? QString()
                                        : "QLineEdit { background: #ffd6d6; color: #000; }");
        m_quickFilter->setToolTip(ok ? tr("Show only lines matching this regular expression")
                                     : tr("Invalid regular expression"));
    });
    QAction* focusFilter = new QAction(tr("&Quick Filter"), this);
    focusFilter->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_K));
    connect(focusFilter, &QAction::triggered, this, [this] {
        m_quickFilter->setFocus();
        m_quickFilter->selectAll();
    });
    view->addAction(focusFilter);

    updateRecentMenu();
}

void MainWindow::updateRecentMenu() {
    m_recentMenu->clear();
    const QStringList recent = AppSettings::instance().recentPaths();
    for (const QString& p : recent) {
        QAction* a = m_recentMenu->addAction(p);
        connect(a, &QAction::triggered, this, [this, p] { openPath(p); });
    }
    if (!recent.isEmpty()) {
        m_recentMenu->addSeparator();
        QAction* clear = m_recentMenu->addAction(tr("Clear List"));
        connect(clear, &QAction::triggered, this, [this] {
            AppSettings::instance().clearRecentPaths();
            updateRecentMenu();
        });
    }
    m_recentMenu->setEnabled(!recent.isEmpty());
}

void MainWindow::updateState() {
    QString state = tr("No log");
    QString key = "none";
    if (m_source) {
        const bool paused = m_source->isPaused();
        state = paused ? tr("Paused") : tr("\u25CF Live");
        key = paused ? "paused" : "tailing";
    }
    m_stateLabel->setText(state);
    m_stateLabel->setProperty("state", key);
    m_stateLabel->style()->unpolish(m_stateLabel);    // re-evaluate [state=...] style rules
    m_stateLabel->style()->polish(m_stateLabel);
    m_pauseAct->setEnabled(m_source != nullptr);
    m_pauseAct->setText(m_source && m_source->isPaused() ? tr("Resume") : tr("Pause"));
    m_closeAct->setEnabled(m_source != nullptr);
    m_statsLabel->setVisible(m_source != nullptr);
}

// ---------------------------------------------------------------- source handling
void MainWindow::openFile() {
    AppSettings& cfg = AppSettings::instance();
    const QString p = QFileDialog::getOpenFileName(this, tr("Select log file"), cfg.lastBrowseDir());
    if (p.isEmpty()) return;
    cfg.setLastBrowseDir(QFileInfo(p).absolutePath());
    openPath(p);
}

void MainWindow::openDirectory() {
    AppSettings& cfg = AppSettings::instance();
    const QString p = QFileDialog::getExistingDirectory(this, tr("Select log directory"),
                                                        cfg.lastBrowseDir());
    if (p.isEmpty()) return;
    cfg.setLastBrowseDir(p);
    openPath(p);
}

void MainWindow::openPath(const QString& path) { loadSource(path); }

void MainWindow::loadSource(const QString& path) {
    AppSettings& cfg = AppSettings::instance();

    m_source.reset();                          // stop and destroy the old source
    m_pauseAct->setChecked(false);
    m_view->setMaxLines(cfg.maxLines());
    m_view->onSourceReset(path);

    m_source = LogSourceFactory::create(path); // Factory decides file vs. directory
    connect(m_source.get(), &LogSource::errorOccurred, this,
            [this](const QString& msg) { statusBar()->showMessage(msg, 10000); });
    m_source->attach(m_view);                  // Observer registration
    m_currentPath = path;
    m_source->start(cfg.pollIntervalMs());
    m_pages->setCurrentIndex(1);               // show the log page

    cfg.addRecentPath(path);
    updateRecentMenu();
    updateState();
}

void MainWindow::closeSource() {
    m_source.reset();
    m_currentPath.clear();
    m_pauseAct->setChecked(false);
    m_view->clearAll();
    m_findBar->hide();
    m_welcome->refreshRecent();
    m_pages->setCurrentIndex(0);               // back to the start screen
    setWindowTitle("LogTail");
    m_sourceLabel->setText(tr("No log open"));
    updateState();
}

void MainWindow::togglePause(bool on) {
    if (!m_source) return;
    if (on) m_source->pause(); else m_source->resume();
    updateState();
}

void MainWindow::toggleAutoScroll(bool on) {
    m_view->setAutoScroll(on);
    if (on) m_view->verticalScrollBar()->setValue(m_view->verticalScrollBar()->maximum());
}

void MainWindow::clearDisplay() { m_view->clearAll(); }

// ---------------------------------------------------------------- rules
void MainWindow::loadRules() {
    const QString path = AppSettings::instance().rulesFilePath();
    if (QFile::exists(path) && RuleSerializer::load(m_rules, path)) return;

    // First run: seed a couple of useful rules.
    m_rules.add(std::make_unique<RegexRule>("\\b(ERROR|FATAL|SEVERE|Exception)\\b",
                                            RegexRule::Action::Highlight, QColor("#F8D3CD"), true));
    m_rules.add(std::make_unique<RegexRule>("\\b(WARN|WARNING)\\b",
                                            RegexRule::Action::Highlight, QColor("#FBE7C2"), true));
}

void MainWindow::saveRules() {
    QString err;
    if (!RuleSerializer::save(m_rules, AppSettings::instance().rulesFilePath(), &err))
        statusBar()->showMessage(tr("Could not save rules: %1").arg(err), 8000);
}

void MainWindow::editRules() {
    RuleEditorDialog dlg(m_rules, this);
    connect(&dlg, &RuleEditorDialog::rulesChanged, this, &MainWindow::onRulesChanged);
    dlg.exec();
}

void MainWindow::onRulesChanged() {
    saveRules();
    m_view->refresh();                         // re-apply rules to stored lines
}

void MainWindow::importRules() {
    const QString p = QFileDialog::getOpenFileName(this, tr("Import rules"), QString(),
                                                   tr("Rule files (*.json);;All files (*)"));
    if (p.isEmpty()) return;
    QString err;
    if (!RuleSerializer::load(m_rules, p, &err)) {
        QMessageBox::warning(this, tr("Import failed"), err);
        return;
    }
    onRulesChanged();
}

void MainWindow::exportRules() {
    const QString p = QFileDialog::getSaveFileName(this, tr("Export rules"), "rules.json",
                                                   tr("Rule files (*.json)"));
    if (p.isEmpty()) return;
    QString err;
    if (!RuleSerializer::save(m_rules, p, &err))
        QMessageBox::warning(this, tr("Export failed"), err);
}

void MainWindow::openSettings() {
    SettingsDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted && !m_currentPath.isEmpty())
        loadSource(m_currentPath);             // apply interval / filter / tail size
    else
        m_view->setMaxLines(AppSettings::instance().maxLines());
}

// ---------------------------------------------------------------- capture / find
void MainWindow::capture() {
    const QString text = m_view->capturedText();
    if (text.isEmpty()) {
        statusBar()->showMessage(tr("Nothing to capture"), 3000);
        return;
    }
    auto* w = new CaptureWindow(text, m_source ? m_source->displayName() : QString(), this);
    w->show();
}

void MainWindow::showFindBar() {
    m_findBar->show();
    m_findBar->focusInput();
}

void MainWindow::onFind(const QString& text, bool backwards, bool regex, bool cs) {
    const bool found = TextSearch::find(m_view, text, backwards, regex, cs);
    m_findBar->setNotFound(!found && !text.isEmpty());
    if (found && m_autoScrollAct->isChecked()) {
        m_autoScrollAct->setChecked(false);    // don't let new lines yank the view away
        statusBar()->showMessage(tr("Auto-scroll turned off while searching"), 4000);
    }
}

void MainWindow::onStatsChanged(int total, int shown) {
    m_statsLabel->setText(tr("%1 lines (%2 shown)").arg(total).arg(shown));
}

void MainWindow::showAbout() {
    QMessageBox::about(this, tr("About LogTail"),
        tr("<b>LogTail</b> - a smart log viewer<br><br>"
           "Tail log files live, auto-load the newest file in a folder, highlight or filter lines with regular expressions, and capture text into separate windows.<br><br>"
           "Design patterns: Observer (LogSource/LogObserver), Strategy (LineRule), "
           "Composite (RuleSet), Factory (LogSourceFactory), Singleton (AppSettings)."));
}

// ---------------------------------------------------------------- window events
void MainWindow::closeEvent(QCloseEvent* event) {
    AppSettings& cfg = AppSettings::instance();
    cfg.setWindowGeometry(saveGeometry());
    cfg.setAutoScroll(m_autoScrollAct->isChecked());
    saveRules();
    QMainWindow::closeEvent(event);
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event) {
    if (event->mimeData()->hasUrls()) event->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* event) {
    const QList<QUrl> urls = event->mimeData()->urls();
    if (!urls.isEmpty() && urls.first().isLocalFile())
        openPath(urls.first().toLocalFile());
}
