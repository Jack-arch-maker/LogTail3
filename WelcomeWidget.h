#pragma once
#include <QWidget>

class QLineEdit;
class QPushButton;
class QLabel;
class QVBoxLayout;

/**
 * Start screen shown while no log is open. A centred card lets the user choose
 * between tailing a single file and auto-loading a folder, pick the path with a
 * file-system browser, and start. Recent paths are offered as one-click links.
 */
class WelcomeWidget : public QWidget {
    Q_OBJECT
public:
    explicit WelcomeWidget(QWidget* parent = nullptr);
    /// Rebuild the "Recent" links from AppSettings.
    void refreshRecent();

signals:
    void openRequested(const QString& path);

private slots:
    void browse();
    void validate();
    void start();

private:
    void setFolderMode(bool folder);

    bool m_folderMode = false;
    QPushButton* m_fileBtn;
    QPushButton* m_folderBtn;
    QLabel* m_fieldLabel;
    QLabel* m_hint;
    QLabel* m_error;
    QLineEdit* m_path;
    QPushButton* m_startBtn;
    QWidget* m_recentBox;
    QVBoxLayout* m_recentLayout;
};
