#include "RuleEditorDialog.h"
#include "RuleSet.h"
#include "RegexRule.h"
#include <QListWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QColorDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QFont>
#include <QSignalBlocker>
#include <algorithm>

RuleEditorDialog::RuleEditorDialog(RuleSet& rules, QWidget* parent)
    : QDialog(parent), m_rules(rules) {
    setWindowTitle(tr("Regular Expression Rules"));
    resize(640, 600);

    m_list = new QListWidget(this);
    m_list->setToolTip(tr("Tick a rule to enable it. For highlights, later rules win."));
    m_upBtn = new QPushButton(tr("Move Up"), this);
    m_downBtn = new QPushButton(tr("Move Down"), this);
    m_removeBtn = new QPushButton(tr("Remove"), this);

    m_pattern = new QLineEdit(this);
    m_pattern->setPlaceholderText(tr("e.g.  ERROR|FATAL   or   ^\\d{4}-\\d{2}-\\d{2}"));
    m_error = new QLabel(this);
    m_error->setObjectName("error");
    m_action = new QComboBox(this);
    m_action->addItem(tr("Highlight matching lines"));
    m_action->addItem(tr("Show only matching lines (include)"));
    m_action->addItem(tr("Hide matching lines (exclude)"));
    m_case = new QCheckBox(tr("Case sensitive"), this);
    m_colorBtn = new QPushButton(tr("Highlight color..."), this);
    m_addBtn = new QPushButton(tr("Add as New"), this);
    m_updateBtn = new QPushButton(tr("Update Selected"), this);
    auto* close = new QPushButton(tr("Done"), this);
    close->setObjectName("primary");

    auto* editor = new QGroupBox(tr("Rule"), this);
    auto* form = new QFormLayout(editor);
    form->addRow(tr("Pattern:"), m_pattern);
    form->addRow(QString(), m_error);
    form->addRow(tr("Action:"), m_action);
    form->addRow(QString(), m_case);
    form->addRow(QString(), m_colorBtn);
    auto* editButtons = new QHBoxLayout;
    editButtons->addStretch(1);
    editButtons->addWidget(m_addBtn);
    editButtons->addWidget(m_updateBtn);
    form->addRow(editButtons);

    auto* listButtons = new QHBoxLayout;
    listButtons->addWidget(m_upBtn);
    listButtons->addWidget(m_downBtn);
    listButtons->addStretch(1);
    listButtons->addWidget(m_removeBtn);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(m_list, 1);
    layout->addLayout(listButtons);
    layout->addWidget(editor);
    auto* bottom = new QHBoxLayout;
    bottom->addStretch(1);
    bottom->addWidget(close);
    layout->setContentsMargins(18, 18, 18, 16);
    layout->setSpacing(10);
    layout->addLayout(bottom);

    connect(m_addBtn, &QPushButton::clicked, this, &RuleEditorDialog::addRule);
    connect(m_updateBtn, &QPushButton::clicked, this, &RuleEditorDialog::updateRule);
    connect(m_removeBtn, &QPushButton::clicked, this, &RuleEditorDialog::removeRule);
    connect(m_upBtn, &QPushButton::clicked, this, &RuleEditorDialog::moveUp);
    connect(m_downBtn, &QPushButton::clicked, this, &RuleEditorDialog::moveDown);
    connect(m_colorBtn, &QPushButton::clicked, this, &RuleEditorDialog::pickColor);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_list, &QListWidget::currentRowChanged, this, &RuleEditorDialog::onSelectionChanged);
    connect(m_list, &QListWidget::itemChanged, this, &RuleEditorDialog::onItemChanged);
    connect(m_pattern, &QLineEdit::textChanged, this, &RuleEditorDialog::validateInput);
    connect(m_case, &QCheckBox::toggled, this, &RuleEditorDialog::validateInput);
    connect(m_action, &QComboBox::currentIndexChanged, this, [this] {
        m_colorBtn->setEnabled(m_action->currentIndex() == 0);
    });

    updateColorButton();
    reload();
    validateInput();
}

std::unique_ptr<RegexRule> RuleEditorDialog::buildRule() const {
    return std::make_unique<RegexRule>(
        m_pattern->text(), static_cast<RegexRule::Action>(m_action->currentIndex()),
        m_color, m_case->isChecked());
}

void RuleEditorDialog::validateInput() {
    const auto rule = buildRule();
    const bool ok = rule->isValid();
    m_error->setText(ok || m_pattern->text().isEmpty() ? QString() : rule->errorString());
    m_addBtn->setEnabled(ok);
    m_updateBtn->setEnabled(ok && m_list->currentRow() >= 0);
}

void RuleEditorDialog::reload(int selectRow) {
    const QSignalBlocker block(m_list);
    m_list->clear();
    for (int i = 0; i < m_rules.size(); ++i) {
        LineRule* rule = m_rules.at(i);
        auto* item = new QListWidgetItem(rule->description());
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(rule->isEnabled() ? Qt::Checked : Qt::Unchecked);

        if (auto* rx = dynamic_cast<RegexRule*>(rule)) {
            if (rx->action() == RegexRule::Action::Highlight && rule->isEnabled()) {
                item->setBackground(rx->color());
                item->setForeground(rx->color().lightness() > 140 ? Qt::black : Qt::white);
            }
        }
        if (!rule->isEnabled()) {
            QFont f = item->font();
            f.setItalic(true);
            item->setFont(f);
        }
        m_list->addItem(item);
    }
    if (selectRow >= 0 && selectRow < m_list->count()) m_list->setCurrentRow(selectRow);
    m_upBtn->setEnabled(m_list->currentRow() > 0);
    m_downBtn->setEnabled(m_list->currentRow() >= 0 && m_list->currentRow() < m_list->count() - 1);
    m_removeBtn->setEnabled(m_list->currentRow() >= 0);
    validateInput();
}

void RuleEditorDialog::onSelectionChanged() {
    const int row = m_list->currentRow();
    m_upBtn->setEnabled(row > 0);
    m_downBtn->setEnabled(row >= 0 && row < m_list->count() - 1);
    m_removeBtn->setEnabled(row >= 0);

    // Load the selected rule into the editor fields.
    if (auto* rx = dynamic_cast<RegexRule*>(m_rules.at(row))) {
        m_pattern->setText(rx->pattern());
        m_action->setCurrentIndex(static_cast<int>(rx->action()));
        m_case->setChecked(rx->caseSensitive());
        m_color = rx->color();
        updateColorButton();
    }
    validateInput();
}

void RuleEditorDialog::onItemChanged(QListWidgetItem* item) {
    const int row = m_list->row(item);
    if (LineRule* rule = m_rules.at(row)) {
        rule->setEnabled(item->checkState() == Qt::Checked);
        emit rulesChanged();
        reload(row);
    }
}

void RuleEditorDialog::addRule() {
    auto rule = buildRule();
    if (!rule->isValid()) return;
    m_rules.add(std::move(rule));
    m_pattern->clear();
    reload(m_rules.size() - 1);
    emit rulesChanged();
}

void RuleEditorDialog::updateRule() {
    const int row = m_list->currentRow();
    auto rule = buildRule();
    if (row < 0 || !rule->isValid()) return;
    rule->setEnabled(m_rules.at(row)->isEnabled());
    m_rules.replaceAt(row, std::move(rule));
    reload(row);
    emit rulesChanged();
}

void RuleEditorDialog::removeRule() {
    const int row = m_list->currentRow();
    if (row < 0) return;
    m_rules.removeAt(row);
    reload(std::min(row, m_rules.size() - 1));
    emit rulesChanged();
}

void RuleEditorDialog::moveUp() {
    const int row = m_list->currentRow();
    m_rules.move(row, row - 1);
    reload(row - 1);
    emit rulesChanged();
}

void RuleEditorDialog::moveDown() {
    const int row = m_list->currentRow();
    m_rules.move(row, row + 1);
    reload(row + 1);
    emit rulesChanged();
}

void RuleEditorDialog::pickColor() {
    const QColor c = QColorDialog::getColor(m_color, this, tr("Highlight color"));
    if (c.isValid()) {
        m_color = c;
        updateColorButton();
    }
}

void RuleEditorDialog::updateColorButton() {
    m_colorBtn->setStyleSheet(QString("background-color: %1; color: %2;")
                                  .arg(m_color.name(),
                                       m_color.lightness() > 140 ? "black" : "white"));
}
