// sead's strings, as far as the start-up uses them.
#ifndef ALBW_GAME_SEAD_SAFE_STRING_H
#define ALBW_GAME_SEAD_SAFE_STRING_H

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace sead {

// sead::SafeString (vtable 0x006F5988): a pointer to text. Its one virtual the start-up calls, assureTerminationImpl_
// (slot +0x08, 0x006916EC), does nothing for it.
class SafeString {
public:
    static constexpr int32_t kMaximumLength = 0x40000;
    static constexpr uint32_t k3dsSize = 8;   // the vtable and the pointer

    SafeString() : str(cNullChar) {}
    SafeString(const char* str_) : str(str_) {}   // implicit, as sead's own
    const char* cstr() const { return str; }

    // Slot +0x08 (0x006916EC): a plain SafeString has nothing to make sure of. Where the original calls the slot on
    // a string that may be a FixedSafeString, ours calls this and that class's own.
    void assureTermination() const {}

    // The length the inlined copies count: up to kMaximumLength characters; a text longer than that counts as empty
    // (0x0010D3F0, 0x0010D78C, 0x0010CAE0, 0x0010D638).
    int32_t calcLength() const {
        for (int32_t i = 0; i <= kMaximumLength; ++i)
            if (str[i] == '\0')
                return i;
        return 0;
    }
    // operator==, inlined in 0x0010D638: the same pointer, or the same characters up to the end of both. Texts that
    // agree for more than kMaximumLength characters count as different.
    bool isEqual(const SafeString& other) const {
        if (str == other.str)
            return true;
        for (int32_t i = 0; i <= kMaximumLength; ++i) {
            if (str[i] != other.str[i])
                return false;
            if (str[i] == '\0')
                return true;
        }
        return false;
    }

    static const char cNullChar[1];          // 0x006A8AFC
    static const SafeString cEmptyString;    // 0x00725974, set by the static initializer 0x005CB7A0 to its own
                                             // empty text (0x005CB814), so its pointer is not cNullChar's

    const char* str;   // +0x04
};

// sead::FixedSafeString<N> (vtable 0x006F5BF8, through BufferedSafeString 0x006F6BB8): N characters kept in the object
// (+0x04 points at them, +0x08 holds N, the characters from +0x0C). A new one has its first and last bytes zero.
template <int32_t N>
class FixedSafeString {
public:
    FixedSafeString() {
        buffer[N - 1] = '\0';
        buffer[0] = '\0';
    }
    const char* cstr() const { return buffer; }

    // Slot +0x08 (0x00691BD0): the last byte of the buffer made a zero.
    void assureTermination() { buffer[N - 1] = '\0'; }

    // copy(), inlined at each use: at most N - 1 characters, then a terminating zero.
    void copy(const SafeString& src) {
        int32_t length = src.calcLength();
        if (N <= length)
            length = N - 1;
        std::memcpy(buffer, src.cstr(), static_cast<std::size_t>(length));   // 0x0010E3C4
        buffer[length] = '\0';
    }

    // 0x00689894 (sead::BufferedSafeString::copy): `length` characters of `src` (counted as calcLength does when
    // negative), at most N - 1, then a terminating zero; returns how many were copied.
    int32_t copy(const SafeString& src, int32_t length) {
        if (length < 0)
            length = src.calcLength();
        if (N <= length)
            length = N - 1;
        std::memcpy(buffer, src.cstr(), static_cast<std::size_t>(length));   // 0x0010E3C4
        buffer[length] = '\0';
        return length;
    }

    // The append inlined in 0x0019B064: `src` after this text, as much of it as leaves room for a terminating zero.
    // This string's slot +0x08 is called first.
    void append(const SafeString& src) {
        assureTermination();
        const int32_t at = SafeString(buffer).calcLength();
        int32_t length = src.calcLength();
        if (N - at <= length)
            length = N - at - 1;
        if (length <= 0)
            return;
        std::memcpy(buffer + at, src.cstr(), static_cast<std::size_t>(length));   // 0x0010E3C4
        buffer[at + length] = '\0';
    }

    // 0x00689928 (sead::BufferedSafeString::append): `length` characters of `src` (counted as calcLength does when
    // negative) after this text, as many as leave room for a terminating zero; returns how many were added. Both
    // strings' slot +0x08 is called first, so `src`'s last byte is made a zero too.
    template <int32_t M>
    int32_t append(FixedSafeString<M>& src, int32_t length) {
        assureTermination();
        const int32_t at = SafeString(buffer).calcLength();
        if (length < 0) {
            src.assureTermination();
            length = SafeString(src.buffer).calcLength();
        }
        if (N - at <= length)
            length = N - at - 1;
        if (length <= 0)
            return 0;
        src.assureTermination();
        std::memcpy(buffer + at, src.buffer, static_cast<std::size_t>(length));   // 0x0010E3C4
        buffer[at + length] = '\0';
        return length;
    }

    // The same with a plain SafeString, whose slot +0x08 does nothing.
    int32_t append(const SafeString& src, int32_t length) {
        assureTermination();
        const int32_t at = SafeString(buffer).calcLength();
        if (length < 0)
            length = src.calcLength();
        if (N - at <= length)
            length = N - at - 1;
        if (length <= 0)
            return 0;
        std::memcpy(buffer + at, src.cstr(), static_cast<std::size_t>(length));   // 0x0010E3C4
        buffer[at + length] = '\0';
        return length;
    }

    char buffer[N];   // +0x0C
};

// sead's FormatFixedSafeString<N> as 0x00689650 builds it for N = 256 (vtable 0x006F6FAC): a fixed string whose
// text is the formatted arguments. The C runtime's vsnprintf (0x0010013C) is the host's (FIX (A), docs/fixes.md);
// when it reports an error or a text that did not fit, the last byte is made a zero, as 0x00111A20 does.
template <int32_t N>
class FormatFixedSafeString : public FixedSafeString<N> {
public:
    FormatFixedSafeString() = default;
#if defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    explicit FormatFixedSafeString(const char* format_, ...) {
        va_list args;
        va_start(args, format_);
        vformat(format_, args);
        va_end(args);
    }
#if defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    void format(const char* format_, ...) {
        va_list args;
        va_start(args, format_);
        vformat(format_, args);
        va_end(args);
    }

private:
    void vformat(const char* format_, va_list args) {   // 0x00111A20
        int32_t written = std::vsnprintf(this->buffer, static_cast<std::size_t>(N), format_, args);
        if (written < 0 || written >= N)
            this->buffer[N - 1] = '\0';
    }
};

// sead::BufferedSafeString as the functions that take one see it: the characters (+0x04) and how many there are
// (+0x08), here over a FixedSafeString's buffer.
class BufferedSafeString {
public:
    template <int32_t N>
    explicit BufferedSafeString(FixedSafeString<N>& s) : buffer(s.buffer), size(N) {}
    const char* cstr() const { return buffer; }

    // Slot +0x08 of a FixedSafeString (0x00691BD0): the last byte made a zero.
    void assureTermination() { buffer[size - 1] = '\0'; }
    // 0x004994B0: the text formatted from `format_` and what follows. The C runtime's vsnprintf (0x0010013C) is the
    // host's (FIX (A)); on an error or a text that did not fit, the last byte is made a zero. The game passes names
    // as the format, so this takes no printf attribute.
    void format(const char* format_, ...);
    // 0x0049940C: the same appended after the text there is (counted as SafeString::calcLength counts, after the
    // last byte is made a zero); returns the length it makes, as the original does.
    int32_t appendWithFormat(const char* format_, ...);

    char* buffer;   // +0x04
    int32_t size;   // +0x08
};

// 0x00691568: the index of the last place in `haystack` where `needle` starts, or -1 when there is none. An empty
// needle is found at the end. Both strings are made sure of their end first.
int32_t rfind(const SafeString& haystack, const SafeString& needle);
// 0x006919D8: the index of the first place in `haystack` where `needle` starts, or -1 when there is none. An empty
// needle is found at 0.
int32_t findIndex(const SafeString& haystack, const SafeString& needle);
// 0x006916F0 (sead's SafeString::include): whether `needle` is somewhere in `str`, looked for as findIndex looks.
bool include(const SafeString& str, const SafeString& needle);

// 0x0049B570: the text after the last '.' of `path`, put in `out` (cut to fit), when no '/' follows that dot. Returns
// false, and leaves `out` empty, when there is no dot or a '/' follows it.
bool splitExtension(FixedSafeString<32>& out, const SafeString& path);

// 0x0049B1BC: the text before the first ':' of `path` (a file device's drive), put in `out` (cut to fit). Returns
// false, and leaves `out` empty, when there is no ':'.
bool getDrive(FixedSafeString<32>& out, const SafeString& path);
// 0x0049B2D0: `path` after its first "://", or all of it when it has none, put in `out` (cut to fit).
void removeDrive(FixedSafeString<256>& out, const SafeString& path);

}  // namespace sead

#endif
