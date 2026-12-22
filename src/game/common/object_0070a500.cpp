// The singleton at 0x0070A500 and its set-up (object_0070a500.h), decompiled by hand.
#include "game/common/object_0070a500.h"

#include <algorithm>
#include <cstring>
#include <new>

#include "game/common/not_ported.h"
#include "game/effect/effect_holder.h"
#include "game/sead/heap.h"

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

// 0x004A2704 (0x004A6D24). FIX (A): with no room for the words the original clears from null.
WordSet::WordSet(uint32_t vtable_, const void* owner_, sead::Heap* heap, int32_t count_)
    : vtable(vtable_), count(count_), owner(owner_) {
    const uint32_t bytes = uint32_t(count_) << 2;
    words = static_cast<uint32_t*>(sead::allocFromHeap(bytes, heap, 4, bytes));   // 0x0010CEE0
    if (!words)
        originalFaults(0x001104A8, "no room for a word set's words: they are cleared at null (0x001164F4)");
    std::memset(words, 0, bytes);   // 0x001164F4
}

// 0x004A26B0. FIX (A): a word past the set, which the original clears all the same, is left alone.
void WordSet::clear(int32_t i) {
    if (i < 0)
        std::fill_n(words, count > 0 ? count : 0, 0u);
    else if (i < count)
        words[i] = 0;
}

// 0x004C90A4
void Object70A500::leave(Object70A500* self) {
    if (!self)
        originalFaults(0x004C90AC, "no singleton at 0x0070A500: its pools read through null");
    if (!self->pool40)
        originalFaults(0x004A26A8, "no first pool: its words read through null");
    if (!self->pool40->bits)
        originalFaults(0x004A26BC, "no words in the first pool: their number read through null");
    self->pool40->bits->clear(-1);
}

// 0x004A3734
PoolEntry40::PoolEntry40()
    : m00(0), m04(0), m18(0), m1C(0), m20(0), m28(0.0f), m2C(0.0f), m30(0.0f), m34(1.0f), m38(0), m3C(0) {}

// 0x004A72B4
PoolEntry48::PoolEntry48()
    : m00(0), m04(0), m08(0), m0C(0), m10(0), m14(-1), m18(0), m1C(0), m20(0), m24(0), m3C(0), m40(0), m44(0) {}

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
    : listNext(&listNext), listPrev(&listNext), count(count_), system(system_) {
    entries = newArray<PoolEntry40>(count_, heap);
    if (void* block = sead::allocFromHeap(WordSet::k3dsSize, heap, 4, sizeof(WordSet)))   // 0x0010CF28
        bits = new (block) WordSet(0x006F7E34, this, heap, 0x10);
}

// 0x004A7548
Pool48::Pool48(sead::Heap* heap) : listNext(&listNext), listPrev(&listNext) {
    entries = newArray<PoolEntry48>(0x100, heap);
    if (void* block = sead::allocFromHeap(WordSet::k3dsSize, heap, 4, sizeof(WordSet)))   // 0x0010CF28
        bits = new (block) WordSet(0x006F7FD8, this, heap, 0x10);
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
    if (held != 0 || most <= 0)
        return;
    for (Counter& c : counters)
        if (c.running) {
            c.count = int32_t(uint32_t(c.count) + 1);
            if (most <= c.count)
                c.running = 0;
        }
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
    [](void*) { notPorted(0x003524B0); },
    [](void*, Slot::Object*, const float*) { notPorted(0x00352034); },
};

Object70A500::Slot& Object70A500::slot(int32_t i) {
    if (uint32_t(i) >= uint32_t(count))
        return buffer[0];
    const int32_t at = first + i;
    return buffer[at >= most ? at - most : at];
}

// 0x004C8F04
void Object70A500::stepLinks(Object70A500* self) {
    if (!self)
        originalFaults(0x004C8F0C, "no singleton at 0x0070A500: +0x298 read through null");
    if (!self->m298)
        return;
    for (sead::ListNode* n = self->list.front(); n != self->list.end(); n = n->next)
        sLinkParts.step(static_cast<sead::TListNode<void>*>(n)->data);
    for (int32_t i = 0; i < self->count;) {
        Slot& s = self->slot(i);
        if (s.m04->m04 > 0) {
            sLinkParts.place(s.m00, s.m04, &s.m08);
            ++i;
            continue;
        }
        for (int32_t k = i; k < self->count - 1; ++k)
            self->slot(k) = self->slot(k + 1);
        --self->count;
    }
}

}  // namespace albw
