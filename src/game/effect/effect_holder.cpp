#include "game/effect/effect_holder.h"

#include <cstring>
#include <new>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/app/engine_singleton.h"
#include "game/app/main_singletons.h"
#include "game/app/resource_root.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070b800.h"
#include "game/common/object_0070bb18.h"
#include "game/effect/effect_particles.h"
#include "game/effect/effect_resource.h"
#include "game/effect/effect_system.h"
#include "game/engine/mtx_math.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/viewport.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/safe_string.h"
#include "platform/ctr/le_bytes.h"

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
uint32_t* wrapRoundScreen(const EffectSystem::SlotCall& call) {
    display::RenderSingleton* const render = display::RenderSingleton::sInstance;
    if (!render)
        originalFaults(0x0051E6B4, "no render singleton: its first camera set is read through null");
    if (!render->stereoSets[0])
        originalFaults(0x0051E6B8, "no first camera set: read through null");
    display::StereoCameraSet& set = *render->stereoSets[0];
    const float* const view = set.usedCamera().view;                  // 0x0051E6AC
    const float* const projection = set.usedFinishedProjection();     // 0x0051E5D8, then 0x0057D5C4
    // Past the edge by less than the margin is not out yet. The compares are of the bits, as integers: past the low edge as
    // unsigned numbers, past the high one as signed.
    float margin = call.emitter->data->size14 * 20.0f;
    if (albw_fcmp_eq(margin, 0.0f))
        margin = 20.0f;
    const auto wrap = [margin](float& at, float half) {
        if (albw_f32_bits(albw_f32_canon(at + margin)) > albw_f32_bits(-half))
            at = at + (margin + 2.0f * half);
        else if (albw_f32_bits_s(albw_f32_canon(at - margin)) > albw_f32_bits_s(half))
            at = at - (margin + 2.0f * half);
        else
            return false;
        return true;
    };
    for (ParticleSlot* p = call.emitter->headA; p; p = p->next) {
        float at[3];
        mtx34_transform_point_copy(at, view, p->worldPosition);   // 0x00115CA8
        display::projectPoint(at, projection, at);
        const bool x = wrap(at[0], 200.0f), y = wrap(at[1], 120.0f);
        if (!x && !y)
            continue;
        display::projectPoint(at, set.inverseProjection, at);            // 0x0051E918
        mtx34_transform_point_copy(at, set.inverseView, at);             // 0x0051E92C
        std::memcpy(p->worldPosition, at, sizeof at);
    }
    return call.commands;
}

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

// 0x002E3608
void EffectHolder::letGoOn(EffectHolder* self, uint32_t i, bool on) {
    if (!self)
        originalFaults(0x002E3614, "no effects' holder to stop or start a group of");
    self->uses[i < 12 ? i : 0].flag = on;
}

// 0x002E4324
void EffectHolder::leave(EffectHolder* holder) {
    if (!holder)
        originalFaults(0x002E432C, "no effect holder: its heaps read through null");
    for (int32_t i = 0; int32_t(holder->heapCount) > i; ++i) {
        if (!holder->heaps)
            originalFaults(0x002E4354, "no effect heaps: the first one's sead heap read through null");
        if (!holder->heaps[i].heap)
            continue;
        removeResource(holder->system, nullptr, i);
        holder->heaps[i].heap = nullptr;
    }
}

EffectHeap& EffectHolder::kindHeap(uint32_t at) {
    if (!heaps)
        originalFaults(at, "no effect heaps: one's sead heap gone to through null");
    return heaps[heapCount > 1 ? 1 : 0];
}

// 0x002E3494
void EffectHolder::prepareKind(EffectHolder* self, int32_t kind) {
    if (!self)
        originalFaults(0x002E34A0, "no effect holder: read through null");
    self->m14 &= ~1u;
    if (kind == 8 || kind == 0x26) {
        if (!self->system)
            originalFaults(0x002E34D8, "no effect system: its table is read through null");
        const uint8_t* const table = self->system->table;
        if (!table)
            originalFaults(0x002E34DC, "no effect system table: read through null");
        if (albw_ctr::le32(table + 4) == 0) {
            sead::ResourceLoadArg arg;
            arg.alignment = 0x20;
            arg.loadAlignment = 0x80;
            arg.archiveName = "World";
            arg.b34 = 7;
            arg.b35 = 4;
            arg.b36 = 0xB;
            arg.b37 = 0;
            arg.b38 = 1;
            const sead::FormatFixedSafeString<64> path("%s.ptcl", "Effect/Demo");   // 0x00689794
            arg.path = path.cstr();
            ResourceRoot* const root = ResourceRoot::sInstance;
            if (!root)
                originalFaults(0x001E206C, "no resource root: its load reads its records through null");
            sead::NamedResource* const loaded = root->load(arg);
            EffectHeap& heap = self->kindHeap(0x002E35AC);
            heap.heap = root->currentHeap;
            if (!loaded)
                originalFaults(0x002E35C8, "the effect file did not load: its bytes are read through null");
            entryResource(self->system, &heap, loaded->data, loaded->dataSize, 1, nullptr);
        }
    }
    self->m18 = 0;
}

// 0x002E2F20
void EffectHolder::dropKind(EffectHolder* self) {
    if (!self)
        originalFaults(0x002E2F28, "no effect holder: its system read through null");
    if (!self->system)
        originalFaults(0x001104A8, "no effect system: its slots cleared through null");
    self->system->clear();
    EffectHeap& heap = self->kindHeap(0x002E2F40);
    if (heap.heap) {
        removeResource(self->system, nullptr, 1);
        heap.heap = nullptr;
    }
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
    system->setSlotWord(0, wrapRoundScreen);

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
uint32_t* (*EffectHolder::sDraw)(EffectSystem*, uint32_t*, Slot288*, int32_t) =
    [](EffectSystem* system, uint32_t* commands, Slot288* set, int32_t hidden) { return system->drawSet(commands, set, hidden); };

namespace {

// Past this many words of a frame's block no further pool is drawn.
constexpr int64_t kBlockWords = 0x20000;

// Whether `a` goes after `b`, before it or neither (0x002E3990).
int compareDepth(const EffectEntry& a, const EffectEntry& b) { return a.depth > b.depth ? 1 : a.depth < b.depth ? -1 : 0; }

// The heap sort 0x00689C8C, inlined at 0x002E4014: sets as far as each other end up in the order it leaves them in.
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

// What the effects' shaders draw with, as three float constants written at the 3DS address `at` (0x003EF0F8): where the camera
// is (0x55), then the projection and the view, a row each. The end.
uint32_t putView(uint32_t at, const float projection[16], const float view[12], const float place[3]) {
    uint32_t* const out = gpu::commandSpace(at, 0x90 / 4, 0x003EF120);
    float values[32] = {0.0f, place[2], place[1], place[0]};
    for (int row = 0; row < 7; ++row)
        for (int k = 0; k < 4; ++k)
            values[4 + 4 * row + k] = row < 4 ? projection[4 * row + 3 - k] : view[4 * (row - 4) + 3 - k];
    out[0] = 0x80000055;
    out[1] = 0x000F02C0;
    std::memcpy(out + 2, values, 4);
    out[3] = 0x01FF02C1;
    std::memcpy(out + 4, values + 1, 0x7C);
    out[35] = 0;
    return at + 0x90;
}

// 0x0012E7EC: the same for the interface's effects: the top screen's by one of the eyes, the bottom's by the camera used.
// FIX (A): the original has two cameras and reads what follows them for a number past 1.
uint32_t putUiView(uint32_t at, const Object70B800* ui, bool top, bool left) {
    static const float kOrigin[3] = {0.0f, 0.0f, 0.0f};   // sead's Vector3f::zero (0x007A9260)
    if (!ui)
        originalFaults(top ? 0x003EF14C : 0x0012E82C, "no game UI: its cameras are read through null");
    if (top)
        return putView(at, ui->eyes.projection[left ? 0 : 1], ui->eyes.view[left ? 0 : 1], kOrigin);
    if (ui->m1438 > 1)
        originalFaults(0x003EF1CC, "the game UI's camera is neither of its two");
    return putView(at, ui->proj151C, ui->m1438 ? ui->view146C : ui->view143C, kOrigin);
}

// The world's: by the camera and the projection its layers were just drawn with, from the first camera set's place.
uint32_t putWorldView(uint32_t at) {
    display::RenderSingleton* const render = display::RenderSingleton::sInstance;
    if (!render)
        originalFaults(0x0051E934, "no render singleton: its first camera set read through null");
    if (!render->stereoSets[0])
        originalFaults(0x002E3A7C, "no first camera set: its inverse view read through null");
    const float* const inverse = render->stereoSets[0]->inverseView;   // 0x0051E92C
    const float place[3] = {inverse[3], inverse[7], inverse[11]};
    if (!render->drawnProjection)
        originalFaults(0x0057D5CC, "no projection to draw with: whether it is to be made read through null");
    const float* const projection = render->drawnProjection == &render->frustum ? render->frustum.finishedMatrix()   // 0x0057D5C4
                                                                                : render->drawnSet->usedFinishedProjection();
    if (!render->drawnCamera)
        originalFaults(0x003EF1CC, "no camera to draw with: its view read through null");
    return putView(at, projection, render->drawnCamera->view, place);
}

// Environment 0's fog, laid out as a camera set's is (CameraSet::putFog, 0x0026EB74): whether there is any, its color and, with
// some, its table.
uint32_t putFog(uint32_t at, const uint8_t* env) {
    if (!env)
        originalFaults(0x002E3AF0, "the lights have no environment: its fog read through null");
    const uint32_t bytes = env[0] ? 0x220 : 0x10;
    uint32_t* const out = gpu::commandSpace(at, bytes / 4, 0x002E3B10);
    out[0] = (env[0] ? 5 : 0) | (env[1] ? 1 : 0) << 16;
    out[1] = 0x000500E0;
    out[2] = env[2] | uint32_t(env[3]) << 8 | uint32_t(env[4]) << 16;
    out[3] = 0x000F00E1;
    if (env[0])
        std::memcpy(out + 4, env + 8, 0x210);   // 0x00110D44
    return at + bytes;
}

}  // namespace

uint32_t putStencilOff(uint32_t at, bool flush) {
    static constexpr uint32_t kWords[6] = {0, 0x00010105, 1, 0x000F0111, 1, 0x000F0110};
    const uint32_t words = flush ? 6 : 2;
    std::memcpy(gpu::commandSpace(at, words, 0x003CBA14), kWords, 4 * words);
    return at + 4 * words;
}

int32_t EffectHolder::hiddenFlag(const Slot288& set) const {
    const uint32_t group = set.group & 0xFF;
    int32_t shown = int8_t(uses[group < 12 ? group : 0].flag);
    if (bA1) {
        const EffectResource* const file = set.system->resources[size_t(set.resource)];
        if (!(file->sets[set.record].m0C >> 16 & 4))
            shown = 1;
    }
    return shown ^ 1;
}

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
        gParticleDraw.end = at ? at + kBlockWords : nullptr;
        for (EffectPool& p : self->pools)
            p.used = 0;
        if (!display::RenderSingleton::sInstance)
            originalFaults(0x0051E6B4, "no render singleton: its first camera set read through null");
        const float* const view = display::RenderSingleton::sInstance->stereoSets[0]->usedCamera().view;   // 0x0051E6AC
        for (int group = 0; group < 12; ++group) {
            for (Slot288* s = system->drawn[group]; s; s = s->next) {
                const float* const m = s->matrixScaled;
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
                    at = sDraw(system, at, s, self->hiddenFlag(*s));   // 0x003F8250
                }
                at = display::endCommands(display::padCommands(at, start), true);   // 0x003CC030
                p.commands = start;
                p.words = int32_t(at - start);
            }
            if (at - static_cast<uint32_t*>(self->blocks[self->m9C]) >= kBlockWords)
                break;
        }
        gParticleDraw.end = nullptr;
    }
    ++self->m18;
}

// 0x002E39E8
void EffectHolder::draw(EffectHolder* self, int pool, bool left) {
    if (sHold & 2)
        return;
    if (!self)
        originalFaults(0x002E3A1C, "no effect holder: its pools read through null");
    const EffectPool& p = self->pools[pool >= 0 && pool < 4 ? pool : 0];
    if (p.used == 0)
        return;
    const bool world = pool == 0 || pool == 1, ui = pool == 2 || pool == 3;
    if (ui)
        gpu::endList();   // 0x005FFDC0
    uint32_t start = 0;
    gpu::query(0x208, &start);
    gpu::CommandCursor c(start);
    if (world) {
        c.at = putWorldView(c.at);
        if (const Object70BB18* const lights = pool == 0 ? Object70BB18::sInstance : nullptr)
            c.at = putFog(c.at, lights->buffers.envs);
    } else if (ui) {
        gpu::endList();
        c.at = putUiView(c.at, Object70B800::sInstance, pool == 2, left);
    }
    c.at = putStencilOff(c.at, true);
    if (pool != 3) {
        if (p.commands)
            c.call(sead::Heap::address3dsOf(p.commands), uint32_t(p.words) << 2);
    } else {
        // Group 7's flag, the bottom screen's own, for this drawing alone: whether the effects are to go on.
        EffectPoolUse& use = self->uses[7];
        const uint8_t before = use.flag;
        if (!EngineSingleton::sInstance)
            originalFaults(0x002E3C40, "no engine singleton: its +0x22 read through null");
        use.flag = EngineSingleton::sInstance->m22 == 0 && self->bA0 == 0;
        uint32_t* const from = gpu::commandSpace(c.at, 0, 0x002E3D34);
        const gpu::BlockNode& node = *gpu::State::instance().current;
        gParticleDraw.end = reinterpret_cast<const uint32_t*>(node.memory.data() + node.size);
        uint32_t* at = from;
        const int32_t used = p.used > 0 && p.entries ? p.used : 0;
        sortByDepth(p.entries, used);   // 0x00689C8C
        for (int32_t i = 0; i < used; ++i) {
            Slot288* const s = p.entries[i].set;
            at = sDraw(self->system, at, s, self->hiddenFlag(*s));   // 0x003F8250
        }
        gParticleDraw.end = nullptr;
        c.at += 4 * uint32_t(at - from);
        use.flag = before;
    }
    c.finish();
}

}  // namespace effect
}  // namespace albw
