// The light singleton at 0x0070BB18 (object_0070bb18.h), decompiled by hand.
#include "game/common/object_0070bb18.h"

#include <new>

#include "game/app/resource_root.h"
#include "game/common/not_ported.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/graphics/light_ctrl.h"
#include "game/graphics/render_mgr.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"

namespace albw {

Object70BB18* Object70BB18::sInstance = nullptr;
sead::SingletonDisposer<LightSingleton>* LightSingleton::sSingletonDisposer_ = nullptr;

namespace {

constexpr const char* kLightHeap = "LightHeap";                   // 0x0016CDAC
constexpr const char* kLightFile = "cmn_eflight.bch";             // 0x0016CDB8
constexpr const char* kLightSet = "World/Environment/LightSet";   // 0x0016CDD0
constexpr const char* kNoText = "";                               // 0x006C57E0

}  // namespace

// 0x0016B550
Object70BB18* Object70BB18::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(LightSingleton));   // 0x0010CEE0
        if (!block) {
            LightSingleton::sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        sInstance = new (block) LightSingleton(heap, sead::Heap::address3ds(block));
    }
    return sInstance;
}

// The two lights: 0x74 bytes each from the current heap (0x0010BAB4), made by 0x0026FCE8, kept at +0xF9C and set up
// from the file by 0x0026F2F4. FIX (A): with no room for one, the original sets it up through null.
void (*LightSingleton::sMakeLight)(LightSingleton&, int32_t) = [](LightSingleton& s, int32_t i) {
    void* const block = sead::allocFromCurrentHeap(display::LightCtrl::k3dsSize, sizeof(display::LightCtrl));
    display::LightCtrl* const light = block ? new (block) display::LightCtrl() : nullptr;
    s.lights[i] = light;
    if (!light)
        originalFaults(0x0026F300, "no room for a light: set up through null");
    // The file's resource as the load gave it; a resource that is not a .bch's has no prepared file at +0xC4.
    light->setUp(dynamic_cast<display::BchResource*>(s.lightSet), nullptr);   // 0x0026F2F4(light, lightSet, 0, 0)
};

void LightSingleton::deleteSingleton_() { notPorted(0x0016B880); }

// 0x0016C9B0, after the disposer the maker makes first (0x0010DA7C with option 3, its vtable 0x006EF60C) and keeps at
// 0x0070BB1C
LightSingleton::LightSingleton(sead::Heap* heap, uint32_t address3ds_) : singletonDisposer(heap, address3ds_) {
    sSingletonDisposer_ = &singletonDisposer;
    address3ds = address3ds_;
    for (Object70BB18Entry& e : pairs)
        e.make();
    const float* const identity = display::identityMatrix();   // 0x007AF2A4, made behind its guard (inline)
    for (int32_t i = 0; i < 12; ++i)                             // 0x001119F4
        buffers.mtx[i] = identity[i];
    // The entries' array over its own slots, each free slot holding the next and the last none (0x0010B3EC).
    m9C = &slotsA4[0];
    for (int32_t i = 0; i < 7; ++i)
        slotsA4[i].m00 = &slotsA4[i + 1];
    slotsA4[7].m00 = nullptr;
    mA0 = &slotsA4[0];
    m90 = 0;
    m94 = 8;
    m98 = ptrs264;
    // The two "LightHeap"s of 0x2800 bytes in the resource root's heap.
    for (int32_t i = 0; i < 2; ++i) {
        ResourceRoot* const root = ResourceRoot::sInstance;
        if (!root)
            originalFaults(0x0016CC3C, "no resource root: its heap read through null");
        heaps[i] = sead::ExpHeap::create(0x2800, kLightHeap, root->currentHeap, 1, false);   // 0x0010B954
    }
    mF94 = 1;
    // The buffers: three views, 0x33 lights, four environments, the table and its lists.
    display::LightBufferParams p;
    p.views = 2;
    p.lights = 0x33;
    p.envs = 4;
    p.table = 1;
    const uint32_t size = display::lightBufferSize(p);                                                // 0x003FA02C
    uint8_t* const block = static_cast<uint8_t*>(sead::tryAllocFromCurrentHeap(size, 0x10, size));   // 0x0058FAAC
    buffers.setUp(block, p);                           // 0x003F9B70
    display::writeLightTableCommands(buffers);     // 0x003FA6B0
    // The light set's file.
    display::RenderMgr::LoadArg a;
    a.arg.path = sead::SafeString(kNoText);
    a.arg.alignment = 0x20;
    a.arg.archiveName = sead::SafeString(kLightSet);
    a.arg.b34 = 7;
    a.arg.b35 = 4;
    a.arg.b36 = 0xF;
    a.arg.b37 = 1;
    a.arg.b38 = 1;
    a.name = sead::SafeString(kLightFile);
    a.heap = nullptr;
    a.m4C = 0;
    lightSet = display::RenderMgr::load(display::RenderMgr::sInstance, a);   // 0x00504D48
    for (int32_t i = 0; i < 2; ++i)
        sMakeLight(*this, i);
    // The items' array: 32 slots of 0x54 bytes and their pointers in one block from the current heap (0x0010CEE0), each
    // free slot holding the next (0x0010B3EC); nothing with no room.
    void* const items = sead::allocFromHeap(0xB00, nullptr, 4, 32 * (sizeof(Object70BB18Item) + sizeof(void*)));
    if (!items)
        return;
    Object70BB18Item* const slots = new (items) Object70BB18Item[32];
    items7CFree = slots;
    for (int32_t i = 0; i < 31; ++i)
        slots[i].m00 = &slots[i + 1];
    slots[31].m00 = nullptr;
    items7CBlock = items;
    items7CNum = 0;
    items7CMax = 32;
    items7C = new (slots + 32) Object70BB18Item*[32]();
}

// 0x00522DDC
uint32_t Object70BB18::stateNumber() const {
    if (mF74 && mF74->sets[3])
        return mF74->sets[3]->m04;
    return 3;
}

namespace {

// The array at +0x90's first entry for the rooms of the kind `kind`, or null.
const Object70BB18Entry* entryOf(const Object70BB18& lights, int32_t kind) {
    for (int32_t i = 0; i < lights.m90; ++i)
        if (lights.m98[i]->m06 == kind)
            return lights.m98[i];
    return nullptr;
}

}  // namespace

// 0x0014FF58
void Object70BB18::flashSword(const float place[3], uint32_t sword) {
    constexpr uint8_t kLights[] = {2, 3};   // LightCtrl's "rebound_swordA" and "rebound_swordB"
    if (sword >= 2)
        return;
    if (!sInstance)
        originalFaults(sword == 0 ? 0x0014FF88 : 0x0014FF7C, "no lights: the first of the two read through null");
    if (!sInstance->lights[0])
        originalFaults(0x0026F4F0, "no first light to set off");
    sInstance->lights[0]->start(kLights[sword], place);
}

// 0x00522C70. FIX (A): with no lights this and the one below read through null (docs/fixes.md).
uint32_t Object70BB18::firstNumberOf(const Object70BB18* lights, int32_t room) {
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    const StageRoom* const r = map ? map->roomOf(room) : nullptr;
    if (!lights)
        originalFaults(0x00522C9C, "no lights: their number read through null");
    if (const Object70BB18Entry* const e = entryOf(*lights, r ? r->m3FC : -1))
        return e->sets[3] ? e->sets[3]->m04 : 3;
    return lights->stateNumber();   // the same, inline here
}

// 0x00522D28. FIX (A): with no such room and none Link is in, the room is read through null (docs/fixes.md).
uint32_t Object70BB18::secondNumberOf(const Object70BB18* lights, int32_t room) {
    int32_t kind = -1;
    if (const Object0070C8E0* const map = Object0070C8E0::sInstance) {
        const StageRoom* r = map->roomOf(room);
        if (!r)
            r = map->currentRoom();
        if (!r)
            originalFaults(0x00522D64, "a room's lights asked with no room: read through null");
        kind = r->m3FC;
    }
    if (!lights)
        originalFaults(0x00522D68, "no lights: their number read through null");
    if (const Object70BB18Entry* const e = entryOf(*lights, kind))
        return e->sets[0] ? e->sets[0]->m04 : 0;
    return colorSetNumber(lights);
}

}  // namespace albw
