#include "TextSearch.h"
#include <QPlainTextEdit>
#include <QTextDocument>
#include <QTextCursor>
#include <QRegularExpression>

bool TextSearch::find(QPlainTextEdit* edit, const QString& text, bool backwards,
                      bool regex, bool caseSensitive) {
    if (!edit || text.isEmpty()) return false;

    QTextDocument::FindFlags flags;
    if (backwards) flags |= QTextDocument::FindBackward;
    if (caseSensitive) flags |= QTextDocument::FindCaseSensitively;

    QRegularExpression re;
    if (regex) {
        re = QRegularExpression(text);
        if (!re.isValid()) return false;
    }
    auto attempt = [&]() { return regex ? edit->find(re, flags) : edit->find(text, flags); };

    const QTextCursor original = edit->textCursor();
    if (attempt()) return true;

    // Wrap around to the other end of the document and try once more.
    QTextCursor c = edit->textCursor();
    c.movePosition(backwards ? QTextCursor::End : QTextCursor::Start);
    edit->setTextCursor(c);
    if (attempt()) return true;

    edit->setTextCursor(original);
    return false;
}
