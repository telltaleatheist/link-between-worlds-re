// A collision file's bytes, read no further than its end.
#ifndef ALBW_GAME_COLLISION_FILE_BYTES_H
#define ALBW_GAME_COLLISION_FILE_BYTES_H

#include <cstdint>
#include <cstring>

#include "game/common/not_ported.h"

namespace albw {

// The places of a file's parts, and of what lies in them, are the file's own words, so any of them may lie outside it.
struct FileBytes {
    const uint8_t* bytes;
    uint32_t size;

    // `count` bytes at `offset`, which the instruction at `at` reads.
    const uint8_t* get(uint64_t offset, uint32_t count, uint32_t at) const {
        if (!bytes || offset + count > size)   // FIX (A): docs/fixes.md
            originalFaults(at, "a collision file that ends before what is read of it");
        return bytes + offset;
    }
    template <class T>
    T read(uint64_t offset, uint32_t at) const {
        T value;
        std::memcpy(&value, get(offset, sizeof value, at), sizeof value);
        return value;
    }
    void vector(float out[3], uint64_t offset, uint32_t at) const { std::memcpy(out, get(offset, 12, at), 12); }
};

}  // namespace albw

#endif
