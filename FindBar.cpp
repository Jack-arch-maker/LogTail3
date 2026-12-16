#include "FindBar.h"
#include <QLineEdit>
#include <QCheckBox>
#include <QPushButton>
#include <QHBoxLayout>
#include <QShortcut>

FindBar::FindBar(QWidget* parent) : QWidget(parent) {
    m_edit = new QLineEdit(this);
    m_edit->setPlaceholderText(tr("Find in log..."));
    m_edit->setClearButtonEnabled(true);
    auto* prev = new QPushButton(tr("Previous"), this);
    auto* next = new QPushButton(tr("Next"), this);
    m_regex = new QCheckBox(tr("Regex"), this);
    m_case = new QCheckBox(tr("Match case"), this);
    auto* close = new QPushButton(tr("Close"), this);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(m_edit, 1);
    layout->addWidget(prev);
    layout->addWidget(next);
    layout->addWidget(m_regex);
    layout->addWidget(m_case);
    layout->addWidget(close);

    connect(m_edit, &QLineEdit::returnPressed, this, [this] { emitFind(false); });
    connect(m_edit, &QLineEdit::textChanged, this, [this] { setNotFound(false); });
    connect(next, &QPushButton::clicked, this, [this] { emitFind(false); });
    connect(prev, &QPushButton::clicked, this, [this] { emitFind(true); });
    connect(close, &QPushButton::clicked, this, &FindBar::closeRequested);

    auto* esc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    esc->setContext(Qt::WidgetWithChildrenShortcut);
    connect(esc, &QShortcut::activated, this, &FindBar::closeRequested);

    setVisible(false);
}

void FindBar::emitFind(bool backwards) {
    emit findRequested(m_edit->text(), backwards, m_regex->isChecked(), m_case->isChecked());
}

void FindBar::setNotFound(bool nf) {
    m_edit->setStyleSheet(nf ? "QLineEdit { background: #ffd6d6; color: #000; }" : QString());
}

void FindBar::focusInput() {
    m_edit->setFocus();
    m_edit->selectAll();
}
