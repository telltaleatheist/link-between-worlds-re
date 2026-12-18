// The CRC-32 lookup table the game builds once (polynomial 0xEDB88320, reflected), its global at 0x0079D790.
#ifndef ALBW_GAME_COMMON_CRC_TABLE_H
#define ALBW_GAME_COMMON_CRC_TABLE_H

#include <cstdint>

namespace albw {

extern uint32_t gCrcTable[256];   // 0x0079D790
extern uint8_t gCrcTableReady;    // 0x00714E80

// 0x004A13D4: each entry is its index run through eight steps of the polynomial; then the flag set.
void buildCrcTable();

// 0x004A143C: the CRC-32 of `size` bytes (start and end inverted), the table built first when it is not yet.
uint32_t crc32(const void* data, uint32_t size);

}  // namespace albw

#endif
