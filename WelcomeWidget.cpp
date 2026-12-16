#include "WelcomeWidget.h"
#include "Theme.h"
#include "AppSettings.h"
#include <QButtonGroup>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

WelcomeWidget::WelcomeWidget(QWidget* parent) : QWidget(parent) {
    setObjectName("welcome");
    setAttribute(Qt::WA_StyledBackground);

    // Brand row: logo + name
    auto* logo = new QLabel(this);
    logo->setPixmap(Theme::logo(36));
    auto* brand = new QLabel(tr("LogTail"), this);
    brand->setObjectName("brand");
    auto* brandRow = new QHBoxLayout;
    brandRow->addStretch(1);
    brandRow->addWidget(logo);
    brandRow->addSpacing(8);
    brandRow->addWidget(brand);
    brandRow->addStretch(1);

    // Card
    auto* card = new QFrame(this);
    card->setObjectName("card");
    card->setFixedWidth(520);
    auto* shadow = new QGraphicsDropShadowEffect(card);
    shadow->setBlurRadius(30);
    shadow->setOffset(0, 4);
    shadow->setColor(QColor(0, 0, 0, 18));
    card->setGraphicsEffect(shadow);

    auto* title = new QLabel(tr("Open a log"), card);
    title->setObjectName("title");
    auto* subtitle = new QLabel(tr("Watch a log file update live, or follow the newest file in a folder."), card);
    subtitle->setObjectName("subtitle");
    subtitle->setWordWrap(true);

    // Segmented control: File | Folder
    auto* segment = new QFrame(card);
    segment->setObjectName("segment");
    auto* segLayout = new QHBoxLayout(segment);
    segLayout->setContentsMargins(4, 4, 4, 4);
    segLayout->setSpacing(4);
    m_fileBtn = new QPushButton(tr("Single file"), segment);
    m_folderBtn = new QPushButton(tr("Auto-load folder"), segment);
    auto* group = new QButtonGroup(this);
    for (QPushButton* b : {m_fileBtn, m_folderBtn}) {
        b->setObjectName("segmentButton");
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        group->addButton(b);
        segLayout->addWidget(b);
    }
    m_fileBtn->setChecked(true);

    m_fieldLabel = new QLabel(card);
    m_fieldLabel->setObjectName("fieldLabel");
    m_path = new QLineEdit(card);
    m_path->setObjectName("pathEdit");
    m_path->setClearButtonEnabled(true);
    auto* browseBtn = new QPushButton(tr("Browse..."), card);
    browseBtn->setCursor(Qt::PointingHandCursor);
    auto* pathRow = new QHBoxLayout;
    pathRow->setSpacing(8);
    pathRow->addWidget(m_path, 1);
    pathRow->addWidget(browseBtn);

    m_hint = new QLabel(card);
    m_hint->setObjectName("hint");
    m_hint->setWordWrap(true);
    m_error = new QLabel(card);
    m_error->setObjectName("error");
    m_error->hide();

    m_startBtn = new QPushButton(tr("Start tailing"), card);
    m_startBtn->setObjectName("primary");
    m_startBtn->setCursor(Qt::PointingHandCursor);

    auto* drop = new QLabel(tr("Tip: you can also drop a file or folder anywhere on this window."), card);
    drop->setObjectName("muted");
    drop->setAlignment(Qt::AlignCenter);
    drop->setWordWrap(true);

    auto* cl = new QVBoxLayout(card);
    cl->setContentsMargins(36, 32, 36, 28);
    cl->setSpacing(0);
    cl->addWidget(title);
    cl->addSpacing(8);
    cl->addWidget(subtitle);
    cl->addSpacing(22);
    cl->addWidget(segment);
    cl->addSpacing(22);
    cl->addWidget(m_fieldLabel);
    cl->addSpacing(8);
    cl->addLayout(pathRow);
    cl->addSpacing(8);
    cl->addWidget(m_hint);
    cl->addWidget(m_error);
    cl->addSpacing(22);
    cl->addWidget(m_startBtn);
    cl->addSpacing(18);
    cl->addWidget(drop);

    // Recent paths below the card
    m_recentBox = new QWidget(this);
    m_recentBox->setFixedWidth(520);
    m_recentLayout = new QVBoxLayout(m_recentBox);
    m_recentLayout->setContentsMargins(8, 0, 8, 0);
    m_recentLayout->setSpacing(2);

    auto* outer = new QVBoxLayout(this);
    outer->addStretch(2);
    outer->addLayout(brandRow);
    outer->addSpacing(24);
    outer->addWidget(card, 0, Qt::AlignHCenter);
    outer->addSpacing(20);
    outer->addWidget(m_recentBox, 0, Qt::AlignHCenter);
    outer->addStretch(3);

    connect(m_fileBtn, &QPushButton::clicked, this, [this] { setFolderMode(false); });
    connect(m_folderBtn, &QPushButton::clicked, this, [this] { setFolderMode(true); });
    connect(browseBtn, &QPushButton::clicked, this, &WelcomeWidget::browse);
    connect(m_path, &QLineEdit::textChanged, this, &WelcomeWidget::validate);
    connect(m_path, &QLineEdit::returnPressed, this, &WelcomeWidget::start);
    connect(m_startBtn, &QPushButton::clicked, this, &WelcomeWidget::start);

    setFolderMode(false);
    refreshRecent();
}

void WelcomeWidget::setFolderMode(bool folder) {
    m_folderMode = folder;
    m_fieldLabel->setText(folder ? tr("Folder") : tr("Log file"));
    m_path->setPlaceholderText(folder ? tr("e.g. /var/log/myapp") : tr("e.g. /var/log/myapp/app.log"));
    m_hint->setText(folder
        ? tr("LogTail opens the most recently modified file and switches automatically when a newer one appears.")
        : tr("New lines appear as they are written. The file is never locked."));
    validate();
}

void WelcomeWidget::browse() {
    AppSettings& cfg = AppSettings::instance();
    const QString p = m_folderMode
        ? QFileDialog::getExistingDirectory(this, tr("Select log folder"), cfg.lastBrowseDir())
        : QFileDialog::getOpenFileName(this, tr("Select log file"), cfg.lastBrowseDir(),
                                       tr("All files (*);;Log files (*.log *.txt *.out)"));
    if (p.isEmpty()) return;
    cfg.setLastBrowseDir(m_folderMode ? p : QFileInfo(p).absolutePath());
    m_path->setText(p);
}

void WelcomeWidget::validate() {
    const QString p = m_path->text().trimmed();
    QString err;
    if (!p.isEmpty()) {
        const QFileInfo fi(p);
        if (!fi.exists()) err = m_folderMode ? tr("That folder does not exist.") : tr("That file does not exist.");
        else if (m_folderMode && !fi.isDir()) err = tr("That is a file. Switch to \"Single file\" to tail it.");
        else if (!m_folderMode && fi.isDir()) err = tr("That is a folder. Switch to \"Auto-load folder\" to follow it.");
    }
    m_error->setText(err);
    m_error->setVisible(!err.isEmpty());
    m_startBtn->setEnabled(!p.isEmpty() && err.isEmpty());
}

void WelcomeWidget::start() {
    if (m_startBtn->isEnabled()) emit openRequested(m_path->text().trimmed());
}

void WelcomeWidget::refreshRecent() {
    while (QLayoutItem* item = m_recentLayout->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    const QStringList recent = AppSettings::instance().recentPaths();
    if (recent.isEmpty()) { m_recentBox->hide(); return; }

    auto* heading = new QLabel(tr("Recent"), m_recentBox);
    heading->setObjectName("muted");
    m_recentLayout->addWidget(heading);
    for (int i = 0; i < recent.size() && i < 4; ++i) {
        const QString path = recent.at(i);
        auto* link = new QPushButton(path, m_recentBox);
        link->setObjectName("link");
        link->setCursor(Qt::PointingHandCursor);
        link->setToolTip(QFileInfo(path).isDir() ? tr("Auto-load this folder") : tr("Tail this file"));
        connect(link, &QPushButton::clicked, this, [this, path] { emit openRequested(path); });
        m_recentLayout->addWidget(link);
    }
    m_recentBox->show();
}
