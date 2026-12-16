#pragma once
#include <QDialog>
#include <QColor>
#include <memory>

class RuleSet;
class QListWidget;
class QListWidgetItem;
class QLineEdit;
class QComboBox;
class QCheckBox;
class QLabel;
class QPushButton;
class RegexRule;

/// Dialog for adding, editing, enabling, reordering and removing regex rules.
/// Every change is applied immediately and announced through rulesChanged().
class RuleEditorDialog : public QDialog {
    Q_OBJECT
public:
    explicit RuleEditorDialog(RuleSet& rules, QWidget* parent = nullptr);

signals:
    void rulesChanged();

private slots:
    void addRule();
    void updateRule();
    void removeRule();
    void moveUp();
    void moveDown();
    void pickColor();
    void onSelectionChanged();
    void onItemChanged(QListWidgetItem* item);
    void validateInput();

private:
    void reload(int selectRow = -1);
    void updateColorButton();
    std::unique_ptr<RegexRule> buildRule() const;

    RuleSet& m_rules;
    QListWidget* m_list;
    QLineEdit* m_pattern;
    QLabel* m_error;
    QComboBox* m_action;
    QCheckBox* m_case;
    QPushButton* m_colorBtn;
    QPushButton* m_addBtn;
    QPushButton* m_updateBtn;
    QPushButton* m_removeBtn;
    QPushButton* m_upBtn;
    QPushButton* m_downBtn;
    QColor m_color = QColor("#FFF1A8");
};
