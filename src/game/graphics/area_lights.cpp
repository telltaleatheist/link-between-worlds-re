// The lights each area of a place is given, and those of a dark one, decompiled by hand (docs/lighting-setup.md, "An area's
// lights" and "A dark place"). Each originalFaults here is FIX (A) (docs/fixes.md).
#include <cstring>
#include <new>

#include "crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070bb18.h"
#include "game/common/world_objects.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/bch_file.h"
#include "game/graphics/calc_parts.h"
#include "game/graphics/light_block.h"
#include "game/graphics/light_ctrl.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/scene_env.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/safe_string.h"

namespace albw {

namespace {

const float kBlack[4] = {0.0f, 0.0f, 0.0f, 1.0f};   // sead's Color4f::cBlack (0x0079DFAC)
constexpr uint32_t kSets = 51;                      // the color sets at +0x284

// The kind of light that shines from a place and reaches so far.
constexpr uint8_t kFromPlace = 0xA;

}  // namespace

// ---- the entry's sets -----------------------------------------------------------------------------------------------

Object70BB18Entry* Object70BB18::areaEntry(int32_t area, uint32_t pc) const {
    for (int32_t i = 0; i < m90; ++i) {
        if (!m98[i])
            originalFaults(pc, "no entry in its place: its area read through null");
        if (m98[i]->m06 == area)
            return m98[i];
    }
    return nullptr;
}

void Object70BB18Entry::markRow(uint32_t number, uint32_t pc) {
    const display::LightBuffers& to = Object70BB18::sInstance->buffers;
    const display::LightBlock b = display::LightBlock::of(to);
    *b.host(b.base3ds + uint32_t(to.lights - to.block) + 0x278 * uint32_t(uint16_t(number)), 1, pc) |= 1;
}

void Object006E62DC::addItem(uint16_t set, int8_t place, uint32_t pc) {
    for (int32_t i = 0; i < count; ++i)
        if (items[i].set == set && items[i].m02 == 0)
            return;
    if (count >= kItems)
        originalFaults(pc, "no room for one more color set to place: written through null");
    Item& item = items[count++];
    item.set = set;
    item.place = place;
    item.m02 = 0;
}

// 0x001B7660
void Object70BB18Entry::giveLights(uint32_t place, display::LightList* list, const float color[4], sead::Heap* heap) {
    giveSet(place, list, color);   // 0x001B78E0
    const uint32_t number = sets[place < 6 ? place : 0]->m04;
    const display::LightInstance* const first = list->at(0);
    if (!first)
        originalFaults(0x001B769C, "a light file with no light in it: its kind read through null");
    if (first->bytes[0x28] == kFromPlace) {
        if (!m24) {
            void* const block = sead::allocFromHeap(Object006E62DC::k3dsSize, heap, 4, sizeof(Object006E62DC));   // 0x0010CF28
            m24 = block ? new (block) Object006E62DC() : nullptr;
        }
        // Which of its places: the second is the environment's "isfixed_ch", the third its "isfixed".
        int8_t from = 1;
        if (place == 3) {
            from = 2;
        } else if (place == 5) {
            from = 0;
        } else if (place == 4) {
            const Object00709DF8* const world = Object00709DF8::sInstance;
            from = world && world->room.kind == 3 && world->room.number == 4 ? 2 : 0;
        }
        if (!m24)
            originalFaults(0x001B77B4, "no room for what gives an area's lights their places: its vtable read through null");
        m24->readFollow();   // slot +0x14
        m24->addItem(uint16_t(number), from, 0x001B7840);
        m24->flags |= Object006E62DC::kOn;
    }
    markRow(number, 0x001B7878);
}

// 0x001B7070
void Object70BB18Entry::giveDarkness(display::BchResource* file, sead::Heap* heap) {
    if (!m20) {
        void* const block = sead::allocFromHeap(Object006E757C::k3dsSize, heap, 4, sizeof(Object006E757C));   // 0x0010CF28
        m20 = block ? new (block) Object006E757C() : nullptr;   // 0x0039AE10
        if (!m20)
            originalFaults(0x00270C28, "no room for a dark area's lights: their file written through null");
    }
    display::LightList* const shown = m20->setUp(file, heap);   // 0x0039ABB8
    m20->readFollow();                                          // slot +0x14
    static const struct {
        uint32_t place, markAt, addAt;
    } kDark[3] = {{0, 0x001B7190, 0x001B721C}, {2, 0x001B7190, 0x001B721C}, {3, 0x001B72CC, 0x001B7354}};
    for (const auto& dark : kDark) {
        giveSet(dark.place, shown, kBlack);
        const uint32_t number = sets[dark.place]->m04;
        markRow(number, dark.markAt);
        m20->addItem(uint16_t(number), 0, dark.addAt);
    }
    m20->flags |= Object006E62DC::kOn;
}

// ---- the lists of lights ---------------------------------------------------------------------------------------------

// 0x0016C588
display::LightList* Object70BB18::listOf(const sead::SafeString& name) {
    for (int32_t i = 0; i < items7CNum; ++i) {
        Object70BB18Item* const item = items7C[i];
        if (!item)
            originalFaults(0x0016C5B8, "no list of lights in its place: its flags read through null");
        if (!(item->list.flags & 1))
            continue;
        const char* text = "";   // sead's empty text (0x00725974)
        if (display::BchResource* const file = item->list.resource) {   // 0x0053AD64
            file->name.assureTermination();
            text = file->name.cstr();
        }
        if (display::sameText(text, name.cstr()))
            return &item->list;
    }
    display::BchResource* const file = loadLightSet(name);   // 0x0016B2E4
    if (!file)
        return nullptr;
    Object70BB18Item* item = nullptr;
    if (items7CNum < items7CMax) {
        item = items7CFree;
        if (item) {
            items7CFree = item->m00;
            item = new (item) Object70BB18Item;   // 0x00270DFC
        }
        items7C[items7CNum++] = item;
    }
    if (!item)
        originalFaults(0x00270C28, "no room for one more list of lights: its file written through null");
    item->list.fill(file, heaps[mF94]);   // 0x00270C14
    return &item->list;
}

// 0x0016B110
bool Object70BB18::giveAreaLights(Object70BB18* self, uint32_t place, int32_t area, const sead::SafeString& name, const float color[4]) {
    if (!self)
        originalFaults(0x0016C594, "no light singleton: its lists of lights read through null");
    display::LightList* const list = self->listOf(name);
    if (!list)
        return false;
    Object70BB18Entry* const entry = self->areaEntry(area, 0x0016B15C);
    if (!entry)
        return false;
    entry->giveLights(place, list, color, self->heaps[self->mF94]);
    return true;
}

// 0x0016C494
bool Object70BB18::giveAreaDarkness(Object70BB18* self, const sead::SafeString& name, int32_t area) {
    display::BchResource* const file = loadLightSet(name);
    if (!file)
        return false;
    if (!self)
        originalFaults(0x0016C4AC, "no light singleton: its entries read through null");
    if (Object70BB18Entry* const entry = self->areaEntry(area, 0x0016C4D4))
        entry->giveDarkness(file, self->heaps[self->mF94]);
    return true;
}

// ---- a dark place's lights ------------------------------------------------------------------------------------------

// 0x0039ABB8
display::LightList* Object006E757C::setUp(display::BchResource* file, sead::Heap* heap) {
    static const char* const kNames[kLevels] = {"L0_K0", "L0_K1", "L1_K0", "L1_K1", "L2"};   // 0x0074F698
    all.fill(file, heap);   // 0x00270C14
    for (int32_t k = 0; k < kLevels; ++k) {
        levelLights[k] = 0;
        for (int32_t i = 0; i < all.items.ptrNum; ++i) {
            const display::LightInstance* const light = all.at(i);
            if (!light)
                originalFaults(0x0039ACA0, "a light's copy that had no room: its name read through null");
            if (light->named(kNames[k], 0x0039ACF8)) {
                levelLights[k] = int8_t(i);
                break;
            }
        }
    }
    shown.clear();                          // 0x00270BF8
    shown.addCopy(heap, all.at(0));         // 0x00270B6C
    shown.flags |= 1;
    return &shown;
}

// 0x0039A8C8
void Object006E757C::moveFollow(float share) {
    const float far = level == 0 ? 2.0f : level == 4 ? 5.0f : 0.6f;
    const float fast = level == 4 ? 0.1f : 1.0f;
    distance = albw_vfp_mla(distance, far - distance, share);
    rate = albw_vfp_mla(rate, fast - rate, share);
    wantedRate = fast;
}

// 0x0039ADF0
void Object006E757C::readFollow() {
    if (fadeCount >= fadeFrames)
        moveFollow(1.0f);
}

// 0x0039A96C
void Object006E757C::beforeStep() {
    const bool held = Object0070FB60::sInstance && Object0070FB60::hasItem(Object0070FB60::sInstance, 0xC);   // 0x00556A44
    const int32_t now = litCount >= 2 ? 4 : (litCount == 1 ? 2 : 0) + (held ? 1 : 0);
    // A change takes 120 frames, the first after the place is entered one.
    if (!(flags & kPlaced) || level != now) {
        fadeFrames = flags & kPlaced ? 120 : 1;
        fadeStep = 1.0f / float(fadeFrames);
        level = now;
        fadeCount = 0;
    }
    Object70BB18* const lights = Object70BB18::sInstance;
    if (held) {
        if (!lights)
            originalFaults(0x0039AA24, "a dark area with no light singleton: written through null");
        lights->mFA9 = 0;
        lights->mFAA = 0;
    }
    if (fadeCount < fadeFrames) {
        ++fadeCount;
        const float share = fadeFrames > fadeCount ? float(fadeCount) * fadeStep : 1.0f;
        const display::LightInstance* const wanted = all.at(levelLights[uint32_t(level) < uint32_t(kLevels) ? level : 0]);
        if (!wanted)
            originalFaults(0x0039AA98, "a dark area with no light for its level: its source read through null");
        display::LightInstance* const light = shown.at(0);
        if (!light)
            originalFaults(0x002FEC0C, "a dark area with no light to show: read through null");
        light->moveToward(wanted->source, false, share);   // 0x002FEC08
        moveFollow(share);
        const display::AssetSingleton* const assets = display::AssetSingleton::sInstance;
        if (!assets)
            originalFaults(0x0053AD8C, "a dark area with no asset singleton: its colors read through null");
        const display::EnvColors& c = assets->colors;
        const uint32_t word = c.list(3)[uint32_t(c.counts[3]) > uint32_t(level) ? level : 0];   // 0x0053AD7C
        float color[4];
        for (int i = 0; i < 4; ++i)
            color[i] = float(uint8_t(word >> 8 * i)) * 0.003921568859368563f;   // 1/255
        for (int32_t i = 0; i < count; ++i) {
            if (!lights)
                originalFaults(0x0049C178, "a dark area with no light singleton: its color sets read through null");
            LightColorSet& set = lights->colors284[items[i].set < kSets ? items[i].set : 0];
            display::mixColors(set.colors[0], set.colors[0], color, share);   // 0x0049C154
            lights->mFA4 = 1;
        }
        shown.flags |= 2;
    }
    litCount = 0;
}

namespace display {

// ---- an area's lights -----------------------------------------------------------------------------------------------

// 0x00270E38
void AssetSingleton::giveAreaSets(int32_t area) {
    Object70BB18* const lights = Object70BB18::sInstance;
    // The area's own environment is asked before the three in use when it is an "obj" one, else in the place of the one of its kind.
    const SceneEnv* own = nullptr;
    const bool stands = area >= 0 && environmentAt(area).kind < 3;
    const auto placeOf = [](int8_t kind) { return uint32_t(int32_t(kind)) < 3 ? kind : 0; };
    if (stands)
        inUse[placeOf(environmentAt(area).kind)] = &environmentAt(area);
    else if (area >= 0)
        own = &environmentAt(area);

    const auto darken = [&](const SceneEnv& e, uint32_t pc) {
        if (!e.m57C || !Object70BB18::giveAreaDarkness(lights, sead::SafeString(static_cast<const NamedSceneEnv&>(e).envName.cstr()), area))   // 0x0016C494
            return false;
        m7CD8 = &e;
        if (Object70BB18Entry* const entry = lights->areaEntry(area, pc))
            entry->m35 = e.m57F;
        return true;
    };
    bool dark = own && darken(*own, 0x00270F70);
    if (!dark) {
        if (!inUse[2])
            originalFaults(0x00270F94, "no environment of a stage in use: whether it is dark read through null");
        dark = darken(*inUse[2], 0x00270FF8);
    }

    // The color: the first "amb" of the area's own, the stage's, the kind's and the common one.
    float color[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    if (!dark) {
        const SceneEnv* from = own && albw_fcmp_gt(own->ambient[3], 0.0f) ? own : nullptr;
        for (int i = 2; i >= 0 && !from; --i) {
            if (!inUse[i])
                originalFaults(0x002710CC, "an environment in use never set: its color read through null");
            if (albw_fcmp_gt(inUse[i]->ambient[3], 0.0f))
                from = inUse[i];
        }
        if (from)
            std::memcpy(color, from->ambient, sizeof color);
    }

    // A set's lights: the file of the first of them that names one that is there.
    const auto give = [&](uint32_t place, const sead::FixedSafeString<64>& name) {
        return name.cstr()[0] != '\0' && Object70BB18::giveAreaLights(lights, place, area, sead::SafeString(name.cstr()), color);   // 0x0016B110
    };
    // In a dark area the first, third and fourth sets are the darkness's.
    for (int k = dark ? 1 : 0; k < (dark ? 2 : 3); ++k) {
        bool given = own && give(uint32_t(k), own->characters[k]);
        for (int i = 2; i >= 0 && !given; --i) {
            if (!inUse[i])
                originalFaults(0x002711BC, "an environment in use never set: its lights read through null");
            given = give(uint32_t(k), inUse[i]->characters[k]);
        }
    }
    for (int k = dark ? 1 : 0; k < 3; ++k) {
        bool given = own && give(uint32_t(k + 3), own->backgrounds[k]);
        for (int i = 2; i >= 0 && !given; --i) {
            if (!inUse[i])
                originalFaults(0x002712AC, "an environment in use never set: its background's lights read through null");
            given = give(uint32_t(k + 3), inUse[i]->backgrounds[k]);
        }
    }
    if (stands)
        inUse[placeOf(environmentAt(area).kind)] = environments[placeOf(environmentAt(area).kind)];
}

}  // namespace display
}  // namespace albw
