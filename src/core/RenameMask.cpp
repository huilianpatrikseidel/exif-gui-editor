#include "core/RenameMask.h"

#include "common/I18n.h"
#include "common/Utf8.h"

#include <algorithm>
#include <cstdio>

namespace {

std::string pad2(int v) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "%02d", v);
    return buf;
}

std::string pad3(int v) {
    char buf[8];
    std::snprintf(buf, sizeof(buf), "%03d", v);
    return buf;
}

std::string pad4(int v) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d", v);
    return buf;
}

std::string formatDateToken(char token, const ege::DateTime& when, bool* known) {
    *known = true;
    const ege::DateTime local = when.toLocalTime();
    switch (token) {
        case 'Y': return pad4(local.date.year);
        case 'y': return pad2(local.date.year % 100);
        case 'm': return pad2(local.date.month);
        case 'd': return pad2(local.date.day);
        case 'H': return pad2(local.time.hour);
        case 'M': return pad2(local.time.minute);
        case 'S': return pad2(local.time.second);
        case 'j': return pad3(local.date.dayOfYear());
        case 'b': return local.monthAbbrev();
        default: break;
    }
    *known = false;
    return {};
}

bool isForbidden(char c) {
    static constexpr std::string_view kForbidden = R"(<>:"/\|?*)";
    return kForbidden.find(c) != std::string_view::npos ||
           static_cast<unsigned char>(c) < 32;
}

}  // namespace

std::string RenameMask::defaultMask() {
    return "%Y-%m-%d %H-%M-%S - %f%-c.%e";
}

namespace {

bool isFilenameTokenChar(char c) noexcept {
    return c == 'f' || c == 'e' || c == 'c';
}

bool parseSequenceToken(std::string_view mask, size_t pctIdx, size_t& outEndIdx, int& outWidth) noexcept {
    if (pctIdx + 1 >= mask.size() || mask[pctIdx] != '%') return false;
    if (mask[pctIdx + 1] == 'n') {
        outWidth = 1;
        outEndIdx = pctIdx + 1;
        return true;
    }
    if (pctIdx + 2 < mask.size() &&
        mask[pctIdx + 1] >= '2' && mask[pctIdx + 1] <= '6' &&
        mask[pctIdx + 2] == 'n') {
        outWidth = mask[pctIdx + 1] - '0';
        outEndIdx = pctIdx + 2;
        return true;
    }
    if (pctIdx + 3 < mask.size() &&
        mask[pctIdx + 1] == '0' &&
        mask[pctIdx + 2] >= '2' && mask[pctIdx + 2] <= '6' &&
        mask[pctIdx + 3] == 'n') {
        outWidth = mask[pctIdx + 2] - '0';
        outEndIdx = pctIdx + 3;
        return true;
    }
    return false;
}

std::string formatSequence(size_t sequenceNumber, int width) {
    const size_t n = std::max<size_t>(1, sequenceNumber);
    if (width <= 1) return std::to_string(n);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%0*zu", width, n);
    return buf;
}

}  // namespace

RenameMask::RenameMask(const std::string& mask) : m_mask(mask) {
    if (ege::trim(mask).empty()) {
        m_error = ege::tr("RenameMask", "the mask is empty");
        return;
    }

    bool sawExtension = false;
    for (size_t i = 0; i < mask.size(); ++i) {
        const char c = mask[i];
        if (c != '%') {
            if (isForbidden(c)) {
                m_error = ege::arg1(
                    ege::tr("RenameMask", "'%1' cannot appear in a filename"),
                    std::string(1, c));
                return;
            }
            continue;
        }
        if (i + 1 >= mask.size()) {
            m_error = ege::tr("RenameMask", "the mask ends with a stray '%'");
            return;
        }
        // Sequential gallery-order counter token: %n, %02n..%06n, %2n..%6n
        size_t seqEnd = 0;
        int seqWidth = 1;
        if (parseSequenceToken(mask, i, seqEnd, seqWidth)) {
            m_usesSequence = true;
            i = seqEnd;
            continue;
        }
        // Legacy double-percent filename tokens: %%f, %%e, %%c, %%-c
        if (mask[i + 1] == '%') {
            size_t cursor = i + 2;
            if (cursor < mask.size() && mask[cursor] == '-') ++cursor;
            if (cursor >= mask.size() || !isFilenameTokenChar(mask[cursor])) {
                m_error = ege::tr("RenameMask", "'%%' must be followed by an ExifTool token");
                return;
            }
            if (mask[cursor] == 'e') sawExtension = true;
            i = cursor;
            continue;
        }
        // Single-percent filename tokens: %f, %e, %c, %-c
        if (mask[i + 1] == '-') {
            if (i + 2 < mask.size() && mask[i + 2] == 'c') {
                i += 2;
                continue;
            }
            m_error = ege::arg1(
                ege::tr("RenameMask", "unknown token '%%1'"),
                std::string(1, mask[i + 1]));
            return;
        }
        if (isFilenameTokenChar(mask[i + 1])) {
            if (mask[i + 1] == 'e') sawExtension = true;
            ++i;
            continue;
        }
        bool known = false;
        formatDateToken(mask[i + 1], ege::DateTime::currentDateTime(), &known);
        if (!known) {
            m_error = ege::arg1(
                ege::tr("RenameMask", "unknown token '%%1'"),
                std::string(1, mask[i + 1]));
            return;
        }
        m_requiresDate = true;
        ++i;
    }

    if (!sawExtension && mask.find('.') == std::string::npos) {
        m_error = ege::tr("RenameMask", "the mask would remove the file extension — add %e");
    }
}

std::string RenameMask::exifToolDateFormat(size_t sequenceNumber) const {
    if (!isValid()) return {};
    std::string out;
    out.reserve(m_mask.size() + 12);
    for (size_t i = 0; i < m_mask.size(); ++i) {
        const char c = m_mask[i];
        if (c != '%' || i + 1 >= m_mask.size()) {
            out.push_back(c);
            continue;
        }
        size_t seqEnd = 0;
        int seqWidth = 1;
        if (parseSequenceToken(m_mask, i, seqEnd, seqWidth)) {
            out.append(formatSequence(sequenceNumber, seqWidth));
            i = seqEnd;
            continue;
        }
        if (m_mask[i + 1] == '%') {
            size_t cursor = i + 2;
            if (cursor < m_mask.size() && m_mask[cursor] == '-') ++cursor;
            if (cursor < m_mask.size()) {
                out.append(m_mask, i, cursor - i + 1);
                i = cursor;
                continue;
            }
        }
        if (m_mask[i + 1] == '-' && i + 2 < m_mask.size() && m_mask[i + 2] == 'c') {
            out.append("%%-c");
            i += 2;
            continue;
        }
        if (isFilenameTokenChar(m_mask[i + 1])) {
            out.append("%%");
            out.push_back(m_mask[i + 1]);
            ++i;
            continue;
        }
        out.push_back('%');
        out.push_back(m_mask[i + 1]);
        ++i;
    }
    return out;
}

std::string RenameMask::substituteDates(const ege::DateTime& when, size_t sequenceNumber) const {
    if (!isValid()) return {};

    std::string out;
    out.reserve(m_mask.size() + 16);

    for (size_t i = 0; i < m_mask.size(); ++i) {
        const char c = m_mask[i];
        if (c != '%') {
            out.push_back(c);
            continue;
        }
        size_t seqEnd = 0;
        int seqWidth = 1;
        if (parseSequenceToken(m_mask, i, seqEnd, seqWidth)) {
            out.append(formatSequence(sequenceNumber, seqWidth));
            i = seqEnd;
            continue;
        }
        if (m_mask[i + 1] == '%') {
            out.push_back('%');
            ++i;
            continue;
        }
        if (m_mask[i + 1] == '-' && i + 2 < m_mask.size() && m_mask[i + 2] == 'c') {
            out.append("%-c");
            i += 2;
            continue;
        }
        if (isFilenameTokenChar(m_mask[i + 1])) {
            out.push_back('%');
            out.push_back(m_mask[i + 1]);
            ++i;
            continue;
        }
        if (when.isValid()) {
            bool known = false;
            out.append(formatDateToken(m_mask[i + 1], when, &known));
        }
        ++i;
    }
    return out;
}

std::string RenameMask::preview(const ege::DateTime& when,
                                const std::string& originalFileName,
                                size_t sequenceNumber) const {
    if (!isValid()) return {};
    if (m_requiresDate && !when.isValid()) return {};

    const std::string fname = ege::fileNameOf(originalFileName);
    const size_t dot = fname.find_last_of('.');
    const std::string exactExt = (dot != std::string::npos && dot > 0 && dot + 1 < fname.size())
        ? fname.substr(dot + 1) : std::string{};

    std::string out = substituteDates(when, sequenceNumber);
    out = ege::replaceAll(out, "%f", ege::completeBaseNameOf(originalFileName));
    out = ege::replaceAll(out, "%e", exactExt);
    out = ege::replaceAll(out, "%-c", "");
    out = ege::replaceAll(out, "%c", "");
    return out;
}

std::vector<std::string> RenameMask::describeTokens() {
    return {
        ege::tr("RenameMask", "%Y — year (2026)"),
        ege::tr("RenameMask", "%y — year (26)"),
        ege::tr("RenameMask", "%m — month"),
        ege::tr("RenameMask", "%d — day"),
        ege::tr("RenameMask", "%H — hour"),
        ege::tr("RenameMask", "%M — minute"),
        ege::tr("RenameMask", "%S — second"),
        ege::tr("RenameMask", "%03n — sequential number in gallery order"),
        ege::tr("RenameMask", "%f — original name"),
        ege::tr("RenameMask", "%e — extension"),
        ege::tr("RenameMask", "%-c — number, if a name repeats"),
    };
}
