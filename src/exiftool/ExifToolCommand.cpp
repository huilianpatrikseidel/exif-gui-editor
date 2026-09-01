#include "ExifToolCommand.h"

QStringList ExifToolCommand::mandatoryOptions() {
    return {
        // Paths in the target library look like
        // "Galeria Samsung/huilian-patrik/concertos/carnavalia". Both charsets
        // must be UTF-8, and the session writes its stdin as UTF-8 to match.
        "-charset", "filename=UTF8",
        "-charset", "exiftool=UTF8",

        // Already the default in 13.59, and pinned anyway: it was 0 through the
        // 12.x series, and Settings lets a user point at their own ExifTool. One
        // argument removes a whole class of silent, size-dependent failure.
        "-api", "LargeFileSupport=1",

        // Enables WindowsWideFile as a side effect, so paths that are long or
        // carry non-ANSI characters go through the wide Win32 calls. Accepted
        // and ignored on other platforms.
        "-api", "WindowsLongPath=1",
    };
}

ExifToolCommand& ExifToolCommand::add(const QString& argument) {
    m_arguments << argument;
    return *this;
}

ExifToolCommand& ExifToolCommand::add(const QStringList& arguments) {
    m_arguments << arguments;
    return *this;
}

ExifToolCommand& ExifToolCommand::api(const QString& key, const QString& value) {
    return option("-api", QString("%1=%2").arg(key, value));
}

ExifToolCommand& ExifToolCommand::option(const QString& name, const QString& value) {
    m_arguments << name << value;
    return *this;
}

ExifToolCommand& ExifToolCommand::tag(const QString& tag) {
    m_arguments << (tag.startsWith('-') ? tag : '-' + tag);
    return *this;
}

ExifToolCommand& ExifToolCommand::tags(const QStringList& tags) {
    for (const QString& t : tags) tag(t);
    return *this;
}

ExifToolCommand& ExifToolCommand::setTag(const QString& tag, const QString& value) {
    m_arguments << QString("-%1=%2").arg(tag, value);
    return *this;
}

ExifToolCommand& ExifToolCommand::shiftTag(const QString& tag, const QString& shift,
                                           bool forward) {
    m_arguments << QString("-%1%2=%3").arg(tag, forward ? "+" : "-", shift);
    return *this;
}

ExifToolCommand& ExifToolCommand::copyTag(const QString& destination, const QString& source) {
    m_arguments << QString("-%1<%2").arg(destination, source);
    return *this;
}

ExifToolCommand& ExifToolCommand::json(bool enabled) {
    m_json = enabled;
    return *this;
}

ExifToolCommand& ExifToolCommand::numeric(bool enabled) {
    m_numeric = enabled;
    return *this;
}

ExifToolCommand& ExifToolCommand::addFile(const QString& path) {
    m_files << path;
    return *this;
}

ExifToolCommand& ExifToolCommand::addFiles(const QStringList& paths) {
    m_files << paths;
    return *this;
}

QStringList ExifToolCommand::arguments() const {
    QStringList all = mandatoryOptions();
    if (m_json) all << "-json";
    if (m_numeric) all << "-n";
    all << m_arguments;
    all << m_files;  // files last, as on a normal command line
    return all;
}
