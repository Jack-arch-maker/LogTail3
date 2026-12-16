#include "LogSourceFactory.h"
#include "FileLogSource.h"
#include "DirectoryLogSource.h"
#include "AppSettings.h"
#include <QFileInfo>
#include "DocumentLogSource.h"
#include "TextExtractor.h"

bool LogSourceFactory::isPlainText(const QString& path) {
    return TextExtractorFactory::forFile(path) == nullptr;
}

std::unique_ptr<LogSource> LogSourceFactory::createForFile(const QString& path, qint64 initialTailBytes) {
    // Non-text formats (PDF, Office, RTF, HTML, UTF-16, zip, images, binaries)
    // get a DocumentLogSource with the matching extraction strategy.
    if (auto extractor = TextExtractorFactory::forFile(path))
        return std::make_unique<DocumentLogSource>(path, std::move(extractor));
    return std::make_unique<FileLogSource>(path, initialTailBytes);
}

std::unique_ptr<LogSource> LogSourceFactory::create(const QString& path) {
    const AppSettings& cfg = AppSettings::instance();
    const qint64 tailBytes = static_cast<qint64>(cfg.initialTailKb()) * 1024;

    if (QFileInfo(path).isDir())
        return std::make_unique<DirectoryLogSource>(path, cfg.nameFilter(), tailBytes);
    return createForFile(path, tailBytes);
}
