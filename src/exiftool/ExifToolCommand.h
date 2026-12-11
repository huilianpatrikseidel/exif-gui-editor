#pragma once

#include <string>
#include <vector>

#include "exiftool/ExifToolLibExport.h"

// Builds the argument list for one ExifTool invocation.
//
// Everything goes through here so the options that prevent silent corruption
// (UTF-8 filenames, 64-bit offsets, long Windows paths) cannot be forgotten by
// a caller. Pure data: it never touches a process or the filesystem.
class EXIFTOOLLIB_EXPORT ExifToolCommand {
public:
    ExifToolCommand& add(const std::string& argument);
    ExifToolCommand& add(const std::vector<std::string>& arguments);
    ExifToolCommand& api(const std::string& key, const std::string& value);
    ExifToolCommand& option(const std::string& name, const std::string& value);

    // Read a tag: "-DateTimeOriginal"
    ExifToolCommand& tag(const std::string& tag);
    ExifToolCommand& tags(const std::vector<std::string>& tags);

    // Write a tag: "-DateTimeOriginal=2025:01:02 03:04:05"
    ExifToolCommand& setTag(const std::string& tag, const std::string& value);

    // Shift a tag: "-DateTimeOriginal+=0:0:0 3:0:0" or "-="
    ExifToolCommand& shiftTag(const std::string& tag, const std::string& shift, bool forward);

    // Copy/derive: "-FileName<CreateDate"
    ExifToolCommand& copyTag(const std::string& destination, const std::string& source);

    ExifToolCommand& json(bool enabled = true);
    ExifToolCommand& numeric(bool enabled = true);

    ExifToolCommand& addFile(const std::string& path);
    ExifToolCommand& addFiles(const std::vector<std::string>& paths);

    [[nodiscard]] bool isEmpty() const { return m_arguments.empty() && m_files.empty(); }
    [[nodiscard]] bool wantsJson() const { return m_json; }

    // The complete argument list, including the mandatory options.
    [[nodiscard]] std::vector<std::string> arguments() const;

    // Options prepended to every command; exposed for tests.
    [[nodiscard]] static std::vector<std::string> mandatoryOptions();

private:
    std::vector<std::string> m_arguments;
    std::vector<std::string> m_files;
    bool m_json = false;
    bool m_numeric = false;
};
