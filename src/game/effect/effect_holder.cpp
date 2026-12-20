#include "game/effect/effect_holder.h"

#include <new>

#include "game/app/resource_root.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_resource.h"
#include "game/effect/effect_system.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/safe_string.h"

namespace albw {
namespace effect {

EffectHolder* EffectHolder::sInstance = nullptr;
sead::SingletonDisposer<EffectHolder>* EffectHolder::sSingletonDisposer_ = nullptr;

namespace {

// The configuration's counts are rounded up to a power of two (each a loop from bit 31 down to the highest set bit).
int32_t roundUpPow2(uint32_t v) {
    int32_t bit = 31;
    for (uint32_t mask = 0x80000000u; mask && !(v & mask); mask >>= 1)
        --bit;
    const uint32_t low = 1u << (uint32_t(bit) & 31u);
    return low == v ? int32_t(v) : int32_t(1u << (uint32_t(bit + 1) & 31u));
}

// 0x00694FC0: which pool each of the twelve slots uses.
constexpr uint32_t kPoolOf[12] = {0, 0, 0, 0, 0, 1, 2, 3, 0, 0, 0, 0};

}  // namespace

// 0x002E361C
void holderSlotHandler() { notPorted(0x002E361C); }

void (*EffectHolder::sStart)(EffectHolder* holder) = EffectHolder::start;

// 0x002E32DC
void EffectHolder::start(EffectHolder* holder) {
    static const sead::SafeString kName("Effect/JackAll");   // 0x0070A528, made once behind the guard 0x0070A520
    if (!holder->system)
        originalFaults(0x002E3344, "no effect system: its table is read through null");
    const uint8_t* const table = holder->system->table;
    if (!table)
        originalFaults(0x002E334C, "no effect system table: read through null");
    const uint32_t first = uint32_t(table[0]) | uint32_t(table[1]) << 8 | uint32_t(table[2]) << 16 |
                           uint32_t(table[3]) << 24;
    if (first == 0) {
        sead::ResourceLoadArg arg;
        arg.alignment = 0x20;
        arg.loadAlignment = 0x80;
        arg.archiveName = "World";
        arg.b34 = 7;
        arg.b35 = 4;
        arg.b36 = 0xB;
        arg.b37 = 0;
        arg.b38 = 1;
        kName.assureTermination();
        const sead::FormatFixedSafeString<64> path("%s.ptcl", kName.cstr());   // 0x00689794
        arg.path = path.cstr();
        if (!albw::ResourceRoot::sInstance)
            originalFaults(0x001E1F8C, "no resource root: its load reads its slot through null");
        sead::NamedResource* const loaded = albw::ResourceRoot::sInstance->load(arg);
        if (!holder->heaps)
            originalFaults(0x002E3414, "no effect heaps: the first one's sead heap is stored through null");
        holder->heaps[0].heap = albw::ResourceRoot::sInstance->currentHeap;
        if (!loaded)
            originalFaults(0x002E3420, "the effect file did not load: its bytes are read through null");
        entryResource(holder->system, holder->heaps, loaded->data, loaded->dataSize, 0, nullptr);
    }
    for (EffectPoolUse& u : holder->uses)
        u.flag = 1;
}

// 0x002E38E0
EffectHolder* EffectHolder::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(EffectHolder));
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        EffectHolder* h = new (block) EffectHolder(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &h->singletonDisposer;
        sInstance = h;
    }
    return sInstance;
}

void EffectHolder::deleteSingleton_() { notPorted(0x002E39B4); }

EffectHolder::EffectHolder(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds), heap(nullptr), heap2(nullptr) {}

// 0x002E2F78
void EffectHolder::setUp(sead::Heap* parent) {
    sead::Heap* own = sead::ExpHeap::create(0xA0000, "nw::eft::System", parent, 1, false);
    // The current heap's free size (its slot +0x38) is asked for and not used.
    sead::Heap* current = sead::HeapMgr::getCurrentHeap();
    if (!current)
        originalFaults(0x002E2FC4, "no current heap: its vtable is read through null");
    (void)current->getFreeSize();

    heap.heap = own;
    EffectConfig config;
    config.heap_ = &heap;
    config.emitters = roundUpPow2(0x80);
    config.particles = roundUpPow2(0x100);
    config.slotsC = roundUpPow2(0x80);
    config.words = 2;
    config.sets = roundUpPow2(6);
    config.b1C = 0;
    config.b1D = 0;
    config.b1E = 1;
    config.m20 = 0;

    void* block = sead::allocFromHeap(EffectSystem::k3dsSize, own, 4, sizeof(EffectSystem));
    system = block ? new (block) EffectSystem(config) : nullptr;
    if (!system)
        originalFaults(0x003F8510, "no room for the effect system: its word is stored through null");
    system->setSlotWord(0, holderSlotHandler);

    sead::Heap* previous = nullptr;
    if (parent)
        previous = sead::HeapMgr::setCurrentHeap_(parent);
    for (int i = 0; i < 2; ++i)
        blocks[i] = sead::tryAllocFromCurrentHeap(0x80000, 0x10, 0x80000);
    m9C = 0;
    for (EffectPoolUse& u : uses)
        u.flag = 1;
    if (parent)
        sead::HeapMgr::setCurrentHeap_(previous);

    void* pair = sead::allocFromHeap(0x18, nullptr, 4, sizeof(EffectHeapPair));
    if (pair) {
        heaps = static_cast<EffectHeapPair*>(new (pair) EffectHeapPair)->heaps;
        heapCount = 2;
    }

    for (int i = 0; i < 4; ++i) {
        const uint32_t count = i == 0 ? 0x90 : 0x20;
        void* entries = sead::allocFromHeap(count * 8, nullptr, 4, count * 8);
        if (entries) {
            pools[i].entries = entries;
            pools[i].count = count;
            pools[i].m00 = 0;
        }
    }
    for (int i = 0; i < 12; ++i)
        uses[i].pool = &pools[kPoolOf[i] < 4 ? kPoolOf[i] : 0];

    sStart(this);
}

}  // namespace effect
}  // namespace albw
