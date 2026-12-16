#pragma once
#include <memory>
#include <QString>
#include "LogSource.h"

/**
 * FACTORY PATTERN (creational).
 * Clients ask for "a source for this path" without knowing which concrete
 * class (FileLogSource or DirectoryLogSource) is needed or how it must be
 * configured (the factory reads the user's AppSettings).
 *
 * Concrete products: DirectoryLogSource (a folder, Auto-Load),
 * DocumentLogSource (PDF, Word, Excel, ... : readable text is shown) and
 * FileLogSource (plain-text files, tailed byte by byte).
 */
class LogSourceFactory {
public:
    /// Source for a file or a directory.
    static std::unique_ptr<LogSource> create(const QString& path);
    /// Source for a single file; also used by DirectoryLogSource so Auto-Load
    /// treats every file type the same way.
    static std::unique_ptr<LogSource> createForFile(const QString& path, qint64 initialTailBytes);
    /// True if the file is plain text (tailed directly by FileLogSource).
    static bool isPlainText(const QString& path);
};
