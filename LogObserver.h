#pragma once
#include <QString>
#include <QStringList>

/**
 * OBSERVER PATTERN (behavioral) - Observer role.
 * Anything that wants to be told about new log content implements this.
 */
class LogObserver {
public:
    virtual ~LogObserver() = default;
    /// New complete lines were read from the source.
    virtual void onLinesAppended(const QStringList& lines) = 0;
    /// The source switched files or the file was truncated; discard old content.
    virtual void onSourceReset(const QString& sourceName) = 0;
};
