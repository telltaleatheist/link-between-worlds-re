// The save data singleton, decompiled by hand (game/app/save_data.h).
#include "game/app/save_data.h"

#include <new>

#include "game/common/crc_table.h"
#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/sdk/ctr_host.h"
#include "game/sead/heap.h"
#include "game/sead/random.h"

namespace albw {

SaveData* SaveData::sInstance;
sead::SingletonDisposer<SaveData>* SaveData::sSingletonDisposer_;

// 0x004C3914
SaveData* SaveData::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(SaveData));
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        SaveData* save = new (block) SaveData(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = save;
        sInstance = save;
    }
    return sInstance;
}

// 0x004C3DC0
void SaveData::deleteSingleton_() {
    sInstance = nullptr;
}

// 0x00320B3C
void SaveEntry40::init() {
    for (uint32_t& w : words)
        w = 0;
}

// 0x004E9534
void SaveSlot::init() {
    mem_clear(m40, sizeof(m40));
    for (uint32_t& w : m26C)
        w = 0;
    for (SaveEntry40& e : entries)
        e.init();
}

// 0x00293C24
void SaveFiles::init() {
    for (SaveSlot& s : slots)
        s.init();
    for (uint32_t& w : m440C)
        w = 0;
}

// 0x004C4268
SaveData::SaveData(sead::Heap* disposerHeap, uint32_t address3ds)
    : sead::SingletonDisposer<SaveData>(disposerHeap, address3ds) {
    m10 = 0;
    current = nullptr;
    for (SaveEntry40& e : entries)
        e.init();
    for (uint8_t& b : m9B8)
        b = 0;
    currentIndex = 0;
    m9C0 = 0;
    m9C4 = 0;
    m9C8 = 0;
    files.init();
    buildCrcTable();
    nn::os::GetSystemTick();   // into a stack value, overwritten by the next read
    const uint64_t tick = nn::os::GetSystemTick();
    sead::GlobalRandom* random = sead::GlobalRandom::instance();
    if (!random)
        originalFaults(0x0049BB9C, "no global random generator: its state is stored through null");
    random->init(static_cast<uint32_t>(tick), 0x67, static_cast<uint32_t>(tick >> 32), 0x11);
    current = &files.slots[currentIndex];
}

}  // namespace albw
