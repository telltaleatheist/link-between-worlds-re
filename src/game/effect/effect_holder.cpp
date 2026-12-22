#include "game/effect/effect_holder.h"

#include <new>

#include "crt/arm_arith.h"
#include "game/app/engine_singleton.h"
#include "game/app/main_singletons.h"
#include "game/app/resource_root.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_resource.h"
#include "game/effect/effect_system.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/viewport.h"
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
        void* entries = sead::allocFromHeap(count * 8, nullptr, 4, count * sizeof(EffectEntry));
        if (entries) {
            pools[i].entries = static_cast<EffectEntry*>(entries);
            pools[i].count = int32_t(count);
            pools[i].used = 0;
        }
    }
    for (int i = 0; i < 12; ++i)
        uses[i].pool = &pools[kPoolOf[i] < 4 ? kPoolOf[i] : 0];

    sStart(this);
}

uint32_t EffectHolder::sHold = 0;
uint32_t* (*EffectHolder::sDraw)(EffectSystem*, uint32_t*, Slot288*, bool) = [](EffectSystem*, uint32_t*, Slot288*, bool) -> uint32_t* {
    notPorted(0x003F8250);
};

namespace {

// Past this many words of a frame's block no further pool is drawn.
constexpr int64_t kBlockWords = 0x20000;

// Whether `a` goes after `b`, before it or neither (0x002E3990).
int compareDepth(const EffectEntry& a, const EffectEntry& b) { return a.depth > b.depth ? 1 : a.depth < b.depth ? -1 : 0; }

// The heap sort inlined at 0x002E4014: sets as far as each other end up in the order it leaves them in.
void siftDown(EffectEntry* e, int32_t at, int32_t count) {
    const EffectEntry moved = e[at - 1];
    for (int32_t child = at * 2; child <= count; child *= 2) {
        if (child < count && compareDepth(e[child - 1], e[child]) < 0)
            ++child;
        if (compareDepth(moved, e[child - 1]) >= 0)
            break;
        e[at - 1] = e[child - 1];
        at = child;
    }
    e[at - 1] = moved;
}

void sortByDepth(EffectEntry* e, int32_t count) {
    if (count <= 1)
        return;
    for (int32_t at = count / 2; at >= 1; --at)
        siftDown(e, at, count);
    for (int32_t left = count - 1; left >= 1; --left) {
        const EffectEntry last = e[left];
        e[left] = e[0];
        e[0] = last;
        siftDown(e, 1, left);
    }
}

}  // namespace

// 0x002E3DF4
void EffectHolder::step(EffectHolder* self) {
    if (sHold & 1)
        return;
    if (!self || !self->system)
        originalFaults(self ? 0x003F6FC0 : 0x002E3E10, "no effect holder or no system: read through null");
    EffectSystem* const system = self->system;
    system->startFrame();   // 0x003F6FBC
    const EngineSingleton* const engine = EngineSingleton::sInstance;
    if (!engine)
        originalFaults(0x002E3E24, "no engine singleton: its +0x22 read through null");
    const bool held = engine->m22 != 0 || self->bA0 != 0;
    if (!Singleton00712588::sInstance)
        originalFaults(0x002E3E44, "no object at 0x00712588: its +0x16 read through null");
    if (Singleton00712588::sInstance->m14[2]) {
        for (EffectPool& p : self->pools) {
            p.used = 0;
            p.commands = nullptr;
            p.words = 0;
        }
    } else if (!held) {
        self->m9C = 1 - self->m9C;
        if (self->m9C > 1)
            originalFaults(0x002E3EAC, "a command block past the two");
        uint32_t* at = static_cast<uint32_t*>(self->blocks[self->m9C]);
        for (EffectPool& p : self->pools)
            p.used = 0;
        if (!display::RenderSingleton::sInstance)
            originalFaults(0x0051E6B4, "no render singleton: its first camera set read through null");
        const float* const view = display::RenderSingleton::sInstance->stereoSets[0]->usedCamera().view;   // 0x0051E6AC
        for (int group = 0; group < 12; ++group) {
            for (Slot288* s = system->drawn[group]; s; s = s->next) {
                const float* const m = s->matrix;
                const float x = albw_vfp_mla(view[11], view[8], m[3]);
                const float depth = albw_vfp_mla(view[9] * m[7], view[10], m[11]) + x;
                EffectPool& p = *self->uses[group].pool;
                if (p.used < p.count)
                    p.entries[p.used++] = {s, depth};
            }
        }
        for (int i = 0; i < 3; ++i) {   // the fourth is filled, and given no commands
            EffectPool& p = self->pools[i];
            uint32_t* const start = at;
            if (p.used == 0) {
                p.commands = nullptr;
                p.words = 0;
            } else {
                const int32_t used = p.used > 0 && p.entries ? p.used : 0;
                sortByDepth(p.entries, used);
                for (int32_t k = 0; k < used; ++k) {
                    Slot288* const s = p.entries[k].set;
                    const uint32_t group = s->group & 0xFF;
                    bool shown = self->uses[group < 12 ? group : 0].flag != 0;
                    if (self->bA1) {
                        const EffectResource* const file = system->resources[size_t(s->resource)];
                        if (!(file->sets[s->record].m0C >> 16 & 4))
                            shown = true;
                    }
                    at = sDraw(system, at, s, !shown);   // 0x003F8250
                }
                at = display::endCommands(display::padCommands(at, start), true);   // 0x003CC030
                p.commands = start;
                p.words = int32_t(at - start);
            }
            if (at - static_cast<uint32_t*>(self->blocks[self->m9C]) >= kBlockWords)
                break;
        }
    }
    ++self->m18;
}

void EffectHolder::draw(EffectHolder*, int, bool) { notPorted(0x002E39E8); }

}  // namespace effect
}  // namespace albw
