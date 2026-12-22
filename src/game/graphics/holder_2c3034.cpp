// The screen buffer holder (holder_2c3034.h), decompiled by hand.
#include "game/graphics/holder_2c3034.h"

#include <cstring>
#include <new>

#include "crt/arm_memcpy.h"
#include "game/common/not_ported.h"
#include "game/graphics/gx_allocator.h"
#include "game/graphics/state_commands.h"
#include "game/graphics/viewport.h"
#include "game/sead/heap.h"

namespace albw {
namespace display {

namespace {

// Where the original builds its list: 0x584 bytes of its stack, outside the FCRAM.
constexpr uint32_t kStackList3ds = 0x0FFFF000;

}  // namespace

Holder2C3034* Holder2C3034::sInstance;
sead::SingletonDisposer<Holder2C3034>* Holder2C3034::sSingletonDisposer_;
int32_t Holder2C3034::sWords[2] = {-1, -1};
uint32_t Holder2C3034::sWords2[2] = {0, 0};
uint32_t Holder2C3034::sWidth = 0xF0;
uint32_t Holder2C3034::sHeight = 0x190;

// 0x002C3034
Holder2C3034* Holder2C3034::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Holder2C3034));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        Holder2C3034* h = new (block) Holder2C3034(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &h->singletonDisposer;
        sInstance = h;
    }
    return sInstance;
}

// 0x002C30B4
void Holder2C3034::deleteSingleton_() { sInstance = nullptr; }

// 0x002C2FFC
void Holder2C3034::endFrame() {
    for (sead::ListNode* n = list.front(); n != list.end(); n = n->next)
        static_cast<sead::TListNode<Holder2C3034Entry>*>(n)->data->frameEnded(true);
}

// 0x002C3304. The list is the shader holder's fixed part (0x003CBF44) up to its twelve entries, padded and ended; the
// mode's commands come from 0x003CB2E0, which enters 0x003CB2EC, the same code as 0x003CD000.
Holder2C3034::Holder2C3034(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {
    GxAllocator* const gx = GxAllocator::sInstance;   // 0x0070BB50
    if (!gx)   // FIX (A): docs/fixes.md
        originalFaults(0x002C335C, "no graphics allocator: its slot +0x08 read through null");
    vram = gx->allocate(0x30000, 0x101, 0, sWidth * 2 * sHeight);   // slot +0x08 (0x001B7C24)

    uint32_t list_[0x584 / 4];
    uint32_t* const start = list_;
    uint32_t* out = fixedCommands(start, 0, 3);
    out[0] = 0;
    out[1] = 0x000F0201;
    out[2] = 0;
    out[3] = 0x000F0202;
    uint32_t* const block = out + 4;
    std::memset(block, 0, 0x98);   // 0x00110490
    block[1] = 0x823F0203;
    uint32_t* entry = block + 0x98 / 4;
    for (uint32_t i = 0; i < 12; ++i) {
        entry[0] = i;
        entry[1] = 0x803F0232;
        entry[2] = entry[3] = entry[4] = entry[5] = 0;
        entry += 6;
    }
    out = padList(start, entry, 8);
    out = endCommands(out, true);   // 0x003CC030
    commandWords = uint32_t(out - start);
    const uint32_t bytes = commandWords * 4;
    void* copy = sead::tryAllocFromCurrentHeap(bytes, 0x10, bytes);   // 0x0058FAAC
    if (!copy)   // FIX (A): docs/fixes.md
        originalFaults(crt::memcpyFirstAccess(0, kStackList3ds, bytes), "no room for the holder's command list: copied into null");
    commands = static_cast<uint32_t*>(copy);
    std::memcpy(commands, start, bytes);   // 0x0010E3C4
}

}  // namespace display
}  // namespace albw
