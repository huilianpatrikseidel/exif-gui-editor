#include "exiftool/ExifToolCommand.h"

std::vector<std::string> ExifToolCommand::mandatoryOptions() {
    return {
        // Both charsets must be UTF-8, and the session writes its stdin as UTF-8 to match.
        "-charset", "filename=UTF8",
        "-charset", "exiftool=UTF8",

        // Pinned to 1 so 64-bit offsets work even if the user points Settings at an older ExifTool.
        "-api", "LargeFileSupport=1",

        // Enables WindowsWideFile as a side effect, so paths that are long or
        // carry non-ANSI characters go through the wide Win32 calls. Accepted
        // and ignored on other platforms.
        "-api", "WindowsLongPath=1",
    };
}

ExifToolCommand& ExifToolCommand::add(const std::string& argument) {
    m_arguments.push_back(argument);
    return *this;
}

ExifToolCommand& ExifToolCommand::add(const std::vector<std::string>& arguments) {
    m_arguments.insert(m_arguments.end(), arguments.begin(), arguments.end());
    return *this;
}

ExifToolCommand& ExifToolCommand::api(const std::string& key, const std::string& value) {
    return option("-api", key + "=" + value);
}

ExifToolCommand& ExifToolCommand::option(const std::string& name, const std::string& value) {
    m_arguments.push_back(name);
    m_arguments.push_back(value);
    return *this;
}

ExifToolCommand& ExifToolCommand::tag(const std::string& tag) {
    m_arguments.push_back((!tag.empty() && tag[0] == '-') ? tag : ("-" + tag));
    return *this;
}

ExifToolCommand& ExifToolCommand::tags(const std::vector<std::string>& tags) {
    for (const std::string& t : tags) tag(t);
    return *this;
}

ExifToolCommand& ExifToolCommand::setTag(const std::string& tag, const std::string& value) {
    m_arguments.push_back("-" + tag + "=" + value);
    return *this;
}

ExifToolCommand& ExifToolCommand::shiftTag(const std::string& tag, const std::string& shift,
                                           bool forward) {
    m_arguments.push_back("-" + tag + (forward ? "+=" : "-=") + shift);
    return *this;
}

ExifToolCommand& ExifToolCommand::copyTag(const std::string& destination, const std::string& source) {
    m_arguments.push_back("-" + destination + "<" + source);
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

ExifToolCommand& ExifToolCommand::addFile(const std::string& path) {
    m_files.push_back(path);
    return *this;
}

ExifToolCommand& ExifToolCommand::addFiles(const std::vector<std::string>& paths) {
    m_files.insert(m_files.end(), paths.begin(), paths.end());
    return *this;
}

std::vector<std::string> ExifToolCommand::arguments() const {
    std::vector<std::string> all = mandatoryOptions();
    if (m_json) all.push_back("-json");
    if (m_numeric) all.push_back("-n");
    all.insert(all.end(), m_arguments.begin(), m_arguments.end());
    all.insert(all.end(), m_files.begin(), m_files.end());  // files last
    return all;
}
