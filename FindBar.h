#pragma once
#include <QWidget>

class QLineEdit;
class QCheckBox;

/// Compact search bar (Next / Previous / Regex / Match case). Emits requests; the
/// owner decides which text widget to search.
class FindBar : public QWidget {
    Q_OBJECT
public:
    explicit FindBar(QWidget* parent = nullptr);
    void focusInput();
    void setNotFound(bool notFound);   ///< tints the input red

signals:
    void findRequested(const QString& text, bool backwards, bool regex, bool caseSensitive);
    void closeRequested();

private:
    void emitFind(bool backwards);

    QLineEdit* m_edit;
    QCheckBox* m_regex;
    QCheckBox* m_case;
};
