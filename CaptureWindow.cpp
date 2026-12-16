#include "CaptureWindow.h"
#include "FindBar.h"
#include "TextSearch.h"
#include "Theme.h"
#include <QPlainTextEdit>
#include <QPushButton>
#include <QCheckBox>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QClipboard>
#include <QShortcut>
#include <QTime>
#include <QFileInfo>

CaptureWindow::CaptureWindow(const QString& text, const QString& sourceName, QWidget* parent)
    : QWidget(parent, Qt::Window) {
    setAttribute(Qt::WA_DeleteOnClose);
    setObjectName("captureWindow");
    setAttribute(Qt::WA_StyledBackground);
    setWindowTitle(tr("Capture %1 - %2").arg(QTime::currentTime().toString("HH:mm:ss"),
                                             QFileInfo(sourceName).fileName()));
    resize(760, 460);

    m_edit = new QPlainTextEdit(text, this);
    m_edit->setObjectName("captureEdit");
    QFont mono(Theme::monoFamily());
    mono.setStyleHint(QFont::Monospace);
    mono.setPointSizeF(9.5);
    m_edit->setFont(mono);
    m_edit->setLineWrapMode(QPlainTextEdit::NoWrap);

    m_findBar = new FindBar(this);
    m_count = new QLabel(this);
    auto* wrap = new QCheckBox(tr("Word wrap"), this);
    auto* copy = new QPushButton(tr("Copy All"), this);
    auto* save = new QPushButton(tr("Save As..."), this);

    auto* buttons = new QHBoxLayout;
    buttons->addWidget(m_count, 1);
    buttons->addWidget(wrap);
    buttons->addWidget(copy);
    buttons->addWidget(save);

    save->setObjectName("primary");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 14);
    layout->setSpacing(10);
    layout->addWidget(m_edit);
    layout->addWidget(m_findBar);
    layout->addLayout(buttons);

    connect(wrap, &QCheckBox::toggled, this, [this](bool on) {
        m_edit->setLineWrapMode(on ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
    });
    connect(copy, &QPushButton::clicked, this, &CaptureWindow::copyAll);
    connect(save, &QPushButton::clicked, this, &CaptureWindow::saveToFile);
    connect(m_edit, &QPlainTextEdit::textChanged, this, &CaptureWindow::updateCount);

    connect(m_findBar, &FindBar::findRequested, this,
            [this](const QString& t, bool back, bool re, bool cs) {
                m_findBar->setNotFound(!TextSearch::find(m_edit, t, back, re, cs));
            });
    connect(m_findBar, &FindBar::closeRequested, this, [this] {
        m_findBar->hide();
        m_edit->setFocus();
    });
    auto* findKey = new QShortcut(QKeySequence::Find, this);
    connect(findKey, &QShortcut::activated, this, [this] {
        m_findBar->show();
        m_findBar->focusInput();
    });
    updateCount();
}

void CaptureWindow::updateCount() {
    m_count->setText(tr("%1 lines").arg(m_edit->document()->blockCount()));
}

void CaptureWindow::copyAll() {
    QGuiApplication::clipboard()->setText(m_edit->toPlainText());
}

void CaptureWindow::saveToFile() {
    const QString path = QFileDialog::getSaveFileName(this, tr("Save capture"), "capture.txt");
    if (path.isEmpty()) return;
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&f);
        out << m_edit->toPlainText();
    }
}
