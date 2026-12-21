// The C library's string compares and bounded format (c_string.h).
#include "game/crt/c_string.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace albw {

// 0x0010FBAC
int32_t gameStrcmp(const char* a, const char* b) { return std::strcmp(a, b); }

// 0x0011629C
int32_t gameStrncmp(const char* a, const char* b, uint32_t n) { return std::strncmp(a, b, n); }

// 0x003E6AA8
int32_t boundedFormat(char* out, uint32_t capacity, uint32_t limit, const char* format, ...) {
    const uint32_t most = limit + 1;
    if (capacity > most)
        capacity = most;
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(out, capacity, format, args);   // 0x0010013C, the host's
    va_end(args);
    return written;
}

}  // namespace albw
