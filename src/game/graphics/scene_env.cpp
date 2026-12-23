#include "game/graphics/scene_env.h"

#include <cstring>

#include "game/app/resource_root.h"
#include "game/common/byaml_iter.h"
#include "game/common/not_ported.h"
#include "game/sead/frame_heap.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"

namespace albw {
namespace display {

namespace {

// The keys, as the static initializer 0x005C4138 makes them (sead::SafeStrings at 0x0074F73C on).
const char* const kKindKeys[4] = {"cmn", "crs", "stg", "obj"};    // 0x0074F78C
const char* const kCharacterKeys[3] = {"ch0", "ch1", "ch2"};      // 0x0074F73C
const char* const kBackgroundKeys[3] = {"bg0", "bg1", "bg2"};     // 0x0074F754
const char* const kFogKeys[2] = {"fog0", "fog1"};                 // 0x0074F77C
const char* const kFixedKeys[2] = {"isfixed_ch", "isfixed"};      // 0x0074F76C

float bitsToFloat(uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

// The clamp of "amb" (vcmpe, then the lower and upper bound): a NaN is kept.
float clamp01(float v) {
    if (v < 0.0f)
        return 0.0f;
    return v > 1.0f ? 1.0f : v;
}

// A string key's text copied in (0x001B8290's inlined copy): at most 63 characters.
bool takeString(const ByamlIter& entry, const char* key, sead::FixedSafeString<64>& to) {
    const char* text = nullptr;
    if (!entry.tryGetStringByKey(&text, key))
        return false;
    to.copy(sead::SafeString(text));
    return true;
}

}  // namespace

constexpr int32_t EnvColors::kCounts[4];
constexpr uint32_t EnvColors::kOffsets[4];

// 0x0016A878
EnvColors::EnvColors() {
    for (int i = 0; i < 4; ++i) {
        counts[i] = kCounts[i];
        for (int32_t k = 0; k < kCounts[i]; ++k)
            list(i)[k] = 0xFFFFFFFFu;   // 0x0016A7DC
    }
    fill();
}

// 0x0016A65C
void EnvColors::fill() {
    static constexpr uint32_t kValues[4] = {0xFF000000u, 0xFF808080u, 0xFFB39999u, 0xFF000000u};
    for (int i = 0; i < 4; ++i)
        for (int32_t k = 0; k < counts[i]; ++k)
            list(i)[k] = kValues[i];
}

// 0x0016A508
void EnvColors::read(const ByamlIter& root) {
    static const char* const kListKeys[4] = {"mat", "shd", "sdw", "damb"};   // 0x0070B908
    fill();
    ByamlIter it;
    for (int i = 0; i < 4; ++i) {
        if (!root.tryGetIterByKey(&it, kListKeys[i]))
            continue;
        for (int32_t k = 0; k < counts[i]; ++k) {
            for (int32_t part = 0; part < 4; ++part) {
                int32_t v;
                if (!it.tryGetIntByIndex(&v, 4 * k + part))
                    continue;
                uint32_t& word = list(i)[k];   // the original's inlined bounds check (k < the count) always holds
                const uint32_t shift = 8u * uint32_t(part);
                word = (word & ~(0xFFu << shift)) | (uint32_t(uint8_t(v)) << shift);
            }
        }
    }
}

// 0x001B8114
void SceneEnv::loadColorSet() {
    if (colorSet.buffer[0] == '\0')
        return;
    ResourceRoot* root = ResourceRoot::sInstance;
    if (!root)
        originalFaults(0x001B8150, "no resource root: its heap is read through null");
    sead::FrameHeap* heap = sead::FrameHeap::create(0x2800, "tmp", root->currentHeap, -1, false);
    sead::FixedSafeString<128> path;
    path.copy(sead::SafeString("Byaml/ColorSet/"), -1);
    path.append(colorSet, -1);
    sead::ResourceLoadArg arg;
    arg.path = sead::SafeString(path.cstr());
    arg.heap = heap;
    arg.heap2 = heap;
    arg.alignment = 0x20;
    arg.archiveName = "World";
    arg.b34 = 7;
    arg.b35 = 4;
    arg.b36 = 0xF;
    arg.b37 = 1;
    arg.b38 = 1;
    if (sead::NamedResource* file = root->load(arg))
        colors.read(ByamlIter(file->data, file->dataSize));
    if (!heap)
        originalFaults(0x001B8258, "no room for the color set's frame heap: its vtable is read through null");
    heap->destroy();
}

// 0x001B8C78
SceneEnv::SceneEnv(uint32_t address3ds_) : address3ds(address3ds_) {}

// 0x001B8B1C
void SceneEnv::reset() {
    changed = 0;
    m582 = 0;
    m57F = 0;
    m57C = 0;
    fixedFlags = 0;
    m574 = 0xFFFF;
    m576 = 0;
    m579 = 1;
    m578 = -1;
    follow = 0;
    effect[0] = effect[1] = effect[2] = 0.0f;
    for (auto& s : characters)
        s.buffer[0] = '\0';
    for (auto& s : backgrounds)
        s.buffer[0] = '\0';
    for (auto& s : fogs)
        s.buffer[0] = '\0';
    postEffect.buffer[0] = '\0';
    postEffectFlags = 0;
    colorSet.buffer[0] = '\0';
    // sead's Color4f::cBlack (0x0079DFAC) without its alpha, which the word 0 then replaces.
    ambient[0] = ambient[1] = ambient[2] = 0.0f;
    ambient[3] = 0.0f;
    for (auto& v : fixed)
        v[0] = v[1] = v[2] = 0.0f;   // sead's Vector3f::zero (0x007A9260)
    m584 = 0;
    wasReset = true;
}

// 0x001B8290
void SceneEnv::read(const ByamlIter& entry) {
    if (kind < 0) {
        for (int8_t i = 0; i < 4; ++i) {
            int32_t v;
            if (entry.tryGetIntByKey(&v, kKindKeys[i])) {
                kind = i;
                kindSet = true;
                break;
            }
        }
    }

    // The stack word "amb"'s parts are read into: the "sw" iterator's first word (the file's address once that
    // iterator is taken, else 0), then each part read, so a part the entry lacks takes the one before it.
    uint32_t scratch = 0;
    ByamlIter sw;
    if (entry.tryGetIterByKey(&sw, "sw")) {   // 0x0070BCA8
        scratch = sw.data ? sead::Heap::address3ds(sw.data) : 0;
        int32_t v;
        if (sw.tryGetIntByIndex(&v, 0))
            m578 = int8_t(v < -1 ? -1 : (v > 5 ? 5 : v));
        if (sw.tryGetIntByIndex(&v, 1))
            m576 = uint16_t(v);
        if (sw.tryGetIntByIndex(&v, 2))
            m574 = uint16_t(v);
        bool b;
        if (sw.tryGetBoolByIndex(&b, 3))
            m579 = b ? 1 : 0;
    }

    for (int i = 0; i < 3; ++i)
        if (takeString(entry, kCharacterKeys[i], characters[i]))
            changed = 1;
    for (int i = 0; i < 3; ++i)
        if (takeString(entry, kBackgroundKeys[i], backgrounds[i]))
            changed = 1;
    if (kind != 3)
        for (int i = 0; i < 2; ++i)
            if (takeString(entry, kFogKeys[i], fogs[i]))
                changed = 1;

    const char* text = nullptr;
    if (entry.tryGetStringByKey(&text, "clr")) {   // 0x0070BC98
        colorSet.copy(sead::SafeString(text), -1);
        loadColorSet();
        changed = 1;
    }

    ByamlIter it;
    if (entry.tryGetIterByKey(&it, "amb")) {   // 0x0070BCA0
        for (int i = 0; i < 3; ++i) {
            float v;
            if (it.tryGetFloatByIndex(&v, i))
                std::memcpy(&scratch, &v, 4);
            ambient[i] = clamp01(bitsToFloat(scratch));
        }
        ambient[3] = 1.0f;
        changed = 1;
    }

    follow = 0;
    fixedFlags = 0;
    for (int i = 0; i < 2; ++i) {
        if (entry.tryGetIterByKey(&it, kFixedKeys[i])) {
            fixedFlags = uint8_t(fixedFlags | (1u << i));
            for (int k = 0; k < 3; ++k)
                it.tryGetFloatByIndex(&fixed[i][k], k);
            changed = 1;
        }
    }
    int32_t v;
    if (entry.tryGetIntByKey(&v, "follow"))   // 0x0070BC78
        follow = uint8_t(v);

    postEffectFlags = 0;
    postEffect.buffer[0] = '\0';
    if (entry.tryGetStringByKey(&text, "pe")) {   // 0x0070BCB0
        postEffect.copy(sead::SafeString(text), -1);
        changed = 1;
    } else if (entry.tryGetIntByKey(&v, "no_pe")) {   // 0x0070BCB8
        postEffectFlags |= 1;
        changed = 1;
    }
    if (entry.tryGetIterByKey(&it, "peclr")) {   // 0x0070BCC0
        postEffectFlags |= 2;
        for (int k = 0; k < 4; ++k)
            it.tryGetFloatByIndex(&postEffectColor[k], k);
        changed = 1;
    }

    effect[0] = effect[1] = effect[2] = 0.0f;
    float e[3] = {0.0f, 0.0f, 0.0f};
    if (entry.tryGetIterByKey(&it, "eft")) {   // 0x0070BCC8
        for (int k = 0; k < 3; ++k)
            it.tryGetFloatByIndex(&e[k], k);
        if (e[2] != 0.0f) {
            effect[0] = e[0];
            effect[1] = e[1];
            effect[2] = e[2];
        }
    }
}

// 0x00387E0C
void NamedSceneEnv::reset() {
    SceneEnv::reset();
    m57F = 0;
    envName.copy("cmn_darkness.bch", -1);   // 0x0069C744
}

// 0x00387D10, inline in the switch one's
void NamedSceneEnv::read(const ByamlIter& entry) {
    m57F = 0;
    m57C = 0;
    bool b;
    if (entry.tryGetBoolByKey(&b, "isdark"))   // 0x0070BC80
        m57C = b ? 1 : 0;
    if (m57C) {
        changed = 1;
        if (entry.tryGetBoolByKey(&b, "darkbgsp"))   // 0x0070BC88
            m57F = b ? 1 : 0;
        takeString(entry, "dlgt", envName);   // 0x0070BC90
    }
    SceneEnv::read(entry);
}

// 0x00300780
void SwitchSceneEnv::reset() {
    NamedSceneEnv::reset();
    count = 0;
}

// 0x0030059C
void SwitchSceneEnv::read(const ByamlIter& entry) {
    ByamlIter list;
    if (entry.tryGetIterByKey(&list, "areaId")) {
        int32_t v;
        for (int32_t i = 0; list.tryGetIntByIndex(&v, i); ++i)
            if (count < capacity)
                numbers[count++] = int16_t(v);
    }
    NamedSceneEnv::read(entry);
}

}  // namespace display
}  // namespace albw
