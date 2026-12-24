// The singleton at 0x0070A500 and its set-up (object_0070a500.h), decompiled by hand.
#include "game/common/object_0070a500.h"

#include <algorithm>
#include <cstring>
#include <new>

#include "game/app/resource_root.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_holder.h"
#include "game/effect/effect_lit.h"
#include "game/effect/effect_system.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"

namespace albw {

// 0x004A261C (0x004A6C98)
NameList::NameList(int32_t most_, sead::Heap* heap) : most(most_) {
    pairs = static_cast<Pair*>(sead::allocFromHeap(uint32_t(most_) << 3, heap, 4,
                                                   sizeof(Pair) * static_cast<uint32_t>(most_)));   // 0x0010CEE0
}

// 0x004A25E4 (0x004A6C60, `code` the one called). FIX (A): with no pairs the original writes through null
// (docs/fixes.md).
void NameList::add(const char* name, int32_t number, uint32_t code) {
    if (!pairs)
        originalFaults(code + 0x10, "a name list with no pairs: the name written through null");
    pairs[count].name = name;
    pairs[count].number = number;
    ++count;
}

// 0x00581048, 0x005817F0
int32_t NameList::find(const char* name, int32_t none) const {
    for (int32_t i = 0; i < count; ++i)
        if (std::strcmp(pairs[i].name, name) == 0)   // 0x0010FBAC
            return pairs[i].number;
    return none;
}

// 0x004C8C3C
void Object70A500::readLinks(Object70A500* self) {
    if (!self)
        originalFaults(0x004C8C48, "no singleton at 0x0070A500: its pools read through null");
    const auto load = [](const char* path, uint8_t b36, uint32_t at) {
        sead::ResourceLoadArg arg;
        arg.path = sead::SafeString(path);
        arg.archiveName = sead::SafeString("World");
        arg.b36 = b36;
        sead::NamedResource* const file = ResourceRoot::sInstance->load(arg);   // 0x001E1EDC
        if (!file)
            originalFaults(at, "a file of links is not there: its bytes read through null");
        return LinkFile::of(*file);
    };
    const auto keep = [](LinkFiles* files, LinkFile* file, uint32_t at) {
        if (!files)
            originalFaults(at, "no room for files in a pool: their number read through null");
        files->add(file);
    };
    LinkFile* const effects = load("Elink/Jack.bin", 0xB, 0x004C8CD4);
    if (!self->pool40)
        originalFaults(0x004A2650, "no first pool: its files read through null");
    keep(self->pool40->files, effects, 0x004A265C);
    LinkFile* const sounds = load("Sound/Slink.bin", 0xD, 0x004C8D40);
    if (!self->pool48)
        originalFaults(0x004A6CCC, "no second pool: its files read through null");
    keep(self->pool48->files, sounds, 0x004A6CD8);
    CommonEffects* made = nullptr;
    if (void* const block = sead::allocFromCurrentHeap(CommonEffects::k3dsSize, sizeof(CommonEffects))) {   // 0x0010BAB4
        made = new (block) CommonEffects(sead::Heap::address3ds(block));
        EffectLinkArg arg("CommonUser", made);
        arg.position = made->position;
        arg.scale = made->scale;
        made->effects.start(arg, nullptr);
    }
    self->common = made;
}

// 0x004C90A4
void Object70A500::leave(Object70A500* self) {
    if (!self)
        originalFaults(0x004C90AC, "no singleton at 0x0070A500: its pools read through null");
    if (!self->pool40)
        originalFaults(0x004A26A8, "no first pool: its files read through null");
    if (!self->pool40->files)
        originalFaults(0x004A26BC, "no room for files in the first pool: their number read through null");
    self->pool40->files->clear(-1);
}

// 0x004A3734
PoolEntry40::PoolEntry40() : set(nullptr), m28{0.0f, 0.0f, 0.0f, 1.0f}, m38(0), m3C(0) {}

bool PoolEntry40::emits() const { return set && id == set->generation && set->liveEmitters > 0; }

// 0x004A3700
void PoolEntry40::letSetGo() {
    if (emits())
        gEffectLinkParts.endSet(*set);
}

void PoolEntry40::letGo() {
    m3C = (m3C & ~0x44u) | 8;
    letSetGo();
    link = nullptr;
}

// 0x004A72B4
PoolEntry48::PoolEntry48() { start.m0C = 0xFFFFFFFFu; }

uint32_t gSoundSerial = 1;

namespace {

// `new T[count]` from `heap` with the array's cookie (8 bytes: the element's 3DS size and the count) and the
// constructor run on each (0x00100118); null with no room.
template <class T>
T* newArray(int32_t count, sead::Heap* heap) {
    const uint32_t n = static_cast<uint32_t>(count);
    void* block = sead::allocFromHeap(8 + T::k3dsSize * n, heap, 4, sizeof(T) * n);   // 0x0010CEE0
    if (!block)
        return nullptr;
    T* made = static_cast<T*>(block);
    for (uint32_t i = 0; i < n; ++i)
        new (&made[i]) T();
    return made;
}

}  // namespace

// 0x004A3B28
Pool40::Pool40(effect::EffectSystem* system_, sead::Heap* heap, int32_t count_)
    : count(count_), system(system_) {
    entries = newArray<PoolEntry40>(count_, heap);
    if (void* block = sead::allocFromHeap(LinkFiles::k3dsSize, heap, 4, sizeof(LinkFiles)))   // 0x0010CF28
        files = new (block) LinkFiles(0x006F7E34, this, heap, 0x10);
}

// 0x004A7548
Pool48::Pool48(sead::Heap* heap) {
    entries = newArray<PoolEntry48>(0x100, heap);
    if (void* block = sead::allocFromHeap(LinkFiles::k3dsSize, heap, 4, sizeof(LinkFiles)))   // 0x0010CF28
        files = new (block) LinkFiles(0x006F7FD8, this, heap, 0x10);
}

// 0x0059A5F8
const sead::SafeString kOptionNames[10] = {"Option_0", "Option_1", "Option_2", "Option_3", "Option_4",
                                           "Option_5", "Option_6", "Option_7", "Option_8", "Option_9"};

uint32_t gLightNamesGuard = 0;
sead::SafeString gLightNames[64];

// 0x00120024
sead::SafeString lightSettingName(int32_t index) {
    if (!(gLightNamesGuard & 1) && gLightNamesGuard == 0) {   // 0x00100174: the guard taken
        gLightNamesGuard = 1;
        static const char* const kNames[64] = {
            "FieldLight",    "FieldDark",       "IndoorLight",   "IndoorDark",     "CaveLight",     "CaveDark",
            "Dummy7",        "CrossBattle",     "Demo",          "DungeonEast",    "DungeonWind",   "DungeonHera",
            "DungeonCastle", "DungeonDark",     "DungeonWater",  "DungeonDokuro",  "DungeonHagure", "DungeonIce",
            "DungeonSand",   "DungeonKame",     "DungeonGanon",  "DungeonBoss",    "AttractionLight",
            "AttractionDark", "EnemyAttackS",   "EnemyAttackM",  "EnemyAttackL",   "Dummy28",       "Dummy29",
            "Dummy30",       "Dummy31",         "Dummy32",       "E3Field",        "Dummy34",       "Dummy35",
            "Dummy36",       "TestLocalize",    "TestCrossBattle", "TestDemo",     "TestSystem",    "TestDesigner",
            "TestTominaga",  "TestYamada",      "TestYamamura",  "TestMouri",      "TestNakamura",  "TestSakuraba",
            "TestOkane",     "TestIkkaku",      "TestTakeuchi",  "TestSakasai",    "TestIwata",     "TestShikata",
            "TestKanno",     "TestImamura",     "TestSRD",       "TestMinato",     "TestYamashitaY", "TestKiuchi",
            "TestNarita",    "TestShirakawa",   "TestAkama",     "Dummy63",        "Dummy64"};
        for (int i = 0; i < 64; ++i)
            gLightNames[i] = sead::SafeString(kNames[i]);
    }
    return gLightNames[index];
}

// 0x004B070C
const char* groundMaterialName(uint32_t index) {
    static const char* const kNames[25] = {"Default", "Ground", "Soil",     "Wood",  "Grass",  "Stone",   "Sand",
                                           "Iron",    "Carpet", "Ice",      "Snow",  "Lava",   "Water",   "Fire",
                                           "WireNet", "Close",  "Valley",   "Air",   "Air2",   "Jump",    "Leaf",
                                           "Pikopiko", "Ice2",  "Stone2",   "Close2"};
    return kNames[index];
}

Object70A500* Object70A500::sInstance;
sead::SingletonDisposer<Object70A500>* Object70A500::sSingletonDisposer_;

// 0x004C8E10
Object70A500* Object70A500::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Object70A500));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        Object70A500* o = new (block) Object70A500(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &o->singletonDisposer;
        sInstance = o;
    }
    return sInstance;
}

// 0x004C8ED0
void Object70A500::deleteSingleton_() { sInstance = nullptr; }

// 0x004C8E50 to 0x004C8EB4; each slot made by 0x004C86E8 (the array constructor 0x00100118).
Object70A500::Object70A500(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds) {}

// 0x004A3BF8
void PoolCounters::step() {
    if (held || most <= 0)
        return;
    for (Counter& c : counters)
        if (c.running) {
            c.count = int32_t(uint32_t(c.count) + 1);
            if (most <= c.count)
                c.running = 0;
        }
}

// 0x004A3C5C
void PoolCounters::stop(const char* name) {
    if (held)
        return;
    for (Counter& c : counters)
        if (c.running && std::strcmp(c.name.cstr(), name) == 0)   // 0x0010FBAC
            c.running = 0;
}

// 0x004A7528
void Object70A500::stepCounters(Object70A500* self) {
    if (!self)
        originalFaults(0x004A7530, "no singleton at 0x0070A500: its first pool read through null");
    if (!self->pool40)
        originalFaults(0x004A3B14, "no first pool: its counters read through null");
    if (self->pool40->counters)
        self->pool40->counters->step();
}

// 0x004C870C. FIX (A): where the original reads or writes through a null it would fault at, ours stops with its
// address (docs/fixes.md).
void Object70A500::setUp(sead::Heap* heap) {
    if (void* block = sead::allocFromCurrentHeap(Pool40::k3dsSize, sizeof(Pool40))) {   // 0x0010BAB4
        effect::EffectHolder* effects = effect::EffectHolder::sInstance;   // 0x0070A518
        if (!effects)
            originalFaults(0x004C874C, "no effect holder: its system read through null");
        pool40 = new (block) Pool40(effects->system, heap, 0x12C);
    }
    auto list = [](int32_t most) -> NameList* {
        void* block = sead::allocFromCurrentHeap(NameList::k3dsSize, sizeof(NameList));   // 0x0010BAB4
        return block ? new (block) NameList(most, nullptr) : nullptr;
    };
    // 0x004A25E4 adds to the lists looked up by name, 0x004A6C60 to those looked up by number.
    auto add = [](NameList* l, const char* name, int32_t number, uint32_t code) {
        if (!l)
            originalFaults(code + 0xC, "no name list: its count read through null");
        l->add(name, number, code);
    };
    constexpr uint32_t byName = 0x004A25E4, byNumber = 0x004A6C60;
    groups = list(0xC);
    static const char* const kGroups[12] = {"Default",   "Join_Dark",  "NoJoin_NoDark", "Join_NoDark",
                                            "StopSword", "PostEffect", "LayoutTop",     "LayoutBtm",
                                            "OnlyGetPause", "PlayerJoin_Dark", "PlayerJoin_NoDark", "StopWallIn"};
    for (int32_t i = 0; i < 12; ++i)
        add(groups, kGroups[i], i, byName);
    if (!pool40)
        originalFaults(0x004C8840, "no first pool: the group list stored through null");
    pool40->groups = groups;
    materials = list(0x19);
    materialsByNumber = list(0x19);
    for (int32_t i = 0; i < 0x19; ++i) {
        add(materials, groundMaterialName(uint32_t(i) & 0xFF), i, byName);
        add(materialsByNumber, groundMaterialName(uint32_t(i) & 0xFF), i, byNumber);
    }
    options = list(10);
    optionsByNumber = list(10);
    for (int32_t i = 0; i < 10; ++i) {
        add(options, kOptionNames[i].cstr(), i, byName);
        add(optionsByNumber, kOptionNames[i].cstr(), i, byNumber);
    }
    lights = list(0x40);
    for (int32_t i = 0; i < 0x40; ++i)
        add(lights, lightSettingName(static_cast<int8_t>(i)).cstr(), i, byName);
    void* small = sead::allocFromCurrentHeap(4, 4);   // 0x0010BAB4
    if (small)
        *static_cast<uint32_t*>(small) = 0x006D2490;
    m24 = static_cast<uint32_t*>(small);
    pool40->m38 = small;
    if (void* block = sead::allocFromCurrentHeap(Pool48::k3dsSize, sizeof(Pool48)))   // 0x0010BAB4
        pool48 = new (block) Pool48(heap);
}

Object70A500::LinkParts Object70A500::sLinkParts = {
    [](ActorEffects* effects) { effects->step(); },
    [](ActorEffects*, effect::Slot288* set, const float color[3]) { effect::lightSetAgain(*set, color); },
};

Object70A500::Slot& Object70A500::slot(int32_t i) {
    if (uint32_t(i) >= uint32_t(count))
        return buffer[0];
    const int32_t at = first + i;
    return buffer[at >= most ? at - most : at];
}

void Object70A500::addLit(ActorEffects* effects, effect::Slot288& set, const float color[4]) {
    if (most <= count)
        return;
    const int32_t at = first + count++;
    Slot& s = buffer[at >= most ? at - most : at];
    s.effects = effects;
    s.set = &set;
    for (int k = 0; k < 4; ++k)
        s.color[k] = color[k];
}

// 0x004C8F04
void Object70A500::stepLinks(Object70A500* self) {
    if (!self)
        originalFaults(0x004C8F0C, "no singleton at 0x0070A500: +0x298 read through null");
    if (!self->m298)
        return;
    for (sead::ListNode* n = self->list.front(); n != self->list.end(); n = n->next)
        sLinkParts.step(static_cast<sead::TListNode<ActorEffects>*>(n)->data);
    for (int32_t i = 0; i < self->count;) {
        Slot& s = self->slot(i);
        if (s.set->liveEmitters > 0) {
            sLinkParts.light(s.effects, s.set, s.color);
            ++i;
            continue;
        }
        for (int32_t k = i; k < self->count - 1; ++k)
            self->slot(k) = self->slot(k + 1);
        --self->count;
    }
}

}  // namespace albw
