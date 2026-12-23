// A stage's collision file as a resource (0xE8 bytes on the 3DS, vtable 0x006F0EF4), as far as its letting go. The game loads it
// with the stage; its maker and what reads it are not ported.
#ifndef ALBW_GAME_COLLISION_COLLISION_FILE_H
#define ALBW_GAME_COLLISION_COLLISION_FILE_H

#include <cstdint>

#include "game/sead/resource_mgr.h"

namespace albw {

class CollisionFile : public sead::NamedResource {
public:
    static constexpr uint32_t k3dsSize = 0xE8;

    void create_(uint8_t* bytes, uint32_t size, sead::Heap* heap) override;   // 0x004331F4: not ported, stops the program
    void letGo() override;   // 0x004331CC: the file's first four words as they were read

    uint8_t* file = nullptr;    // +0xB4
    uint32_t offsets[4] = {};   // +0xB8: where its four parts are, as read: 0x004331F4 makes addresses of the file's own
};

}  // namespace albw

#endif
