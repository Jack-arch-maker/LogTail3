#pragma once
#include <QDialog>

class QSpinBox;
class QLineEdit;

/// Edits the values stored in the AppSettings singleton.
class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget* parent = nullptr);
    void accept() override;       ///< writes the values to AppSettings

private:
    QSpinBox* m_interval;
    QSpinBox* m_maxLines;
    QSpinBox* m_tailKb;
    QLineEdit* m_filter;
};
