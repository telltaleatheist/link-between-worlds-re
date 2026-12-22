// The light singleton's two lights (light_ctrl.h), decompiled by hand.
#include "game/graphics/light_ctrl.h"

#include <cmath>
#include <cstring>
#include <new>

#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/graphics/render_mgr.h"
#include "game/sead/heap.h"
#include "game/sead/safe_string.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

const char* const kLightEffects[16] = {
    "hit_swordA", "hit_swordB", "rebound_swordA", "rebound_swordB", "rebound_shield", "hit_stamp",
    "getevent_normal", "rodfire", "rodfire_snow", "kandelaar", "rodfire", "treasurebox", "treasurebox",
    "rodfireball", "rodfireball_snow", "flash"};
uint32_t gLightEffectWords[2] = {};

namespace {

BchRef plus(BchRef r, uint32_t off) { return {r.section, r.offset + off}; }

// A word of a light's source as the original copies it: its bytes and, while it is still the file's, where it was
// read. FIX (A): no source (+0x6C null) is read through null, a fault at `pc`.
struct CopiedWord {
    uint8_t bytes[4];
    BchWordFrom from;
};
CopiedWord copiedWord(const LightInstance::Source& s, uint32_t off, uint32_t pc) {
    CopiedWord w{};
    if (s.instance) {
        std::memcpy(w.bytes, s.instance->bytes + off, 4);
        w.from = s.instance->from[off / 4];
    } else if (s.record.file) {
        std::memcpy(w.bytes, bchBytes(*s.record.file, plus(s.record.at, off), 4, pc), 4);
        w.from = {s.record.file, plus(s.record.at, off)};
    } else {
        originalFaults(pc, "a light with no source: its source read through null");
    }
    return w;
}
float sourceFloat(const LightInstance::Source& s, uint32_t off, uint32_t pc) {
    const CopiedWord w = copiedWord(s, off, pc);
    return albw_f32_from_bits(w.from.file ? bchWordAsRead(*w.from.file, w.from.at, pc) : albw_ctr::le32(w.bytes));
}

// One state's name and handlers (0x0069C664: the enter and execute handlers of each; every exit handler is +0x10's,
// none).
struct Row {
    const char* name;
    void (LightCtrl::*enter)();
    void (LightCtrl::*execute)();
};
const Row kRows[5] = {
    {"cState_Sleep", &LightCtrl::enterSleep, &LightCtrl::executeSleep},
    {"cState_FadeIn", &LightCtrl::enterFadeIn, &LightCtrl::executeFadeIn},
    {"cState_Loop", &LightCtrl::enterLoop, &LightCtrl::executeLoop},
    {"cState_FadeOut", &LightCtrl::enterFadeOut, &LightCtrl::executeFadeOut},
    {"cState_Manual", &LightCtrl::enterManual, &LightCtrl::executeManual},
};

// A copy added to a list as the original's push does: kept only while there is room (the copy is made either way).
void push(sead::PtrArrayImpl& a, void* p) {
    if (a.ptrNum < a.ptrNumMax)
        a.ptrs[a.ptrNum++] = p;
}

// The light at 0x0026F350 to 0x0026F3F0 matched to an effect's name: the same text (the original's pointers compared
// first, then each signed byte, up to 0x40001 of them). FIX (A): a name word that is not a pointer of the file, or a
// name running past its part, is read by the original where the PC has nothing of it (docs/fixes.md).
bool sameName(const LightInstance& e, const char* name) {
    const BchWordFrom& w = e.from[0];
    if (!w.file)
        originalFaults(0x0026F3CC, "a light's name word that is not the file's: read as an address");
    const BchTarget t = bchTarget(*w.file, w.at, 0x0026F3CC);
    const char* const text = reinterpret_cast<const char*>(t.host);
    if (text == name)
        return true;
    for (uint32_t k = 0; k <= 0x40000; ++k) {
        if (k >= t.room)
            originalFaults(0x0026F3CC, "a light's name past the end of its part");
        const int8_t a = int8_t(text[k]);
        const int8_t b = int8_t(name[k]);
        if (b != a)
            return false;
        if (b == 0)
            return true;
    }
    return false;
}

}  // namespace

// 0x002FF488: cleared (0x00110490), its four words from +0x30 set to -1, +0x6C and +0x29 cleared.
LightInstance::LightInstance() {
    for (uint32_t off = 0x30; off <= 0x3C; off += 4)
        setWord(off, 0xFFFFFFFFu);
}

uint32_t LightInstance::word(uint32_t off) const {
    const BchWordFrom& w = from[off / 4];
    return w.file ? bchWordAsRead(*w.file, w.at, 0) : albw_ctr::le32(bytes + off);
}

float LightInstance::floatAt(uint32_t off) const { return albw_f32_from_bits(word(off)); }

void LightInstance::setWord(uint32_t off, uint32_t value) {
    albw_ctr::putLe32(bytes + off, value);
    from[off / 4] = BchWordFrom{};
}

// A byte written into a word still the file's leaves the word's other bytes as the file's own: they are no pointer's
// (the colors and the kind's word are not relocated).
void LightInstance::setByte(uint32_t off, uint8_t value) {
    bytes[off] = value;
    from[off / 4] = BchWordFrom{};
}

void LightInstance::copyFrom(const H3dResource& file, BchRef record, uint32_t faultAt) {
    std::memcpy(bytes, bchBytes(file, record, 0x6C, faultAt), 0x6C);
    for (uint32_t w = 0; w < kWords; ++w)
        from[w] = {&file, plus(record, 4 * w)};
}

void LightInstance::copyFrom(const LightInstance& other) {
    std::memcpy(bytes, other.bytes, 0x6C);
    for (uint32_t w = 0; w < kWords; ++w)
        from[w] = other.from[w];
}

// 0x002FF068
void LightInstance::fadeToward(const Source& src, bool take, float t) {
    static const uint8_t kColors[12] = {0x34, 0x35, 0x36, 0x30, 0x31, 0x32, 0x38, 0x39, 0x3A, 0x3C, 0x3D, 0x3E};
    for (uint8_t off : kColors) {
        const int32_t c = bytes[off];
        int32_t v = albw_f32_to_s32(float(c) + float(-c) * t);
        if (v < 0)
            v = 0;
        else if (v > 0xFF)
            v = 0xFF;
        setByte(off, uint8_t(v));
    }
    const uint8_t kind = bytes[0x28];
    if (kind == 0xA || kind == 0xB) {
        if (take) {
            for (const auto& [off, pc] : {std::pair<uint32_t, uint32_t>{0x54, 0x002FF3B4}, {0x58, 0x002FF3BC}}) {
                const CopiedWord w = copiedWord(src, off, pc);
                std::memcpy(bytes + off, w.bytes, 4);
                from[off / 4] = w.from;
            }
        } else {
            for (const auto& [off, pc] : {std::pair<uint32_t, uint32_t>{0x54, 0x002FF3CC}, {0x58, 0x002FF3DC}}) {
                const float own = floatAt(off);
                setWord(off, albw_f32_bits(own + (sourceFloat(src, off, pc) - own) * t));
            }
        }
        const CopiedWord w = copiedWord(src, 0x4C, 0x002FF3F0);
        std::memcpy(bytes + 0x4C, w.bytes, 4);
        from[0x4C / 4] = w.from;
    }
    if (kind == 9 || kind == 0xB) {
        float d[3];
        static const uint32_t kPcs[3] = {0x002FF408, 0x002FF424, 0x002FF438};
        for (uint32_t i = 0; i < 3; ++i) {
            const float own = floatAt(0x40 + 4 * i);
            d[i] = own + t * (sourceFloat(src, 0x40 + 4 * i, kPcs[i]) - own);
            setWord(0x40 + 4 * i, albw_f32_bits(d[i]));
        }
        float lengthSq = d[0] * d[0];
        lengthSq = lengthSq + d[1] * d[1];
        lengthSq = lengthSq + d[2] * d[2];
        const float inverse = 1.0f / std::sqrt(lengthSq);
        setWord(0x40, albw_f32_bits(d[0] * inverse));
        setWord(0x44, albw_f32_bits(d[1] * inverse));
        setWord(0x48, albw_f32_bits(d[2] * inverse));
    }
}

// 0x00270DFC: the array over its own 16 places (0x0010B3EC).
LightList::LightList() { items.setBuffer(16, buffer); }

// 0x00270C14
void LightList::fill(BchResource* lights, sead::Heap* heap) {
    resource = lights;
    if (!lights)   // FIX (A) throughout: the original reads through null
        originalFaults(0x00270C2C, "no light set: its prepared file read through null");
    H3dResource* const h = lights->h3d;
    if (!h)
        originalFaults(0x00270C34, "a light set with no prepared file: its contents read through null");
    const uint32_t count = albw_ctr::le16(bchBytes(*h, {kBchContents, 0x40}, 2, 0x00270C38));
    for (uint32_t i = 0; i < count; ++i) {
        const BchRef record = bchTarget(*h, bchEntryAt(*h, 0x3C, i, 0x00270C50), 0x00270C54).ref;
        if (!(bchBytes(*h, plus(record, 0x28), 1, 0x00270C58)[0] & 8))
            continue;
        RenderMgr* const mgr = RenderMgr::sInstance;
        if (!mgr)
            originalFaults(0x00270C68, "no render manager: its LUT file read through null");
        BchResource* const luts = dynamic_cast<BchResource*>(mgr->lut);
        if (!luts)
            originalFaults(0x00270C6C, "no LUT file: its prepared file read through null");
        bindLightLuts(*h, record, luts->h3d);   // 0x003FD1EC
        void* const block = sead::allocFromHeap(LightInstance::k3dsSize, heap, 4, sizeof(LightInstance));   // 0x0010CF28
        LightInstance* const copy = block ? new (block) LightInstance() : nullptr;
        push(items, copy);
        if (!copy)
            originalFaults(0x00270CC0, "no room for a light's copy: its source written through null");
        copy->source.record = {h, record};
        copy->copyFrom(*h, record, 0x00270CC4);   // 0x0010E3C4
        const uint8_t kind = bchBytes(*h, plus(record, 0x28), 1, 0x00270CC8)[0];
        if (kind == 0xA || kind == 0xB)
            flags |= 4;
    }
    flags |= 1;
}

// 0x00270B6C
LightInstance* LightList::addCopy(sead::Heap* heap, const LightInstance* from) {
    void* const block = sead::allocFromHeap(LightInstance::k3dsSize, heap, 4, sizeof(LightInstance));   // 0x0010CF28
    LightInstance* const copy = block ? new (block) LightInstance() : nullptr;
    push(items, copy);
    if (!copy)   // FIX (A): the original writes through null
        originalFaults(0x00270BCC, "no room for the light's copy: its source written through null");
    copy->source.instance = from;
    if (!from)   // FIX (A): the original copies from address 0 (0x0010E3C4)
        originalFaults(0x0010E3D4, "no light to copy: copied from null");
    copy->copyFrom(*from);
    if (from->bytes[0x28] == 0xA || from->bytes[0x28] == 0xB)
        flags |= 4;
    return copy;
}

void LightList::clear() {
    flags &= ~1u;
    resource = nullptr;
    items.ptrNum = 0;
}

// 0x0026FCE8
LightCtrl::LightCtrl() {
    for (LightList*& l : lists) {
        void* const block = sead::allocFromCurrentHeap(LightList::k3dsSize, sizeof(LightList));   // 0x0010BAB4
        l = block ? new (block) LightList() : nullptr;
    }
    m50.setBuffer(4, m5C);
    state.owner = this;
    state.allocTables(5, nullptr, nullptr, 0x0026FDE4, 0x0026FE20);   // 0x0010BA78, filled from +0x58 and +0x10
    state.allocNames(5);
    for (int32_t i = 0; i < 5; ++i) {
        state.setStateName(i, sead::SafeString(kRows[i].name), 0x0010BEE4);   // 0x0010BEC4
        state.enter[i] = kRows[i].enter;
        state.execute[i] = kRows[i].execute;
        state.exit[i] = nullptr;
    }
}

// 0x0026F2F4. The light is never null here: its maker faults first (0x0026F300, object_0070bb18.cpp).
void LightCtrl::setUp(BchResource* lights, sead::Heap* heap) {
    if (!lists[0])   // FIX (A): the original writes the list's +0x4C through null
        originalFaults(0x00270C28, "no room for the light's first list: written through null");
    lists[0]->fill(lights, heap);   // 0x00270C14
    for (int8_t& e : effects)
        e = -1;
    for (uint32_t n = 0; n < 16; ++n) {
        int32_t i = 0;
        for (;; ++i) {
            const LightList* const l = lists[0];
            if (l->items.ptrNum <= i) {
                i = 0;   // not found: the first light's index
                break;
            }
            const LightInstance* const e = l->at(i);
            if (!e)   // FIX (A): a copy that had no room, read through null
                originalFaults(0x0026F374, "a light's copy that had no room: its name read through null");
            if (sameName(*e, kLightEffects[n]))
                break;
        }
        effects[n] = int8_t(i);
    }
    const LightInstance* const rodfire = lists[0]->at(effects[7]);
    if (!rodfire)   // FIX (A): no light at the index, read through null
        originalFaults(0x0026F45C, "no light for the effect at +0x37: read through null");
    gLightEffectWords[0] = rodfire->word(0x54);
    gLightEffectWords[1] = rodfire->word(0x58);
    if (!lists[1])   // FIX (A): the original clears the list's flags through null
        originalFaults(0x00270BF8, "no room for the light's second list: read through null");
    lists[1]->clear();   // 0x00270BF8
    LightInstance* const copy = lists[1]->addCopy(heap, lists[0]->items.ptrNum > 0 ? lists[0]->at(0) : nullptr);
    copy->setByte(0x29, 1);
    lists[1]->flags &= ~1u;
    state.changeState(0);   // 0x00660BA4
    m70 = 1;
}

// 0x0026F78C: the faded copy made the first effect's light's source (faded all the way, so taking its words) with
// its colors at 0.
void LightCtrl::enterSleep() {
    m08 = 0xFF;
    m40 = 0;
    if (!lists[1])   // FIX (A) throughout: the original reads through null
        originalFaults(0x0026F7AC, "no second list: read through null");
    LightInstance* const copy = lists[1]->items.ptrNum > 0 ? lists[1]->at(0) : nullptr;
    if (!copy)
        originalFaults(0x0026F7C0, "no copy in the second list: written through null");
    copy->setByte(0x29, 0);
    if (!lists[0])
        originalFaults(0x0026F7CC, "no first list: read through null");
    const LightInstance* const first = lists[0]->at(effects[0]);
    if (!first)
        originalFaults(0x0026F7E0, "no light at the first effect's index: read through null");
    copy->fadeToward(first->source, true, 1.0f);   // 0x002FF068
    m71 = 1;
    m6C = 0.0f;
}

// 0x0026F4D8: the flag at +0x71 set again in the state's first two frames (a signed compare of the frame count).
void LightCtrl::executeSleep() {
    if (static_cast<int32_t>(state.count) <= 1)
        m71 = 1;
}

void LightCtrl::enterFadeIn() { notPorted(0x0026F81C); }
void LightCtrl::executeFadeIn() { notPorted(0x0026F550); }
void LightCtrl::enterLoop() {}   // 0x0026F788: bx lr
void LightCtrl::executeLoop() { notPorted(0x0026FCC0); }
void LightCtrl::enterFadeOut() {}   // 0x0026F8D0: bx lr
void LightCtrl::executeFadeOut() { notPorted(0x0026F67C); }
void LightCtrl::enterManual() { notPorted(0x0026F8A4); }
void LightCtrl::executeManual() { notPorted(0x0026F654); }

}  // namespace display
}  // namespace albw
