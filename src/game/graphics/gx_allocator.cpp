// The graphics memory allocator's start-up and the VRAM slots, decompiled by hand.
#include "game/graphics/gx_allocator.h"

#include <new>

#include "crt/arm_int.h"
#include "game/common/not_ported.h"
#include "game/sdk/gx.h"
#include "game/sead/heap.h"
#include "platform/gfx/record/draw_record.h"

namespace albw {

using nn::gx::kAreaVramA;
using nn::gx::kAreaVramB;
using nn::gx::kVramBStart;
using nn::gx::kVramStart;

GxAllocator* GxAllocator::sInstance;
sead::SingletonDisposer<GxAllocator>* GxAllocator::sSingletonDisposer_;

namespace {

// A region over a whole bank, as 0x00103D30 makes each (null when the current heap has no room).
VramRegion* newBankRegion(uint32_t base, uint32_t size) {
    void* block = sead::allocFromCurrentHeap(VramRegion::k3dsSize, sizeof(VramRegion));
    if (!block)
        return nullptr;
    VramRegion* r = new (block) VramRegion;
    r->base = base;
    r->size = size;
    r->cursor = base;
    r->mark = 0;
    const uint32_t last = r->base + r->size - 1;
    if (nn::gx::vramAreaEnd(kAreaVramA) >= last)
        r->bank = 0;
    else if (r->base < kVramBStart)
        r->bank = 2;
    else if (nn::gx::vramAreaEnd(kAreaVramB) >= last)
        r->bank = 1;
    else
        r->bank = 2;
    return r;
}

VramRegion* newEmptyRegion() {   // 0x0010A714's: four words cleared
    void* block = sead::allocFromCurrentHeap(VramRegion::k3dsSize, sizeof(VramRegion));
    return block ? new (block) VramRegion : nullptr;
}

// 0x0010A574 and 0x0010A644. `fault` is where the original writes through a null region.
void carve(VramRegion* into, VramRegion* from, int32_t size, uint32_t fault) {
    if (size <= 0)
        return;
    const uint32_t aligned = vramAlign128(from->cursor);
    from->cursor = aligned + uint32_t(size);
    if (!into)
        originalFaults(fault, "a VRAM slot without a region: its start is written through null");
    into->base = aligned;
    if (!aligned) {
        into->bank = 2;
        return;
    }
    into->size = uint32_t(size);
    into->cursor = aligned;
    into->mark = 0;
    const uint32_t last = into->base + into->size - 1;
    if (into->base >= kVramStart && nn::gx::vramAreaEnd(kAreaVramA) >= last)
        into->bank = 0;
    else if (into->base >= kVramBStart && last <= nn::gx::vramAreaEnd(kAreaVramB))
        into->bank = 1;
    else
        into->bank = 2;
}

// What 0x001063C0 does with each bank's region: its cursor saved, and the rest of it from the cursor rounded up.
int32_t restOf(VramRegion* r) {
    r->mark = r->cursor;
    const uint32_t aligned = vramAlign128(r->cursor);
    const uint32_t end = r->base + r->size;
    return int32_t(aligned < end ? end - aligned : 0);
}

// The room a region has from its cursor rounded up to `alignment`: (c + a - 1) / a * a for a cursor of 0 or more,
// (c - a + 1) / a * a below, divided as signed 32-bit numbers (0x001104E4); 0 when the rounded cursor is at or past the
// region's end.
uint32_t roomOf(const VramRegion* r, int32_t alignment, uint32_t faultAt) {
    if (!r)
        originalFaults(faultAt, "no current VRAM region: its cursor is read through null");
    const int32_t c = int32_t(r->cursor);
    const uint32_t a = uint32_t(alignment);
    const int32_t n = int32_t(c >= 0 ? r->cursor + a - 1u : r->cursor - a + 1u);
    const uint32_t rounded = uint32_t(albw_s32_divmod(n, alignment).quotient) * a;
    const uint32_t end = r->base + r->size;
    return rounded < end ? end - rounded : 0;
}

}  // namespace

// 0x00529744
bool GxAllocator::hasVramRoom(uint32_t size, int32_t alignment) const {
    const uint32_t roomA = roomOf(currentA, alignment, 0x0052975C);
    const uint32_t roomB = roomOf(currentB, alignment, 0x005297A4);
    return roomA >= size || roomB >= size;
}

// 0x00529808
bool GxAllocator::hasVramRoomA(uint32_t size, int32_t alignment) const {
    return roomOf(currentA, alignment, 0x00529818) >= size;
}

// 0x00529874
bool GxAllocator::hasVramRoomB(uint32_t size, int32_t alignment) const {
    return roomOf(currentB, alignment, 0x00529884) >= size;
}

uint32_t vramAlign128(uint32_t v) {
    const int32_t s = int32_t(v);
    const int32_t q = s >= 0 ? int32_t(v + 0x7F) / 0x80 : int32_t(v - 0x7F) / 0x80;
    return uint32_t(q) << 7;
}

// 0x00101E00
GxAllocator* GxAllocator::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(GxAllocator));
        if (!block)
            originalFaults(0x0010DA88, "no room for the graphics allocator: its disposer at 8 (0x0010DA7C)");
        GxAllocator* a = new (block) GxAllocator(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &a->singletonDisposer;
        sInstance = a;
    }
    return sInstance;
}

void GxAllocator::deleteSingleton_() {
    notPorted(0x001B7BD4);
}

// 0x00103D30
GxAllocator::GxAllocator(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds + 8) {
    const uint32_t sizeA = nn::gx::vramAreaSize(kAreaVramA);
    const uint32_t sizeB = nn::gx::vramAreaSize(kAreaVramB);
    vramA = newBankRegion(kVramStart, sizeA);
    vramB = newBankRegion(kVramBStart, sizeB);
    currentA = vramA;
    currentB = vramB;
}

GxAllocator::~GxAllocator() {
    notPorted(0x001B7D38);
}

// The signed rounding up the VRAM code repeats inline (0x001B7CF8, 0x001B7D14): (v + a - 1) / a * a for v >= 0 and
// (v - a + 1) / a * a below, as signed 32-bit numbers.
static uint32_t alignSigned(uint32_t v, uint32_t a) {
    const int32_t s = int32_t(v);
    const int32_t d = int32_t(a);
    const int32_t q = s >= 0 ? int32_t(v + a - 1) / d : int32_t(v - a + 1) / d;
    return uint32_t(q) * a;
}

// 0x001B7C24
GxAllocator::Observer* GxAllocator::observer = nullptr;

uint32_t GxAllocator::allocate(uint32_t type, uint32_t kind, uint32_t id, uint32_t size) {
    const uint32_t answer = allocateMemory(type, kind, size);
    if (observer)
        observer->allocated(type, kind, id, size, answer);
    return answer;
}

// The next `size` bytes of a region. VRAM is never freed: its cursor is put back, and what our renderer was told of the bytes is forgotten once
// they are given out again.
static uint32_t allocateFrom(VramRegion& region, uint32_t size, uint32_t alignment) {
    const uint32_t aligned = alignSigned(region.cursor, alignment);
    region.cursor = aligned + size;
    albw_gfx::record::tell_freed(aligned, size);
    albw_gfx::record::tell_freed(nn::gx::virtualToPhysical(aligned), size);   // where the GPU finds it
    return aligned;
}

uint32_t GxAllocator::allocateMemory(uint32_t type, uint32_t kind, uint32_t size) {
    uint32_t alignment = 0x80;
    switch (kind - 0x100) {
    case 0: alignment = 4; break;
    case 2: alignment = 0x20; break;
    case 3: alignment = 0xC0; break;
    case 4: case 5: alignment = 0x10; break;
    default: break;
    }
    if (type == nn::gx::kAreaFcram)
        return allocateMain(size, int32_t(alignment));
    VramRegion* region = type == kAreaVramA ? currentA : type == kAreaVramB ? currentB : nullptr;
    if (!region)
        return 0;
    return allocateFrom(*region, size, alignment);
}

// Main memory from the framework's heap or the current one: 0 for a size of 0 or less.
uint32_t GxAllocator::allocateMain(uint32_t size, int32_t alignment) {
    if (int32_t(size) <= 0)
        return 0;
    sead::Heap* heap = fcramHeap ? fcramHeap : sead::HeapMgr::getCurrentHeap();
    void* block = sead::allocFromHeap(size, heap, alignment, size);
    if (!block)
        return 0;
    const uint32_t address = sead::Heap::address3ds(block);
    mainBlocks_[address] = block;
    return address;
}

// 0x001B79FC
uint32_t GxAllocator::allocateVram(uint32_t size, uint32_t alignment, uint32_t prefer) {
    if (!currentA)
        originalFaults(0x001B7A18, "no bank A region: its cursor is read through null");
    const uint32_t alignedA = alignSigned(currentA->cursor, alignment);
    const uint32_t endA = currentA->size + currentA->base;
    const uint32_t roomA = alignedA < endA ? endA - alignedA : 0;
    if (!currentB)
        originalFaults(0x001B7A60, "no bank B region: its cursor is read through null");
    const uint32_t alignedB = alignSigned(currentB->cursor, alignment);
    const uint32_t endB = currentB->size + currentB->base;
    const uint32_t roomB = alignedB < endB ? endB - alignedB : 0;
    VramRegion* from = nullptr;
    if (prefer == 0)
        from = roomA >= size ? currentA : roomB >= size ? currentB : nullptr;
    else if (prefer == 1)
        from = roomB >= size ? currentB : roomA >= size ? currentA : nullptr;
    else if (roomA <= roomB)
        from = roomB >= size ? currentB : nullptr;
    else
        from = size <= roomA ? currentA : nullptr;
    if (!from)
        return allocateMain(size, int32_t(alignment));   // 0x0010CEE0
    return allocateFrom(*from, size, alignment);
}

// 0x001B79E8
void GxAllocator::free(uint32_t type, uint32_t kind, uint32_t id, uint32_t address) {
    if (observer)
        observer->freed(type, kind, id, address);
    if (type != nn::gx::kAreaFcram || address == 0)
        return;
    auto it = mainBlocks_.find(address);
    if (it == mainBlocks_.end())
        return;
    void* block = it->second;
    mainBlocks_.erase(it);
    sead::Heap* heap = sead::HeapMgr::findContainHeap(address);
    if (heap)
        heap->free(block);
}

// 0x0010A714
VramSlot::VramSlot() {
    a = newEmptyRegion();
    b = newEmptyRegion();
}

// 0x001063C0
VramSlots::VramSlots() {
    GxAllocator* g = GxAllocator::sInstance;
    if (!g)
        originalFaults(0x001063EC, "no graphics allocator: its bank A region is read through null");
    if (!g->vramA)
        originalFaults(0x001063F0, "the graphics allocator has no bank A region: its cursor is read through null");
    carveA(g->vramA, restOf(g->vramA));
    if (!g->vramB)
        originalFaults(0x00106448, "the graphics allocator has no bank B region: its cursor is read through null");
    carveB(g->vramB, restOf(g->vramB));
    current = 0;
    g->currentA = slots[0].a;
    g->currentB = slots[current < 7 ? current : 0].b;
}

void VramSlots::carveA(VramRegion* from, int32_t size) { carve(slots[0].a, from, size, 0x0010A5C4); }
void VramSlots::carveB(VramRegion* from, int32_t size) { carve(slots[0].b, from, size, 0x0010A694); }

// 0x001339A4
void VramSlots::push(int32_t level) {
    if (current >= level || level == 0)
        return;
    do {
        VramSlot& before = slot(current);
        ++current;
        VramSlot& next = slot(current);
        if (!before.a || !before.b)
            originalFaults(before.a ? 0x001339F8 : 0x001339EC, "a VRAM slot without a region: its cursor is read through null");
        const int32_t roomA = restOf(before.a), roomB = restOf(before.b);
        carve(next.a, before.a, roomA, 0x00133ADC);
        carve(next.b, before.b, roomB, 0x00133BA8);
    } while (current < level);
    GxAllocator* g = GxAllocator::sInstance;
    if (!g)
        originalFaults(0x00133C54, "no graphics allocator: its regions are written through null");
    g->currentA = slot(current).a;
    g->currentB = slot(current).b;
}

// 0x00133C7C
void VramSlots::pop(int32_t level) {
    if (level > current || level == 0)
        return;
    VramSlot& closed = slot(level);
    current = level - 1;
    VramSlot& open = slot(current);
    if (!closed.a || !closed.b || !open.a || !open.b)
        originalFaults(!closed.a ? 0x00133CA4 : !closed.b ? 0x00133CB4 : !open.a ? 0x00133CD8 : 0x00133CEC,
                       "a VRAM slot without a region: read through null");
    for (VramRegion* r : {closed.a, closed.b}) {
        r->cursor = r->base;
        r->mark = 0;
    }
    for (VramRegion* r : {open.a, open.b})
        if (r->mark != 0) {
            r->cursor = r->mark;
            r->mark = 0;
        }
    GxAllocator* g = GxAllocator::sInstance;
    if (!g)
        originalFaults(0x00133D14, "no graphics allocator: its regions are written through null");
    g->currentA = open.a;
    g->currentB = open.b;
}

}  // namespace albw
