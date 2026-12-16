#pragma once
#include <QString>

class QPlainTextEdit;

/// Shared find logic for the main view and capture windows.
namespace TextSearch {
/// Finds the next/previous match and selects it, wrapping around the document.
/// Returns false (and leaves the cursor alone) if nothing matches or the regex is invalid.
bool find(QPlainTextEdit* edit, const QString& text, bool backwards,
          bool regex, bool caseSensitive);
}
