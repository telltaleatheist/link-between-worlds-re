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

}  // namespace albw
