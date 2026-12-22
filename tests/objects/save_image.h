// The save data singleton (src/game/app/save_data.h) written out in the 3DS layout (tests/objects/block_image.h), for
// startup_boot.py's comparison: what 0x004C3914 writes of the block, the two words at 0x00711DE8, the CRC table and its
// flag, and the global random generator's state.
#ifndef ALBW_TESTS_OBJECTS_SAVE_IMAGE_H
#define ALBW_TESTS_OBJECTS_SAVE_IMAGE_H

#include <cstdint>

#include "block_image.h"
#include "game/app/save_data.h"
#include "game/common/crc_table.h"
#include "game/sead/random.h"
#include "sound_image.h"

namespace objtest {
namespace save_image {

using W = BlockImage::Writer;

constexpr uint32_t kInstance = 0x00711DE8;   // the singleton and its disposer
constexpr uint32_t kCrcTable = 0x0079D790;
constexpr uint32_t kCrcReady = 0x00714E80;

inline void instanceWords(BlockImage& img) {
    W w = img.at(kInstance);
    w.ptr(0, albw::SaveData::sInstance);
    w.ptr(4, albw::SaveData::sSingletonDisposer_);
}

inline void entry(W w, const albw::SaveEntry40& e) {
    for (uint32_t i = 0; i < 12; ++i)
        w.u32(4 * i, e.words[i]);
}

// Everything 0x004C4268 writes of the singleton.
inline void save(BlockImage& img, const albw::SaveData& s) {
    W w = img.block(&s);
    sound_image::disposer(w, 0x006F8040, s);
    w.ptr(0x10, s.thread);
    for (uint32_t k = 0; k < 3; ++k)
        img.name(&s.files.slots[k], w.address() + 0x9CC + 0x1604 * k);
    w.ptr(0x14, s.current);
    for (uint32_t i = 0; i < 32; ++i)
        entry(w.sub(0x18 + 0x40 * i), s.entries[i]);
    for (uint32_t i = 0; i < 4; ++i)
        w.u8(0x9B8 + i, s.m9B8[i]);
    w.u32(0x9BC, s.currentIndex);
    w.u32(0x9C0, s.m9C0);
    w.u8(0x9C4, s.m9C4);
    w.u32(0x9C8, s.m9C8);
    for (uint32_t k = 0; k < 3; ++k) {
        const albw::SaveSlot& slot = s.files.slots[k];
        W o = w.sub(0x9CC + 0x1604 * k);
        o.bytes(0x40, slot.m40, sizeof slot.m40);
        for (uint32_t i = 0; i < 6; ++i)
            o.u32(0x26C + 4 * i, slot.m26C[i]);
        for (uint32_t i = 0; i < 32; ++i)
            entry(o.sub(0x560 + 0x40 * i), slot.entries[i]);
    }
    for (uint32_t i = 0; i < 3; ++i)
        w.u32(0x9CC + 0x440C + 4 * i, s.files.m440C[i]);
}

inline void crcTable(BlockImage& img) {
    img.at(kCrcTable).bytes(0, albw::gCrcTable, sizeof albw::gCrcTable);
    img.at(kCrcReady).u8(0, albw::gCrcTableReady);
}

inline void random(BlockImage& img) {
    const sead::GlobalRandom* r = sead::GlobalRandom::sInstance;
    W w = img.block(r);
    for (uint32_t i = 0; i < 4; ++i)
        w.u32(4 * i, r->state[i]);
}

}  // namespace save_image
}  // namespace objtest

#endif
