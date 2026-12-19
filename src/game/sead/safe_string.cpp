// sead's string constants.
#include "game/sead/safe_string.h"

namespace sead {

namespace {
const char kEmptyStringChars[1] = {'\0'};   // 0x005CB814
}  // namespace

const char SafeString::cNullChar[1] = {'\0'};
const SafeString SafeString::cEmptyString(kEmptyStringChars);

namespace {
// The compare loop inside 0x00691568: from the start of `at`, up to `length` characters, equal when the texts agree
// or both end together.
bool startsWithAt(const char* at, const char* needle, int32_t length) {
    if (at == needle)
        return true;
    for (int32_t i = 0; i < length && i <= SafeString::kMaximumLength; ++i) {
        const signed char a = static_cast<signed char>(at[i]);
        const signed char b = static_cast<signed char>(needle[i]);
        if (a == 0 && b == 0)
            return true;
        if (a == 0 || b == 0 || a != b)
            return false;
    }
    return true;
}
}  // namespace

// 0x00691568
int32_t rfind(const SafeString& haystack, const SafeString& needle) {
    haystack.assureTermination();
    const int32_t haystackLength = haystack.calcLength();
    needle.assureTermination();
    const int32_t needleLength = needle.calcLength();
    for (int32_t i = haystackLength - needleLength; i >= 0; --i)
        if (startsWithAt(haystack.cstr() + i, needle.cstr(), needleLength))
            return i;
    return -1;
}

// 0x006919D8
int32_t findIndex(const SafeString& haystack, const SafeString& needle) {
    haystack.assureTermination();
    const int32_t haystackLength = haystack.calcLength();
    needle.assureTermination();
    const int32_t needleLength = needle.calcLength();
    for (int32_t i = 0; i <= haystackLength - needleLength; ++i)
        if (startsWithAt(haystack.cstr() + i, needle.cstr(), needleLength))
            return i;
    return -1;
}

// 0x006916F0
bool include(const SafeString& str, const SafeString& needle) {
    str.assureTermination();
    const int32_t length = str.calcLength();
    needle.assureTermination();
    const int32_t needleLength = needle.calcLength();
    for (int32_t i = 0; i <= length - needleLength; ++i)
        if (startsWithAt(str.cstr() + i, needle.cstr(), needleLength))
            return true;
    return false;
}

// 0x004994B0
void BufferedSafeString::format(const char* format_, ...) {
    va_list args;
    va_start(args, format_);
    const int32_t written = std::vsnprintf(buffer, static_cast<std::size_t>(size), format_, args);
    va_end(args);
    if (written < 0 || written >= size)
        buffer[size - 1] = '\0';
}

// 0x0049940C
int32_t BufferedSafeString::appendWithFormat(const char* format_, ...) {
    assureTermination();
    const int32_t length = SafeString(buffer).calcLength();
    const int32_t room = size - length;
    va_list args;
    va_start(args, format_);
    int32_t written = std::vsnprintf(buffer + length, static_cast<std::size_t>(room), format_, args);
    va_end(args);
    if (written < 0 || written >= room) {
        buffer[length + room - 1] = '\0';
        written = room - 1;
    }
    return written + length;
}

namespace {
// The part of `path` from index `at` on, or the empty string when `at` is past the end (inlined in 0x0049B570).
SafeString tailFrom(const SafeString& path, int32_t length, int32_t at) {
    if (at >= 0 && length >= at)
        return SafeString(path.cstr() + at);
    return SafeString(SafeString::cEmptyString.cstr());
}
}  // namespace

// 0x0049B570. The dot is the literal at 0x0049B78C.
bool splitExtension(FixedSafeString<32>& out, const SafeString& path) {
    out.buffer[0] = '\0';
    const int32_t dot = rfind(path, SafeString("."));
    if (dot < 0)
        return false;
    path.assureTermination();
    const int32_t length = path.calcLength();
    SafeString fromDot = tailFrom(path, length, dot);
    fromDot.assureTermination();
    for (int32_t i = 0; i <= SafeString::kMaximumLength; ++i) {
        const signed char c = static_cast<signed char>(fromDot.cstr()[i]);
        if (c == 0)
            break;
        if (c == '/')
            return false;
    }
    path.assureTermination();
    const int32_t length2 = path.calcLength();
    SafeString extension = tailFrom(path, length2, dot + 1);
    out.copy(extension);
    return true;
}

// 0x0049B1BC. The colon is the literal at 0x0049B2C8.
bool getDrive(FixedSafeString<32>& out, const SafeString& path) {
    out.buffer[0] = '\0';
    const int32_t colon = findIndex(path, SafeString(":"));
    if (colon == -1)
        return false;
    out.copy(path, colon);
    return true;
}

// 0x0049B2D0. The separator is the literal at 0x0049B564. The copy into the cleared `out` is BufferedSafeString's
// copyAt(0, ...) inlined: nothing is written for an empty text, which leaves `out` as cleared.
void removeDrive(FixedSafeString<256>& out, const SafeString& path) {
    out.buffer[0] = '\0';
    const int32_t at = findIndex(path, SafeString("://"));
    if (at == -1) {
        out.copy(path);
        return;
    }
    path.assureTermination();
    out.copy(tailFrom(path, path.calcLength(), at + 3));
}

}  // namespace sead
