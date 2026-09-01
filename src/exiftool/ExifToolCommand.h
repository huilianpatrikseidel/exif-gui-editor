#pragma once
#include <QString>
#include <QStringList>
#include "ExifToolLibExport.h"

// Builds an ExifTool argument list.
//
// This type exists so the options that must never be omitted cannot be. Chief
// among them is `-api LargeFileSupport=1`, which gates writing any QuickTime
// file with 64-bit atoms (see CLAUDE.md); a call site assembling its own
// QStringList would be one refactor away from dropping it. Every command goes
// through here, and mandatoryOptions() is prepended to all of them.
//
// Note on argument shape: ExifTool reads one argument per line from its argfile,
// and options such as `-api` take their value as a *separate* argument. Writing
// "-api LargeFileSupport=1" on one line is silently ignored, so api() and
// option() split them and callers should not hand-roll the pair.
class EXIFTOOLLIB_EXPORT ExifToolCommand {
public:
    ExifToolCommand() = default;

    // A verbatim argument - one argfile line.
    ExifToolCommand& add(const QString& argument);
    ExifToolCommand& add(const QStringList& arguments);

    // Two-argument options: `-api` `KEY=VALUE`, `-charset` `KEY=VALUE`, etc.
    ExifToolCommand& api(const QString& key, const QString& value);
    ExifToolCommand& option(const QString& name, const QString& value);

    // Read a tag: `-TAG`. Group prefixes work as usual, e.g. "QuickTime:CreateDate".
    ExifToolCommand& tag(const QString& tag);
    ExifToolCommand& tags(const QStringList& tags);

    // Write a tag: `-TAG=VALUE`. An empty value deletes the tag, which is what
    // the Privacy section relies on.
    ExifToolCommand& setTag(const QString& tag, const QString& value);

    // Shift a date tag: `-TAG+=VALUE` or `-TAG-=VALUE`.
    ExifToolCommand& shiftTag(const QString& tag, const QString& shift, bool forward);

    // Copy from another tag: `-DST<SRC`.
    ExifToolCommand& copyTag(const QString& destination, const QString& source);

    // Ask for JSON output. The session parses the reply when this is set.
    ExifToolCommand& json(bool enabled = true);

    // Numeric values rather than human-readable ones (-n). Needed wherever a
    // value is going to be parsed - GPS coordinates above all.
    ExifToolCommand& numeric(bool enabled = true);

    ExifToolCommand& addFile(const QString& path);
    ExifToolCommand& addFiles(const QStringList& paths);

    // mandatoryOptions(), then everything added, then the files.
    QStringList arguments() const;

    bool wantsJson() const { return m_json; }
    QStringList files() const { return m_files; }
    bool isEmpty() const { return m_arguments.isEmpty() && m_files.isEmpty(); }

    // The options every single invocation carries. Public so a test can assert
    // they are present rather than trusting that they are.
    static QStringList mandatoryOptions();

private:
    QStringList m_arguments;
    QStringList m_files;
    bool m_json = false;
    bool m_numeric = false;
};
