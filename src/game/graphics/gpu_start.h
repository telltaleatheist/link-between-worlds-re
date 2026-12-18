// The GPU manager's start (0x006006B0, reached through 0x004966A4), decompiled by hand: the manager object cleared, the
// memory hooks set, the 0x30FC bytes the driver's objects are in, the objects the game makes in it (the record list, the
// render-state table, the three-part object of 0x005FE8B4, the state words of 0x005FEDF4), the first block with its
// cursor and end, the GPU service and the first record. What really talks to the GPU (the service, the registers, the
// objects' contents) is the GpuDriver's (gpu_memory.h); the sizes, the order and the failures of the allocations are the
// game's, here. The binary has no type names: these names are ours.
#ifndef ALBW_GAME_GRAPHICS_GPU_START_H
#define ALBW_GAME_GRAPHICS_GPU_START_H

#include <cstdint>

#include "game/graphics/gpu_memory.h"

namespace albw {
namespace gpu {

// What the start keeps of the objects it makes in the 0x30FC bytes (0x007157A4 .. 0x007157D8): the 3DS addresses of the
// pieces, which the driver fills.
struct DriverObjects {
    uint32_t base = 0;            // 0x00714830: the 0x30FC bytes
    ListHead list;                // the record list's head, at the block + 0x868
    uint32_t renderTable = 0;     // the 0x348-byte table 0x005FEB58 made (its +0x800), 0 when there was no room
    bool renderTableMade = false;   // 0x007157DC
    uint32_t partA = 0;           // 0x005FE8B4's object: its first part (0x78 bytes)
    uint32_t partB = 0;           // its second (0x1CC bytes)
    uint32_t partC = 0;           // its third (0x9C bytes)
    bool partsMade = false;       // 0x007157D4
    uint32_t stateWords[4] = {0x1C00, 1, 0x42, 0};   // 0x005FEDF4's object (0x007157CC)
};

DriverObjects& driverObjects();

// 0x004966A4 and 0x006006B0: the manager started with the given memory hooks. False (0) when it was started already or
// when something could not be made, the first block's id released again.
bool startManager(MemoryHooks* hooks);

// 0x004966A4: the hooks object kept (0x00714FC0, which the buffers' makers ask) and the manager started with it.
bool startManagerWith(MemoryHooks* object);
MemoryHooks* hooksObject();   // 0x00714FC0

}  // namespace gpu
}  // namespace albw

#endif
