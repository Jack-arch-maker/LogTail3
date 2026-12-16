#pragma once
#include <QWidget>

class QPlainTextEdit;
class QLabel;
class FindBar;

/// Independent pop-out window holding a snapshot of captured text. The text is
/// editable so the user can annotate it; it can be copied, saved, and searched.
class CaptureWindow : public QWidget {
    Q_OBJECT
public:
    CaptureWindow(const QString& text, const QString& sourceName, QWidget* parent = nullptr);

private slots:
    void saveToFile();
    void copyAll();
    void updateCount();

private:
    QPlainTextEdit* m_edit;
    QLabel* m_count;
    FindBar* m_findBar;
};
