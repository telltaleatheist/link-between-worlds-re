// The game's graphics memory allocator: the singleton main makes first (0x00101E00) and hands to the framework, which
// the GPU layer asks for main memory and VRAM. VRAM is kept as bookkeeping (decision #848): regions of 3DS addresses
// in the two banks, never host memory (docs/native-objects.md, "The start-up"). The binary has no type names; these
// names are ours.
#ifndef ALBW_GAME_GRAPHICS_GX_ALLOCATOR_H
#define ALBW_GAME_GRAPHICS_GX_ALLOCATOR_H

#include <cstdint>

#include <map>

#include "game/graphics/gpu_memory.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {

// A region of VRAM, handed out from its start: 0x14 bytes on the 3DS, each made with `new` in the current heap.
struct VramRegion {
    static constexpr uint32_t k3dsSize = 0x14;
    uint32_t base = 0;     // +0x00: its first 3DS address
    uint32_t size = 0;     // +0x04
    uint32_t cursor = 0;   // +0x08: the next address to give
    uint32_t mark = 0;     // +0x0C: a cursor saved by 0x001063C0
    // +0x10: 0 inside bank A, 1 inside bank B, 2 otherwise. 0x0010A714 leaves it as the heap's memory was; ours, 0.
    uint8_t bank = 0;
};

// The signed rounding up to 128 bytes the VRAM code repeats inline: (v + 127) / 128 * 128 for v >= 0 and
// (v - 127) / 128 * 128 below, divided as signed 32-bit numbers (the runtime's division, 0x001104E4).
uint32_t vramAlign128(uint32_t v);

class GxAllocator : public gpu::MemoryHooks {
public:
    static constexpr uint32_t k3dsSize = 0x2C;

    static GxAllocator* sInstance;                                // 0x0070BB50
    static sead::SingletonDisposer<GxAllocator>* sSingletonDisposer_;   // 0x0070BB54
    // 0x00101E00: made once in `heap` (the current heap when null), its regions in the current heap.
    static GxAllocator* createInstance(sead::Heap* heap);
    // What the singleton disposer's destructor (0x001B7BD4) does past its check: the destructor below, then the
    // instance cleared. Not ported, stops the program.
    static void deleteSingleton_();

    // 0x00103D30, run once the disposer is made: a region over each bank, from its start.
    GxAllocator(sead::Heap* disposerHeap, uint32_t address3ds);
    // 0x001B7D38 (vtable 0x006CEEFC, slot +0x10): both regions deleted. Not ported, stops the program.
    virtual ~GxAllocator();
    GxAllocator(const GxAllocator&) = delete;
    GxAllocator& operator=(const GxAllocator&) = delete;

    // The vtable's slots +0x08 and +0x0C: what the GPU manager's memory hooks (0x0049663C, 0x00496074) call. `kind`
    // picks the alignment (0x100: 4, 0x102: 0x20, 0x103: 0xC0, 0x104 and 0x105: 0x10, any other 0x80); `type` the memory:
    // main memory (0x10000) from the framework's heap (+0x28) or the current one, or a VRAM bank (0x20000, 0x30000) from
    // its current region's cursor; 0 for anything else.
    bool hasAllocate() const override { return true; }
    bool hasFree() const override { return true; }
    // The tests' view of every call the manager makes on the hooks, in order (null in the game).
    struct Observer {
        virtual void allocated(uint32_t type, uint32_t kind, uint32_t id, uint32_t size, uint32_t answer) = 0;
        virtual void freed(uint32_t type, uint32_t kind, uint32_t id, uint32_t address) = 0;
    };
    static Observer* observer;
    uint32_t allocate(uint32_t type, uint32_t kind, uint32_t id, uint32_t size) override;   // 0x001B7C24
    // Main memory back to its heap (0x001B79E8, 0x0058FA08); anything else is not freed. FIX (A): only an address this
    // allocator gave is known to the port, any other is left alone (docs/fixes.md).
    void free(uint32_t type, uint32_t kind, uint32_t id, uint32_t address) override;

    // 0x001B79FC: `size` bytes of VRAM aligned to `alignment` from the current region of bank A (`prefer` 0 first), of
    // bank B (1 first) or of the one with more room (any other); main memory as allocate's when neither has room, 0
    // for a size of 0 or less. The answer is a 3DS address.
    uint32_t allocateVram(uint32_t size, uint32_t alignment, uint32_t prefer);
    // Whether `size` bytes fit in the current region of either bank (0x00529744), of bank A (0x00529808) or of bank B
    // (0x00529874), from its cursor rounded up to `alignment` as the original rounds (signed).
    bool hasVramRoom(uint32_t size, int32_t alignment) const;
    bool hasVramRoomA(uint32_t size, int32_t alignment) const;
    bool hasVramRoomB(uint32_t size, int32_t alignment) const;

private:
    uint32_t allocateMemory(uint32_t type, uint32_t kind, uint32_t size);
    uint32_t allocateMain(uint32_t size, int32_t alignment);

public:

    uint8_t m04 = 0;                                          // +0x04
    sead::SingletonDisposer<GxAllocator> singletonDisposer;   // +0x08
    VramRegion* vramA = nullptr;                              // +0x18: bank A, 0x1F000000 on
    VramRegion* vramB = nullptr;                              // +0x1C: bank B, 0x1F300000 on
    VramRegion* currentA = nullptr;                           // +0x20: where bank A's allocations come from
    VramRegion* currentB = nullptr;                           // +0x24
    // +0x28: main memory's, set by main around the GPU's start. 0x00103D30 leaves it as the heap's memory was; main
    // writes it before anything reads it.
    sead::Heap* fcramHeap = nullptr;

private:
    std::map<uint32_t, void*> mainBlocks_;   // the 3DS address of each main-memory block given, and the block
};

// One of VramSlots' seven slots (0x10 bytes; 0x0010A714): two empty regions made in the current heap.
struct VramSlot {
    VramSlot();
    VramRegion* a;           // +0x00
    VramRegion* b;           // +0x04
    int32_t m08 = -1;        // +0x08
    uint8_t m0C = 0;         // +0x0C
    uint8_t m0D = 0;         // +0x0D
};

// Seven slots of VRAM (0x74 bytes), made by the resource root (0x00103E9C): slot 0 takes the rest of each bank's
// region, and the allocator's current regions become slot 0's.
class VramSlots {
public:
    static constexpr uint32_t k3dsSize = 0x74;
    VramSlots();   // 0x001063C0

    // 0x0010A574 (into slot 0's a) and 0x0010A644 (into its b), the same code: `size` bytes taken from `from`
    // at its cursor rounded up to 128, a region of their own. Nothing for a size of 0 or less.
    void carveA(VramRegion* from, int32_t size);
    void carveB(VramRegion* from, int32_t size);

    // 0x001339A4: from the current slot up to `level`, each slot's two regions given what the slot before it has free
    // (its cursors saved), the last one current, its regions the allocator's. Nothing for 0 or a level already open.
    void push(int32_t level);
    // 0x00133C7C: slot `level`'s regions emptied, the slot before it current, its regions' saved cursors put back and the
    // regions made the allocator's. Nothing for 0 or a level not open.
    void pop(int32_t level);
    // The slot at `i`, or slot 0 when i is outside 0..6.
    VramSlot& slot(int32_t i) { return slots[uint32_t(i) < 7 ? i : 0]; }

    VramSlot slots[7];       // +0x00
    int32_t current = 0;     // +0x70
};

}  // namespace albw

#endif
