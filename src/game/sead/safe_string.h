// sead's strings, as far as the start-up uses them.
#ifndef ALBW_GAME_SEAD_SAFE_STRING_H
#define ALBW_GAME_SEAD_SAFE_STRING_H

#include <cstdint>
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

    // copy(), inlined at each use: at most N - 1 characters, then a terminating zero.
    void copy(const SafeString& src) {
        int32_t length = src.calcLength();
        if (N <= length)
            length = N - 1;
        std::memcpy(buffer, src.cstr(), static_cast<std::size_t>(length));   // 0x0010E3C4
        buffer[length] = '\0';
    }

    char buffer[N];   // +0x0C
};

}  // namespace sead

#endif
