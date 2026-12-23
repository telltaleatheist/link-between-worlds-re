// A stage's collision file as a resource (collision_file.h).
#include "game/collision/collision_file.h"

#include "game/common/not_ported.h"

namespace albw {

void CollisionFile::create_(uint8_t*, uint32_t, sead::Heap*) { notPorted(0x004331F4); }

// 0x004331CC
void CollisionFile::letGo() {
    if (!file)   // FIX (A): docs/fixes.md
        originalFaults(0x004331D4, "a collision file with no bytes: its first words written through null");
    for (uint32_t i = 0; i < 4; ++i)
        for (uint32_t b = 0; b < 4; ++b)
            file[4 * i + b] = uint8_t(offsets[i] >> (8 * b));
}

}  // namespace albw
