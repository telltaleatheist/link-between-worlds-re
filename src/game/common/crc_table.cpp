// The game's CRC-32 lookup table, decompiled by hand (game/common/crc_table.h).
#include "game/common/crc_table.h"

namespace albw {

uint32_t gCrcTable[256];
uint8_t gCrcTableReady;

// 0x004A13D4
void buildCrcTable() {
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int k = 0; k < 8; ++k)
            c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        gCrcTable[i] = c;
    }
    gCrcTableReady = 1;
}

// 0x004A143C (its build of the table is 0x004A13D4's, inlined)
uint32_t crc32(const void* data, uint32_t size) {
    if (!gCrcTableReady)
        buildCrcTable();
    const uint8_t* p = static_cast<const uint8_t*>(data);
    uint32_t c = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < size; ++i)
        c = gCrcTable[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return ~c;
}

}  // namespace albw
