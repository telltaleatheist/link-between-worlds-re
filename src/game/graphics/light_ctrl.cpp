// The light singleton's two lights (light_ctrl.h), decompiled by hand.
#include "game/graphics/light_ctrl.h"

#include <cmath>
#include <cstring>
#include <new>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/engine/vec_math.h"
#include "game/graphics/light_buffers.h"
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
// The +0x01 of each effect's 12 bytes at 0x0070BA58 (0x005C3F70): whether it holds once faded in, until no one asks
// for it; the others fade out at once.
static const bool kEffectHolds[16] = {false, false, false, false, false, false, true, true,
                                      true, true, true, true, true, true, true, true};

// The +0x00 of the same: an effect is not set off over one of a higher rank.
static const uint8_t kEffectRanks[16] = {0, 0, 0, 0, 0, 0, 1, 2, 2, 0, 1, 1, 2, 1, 1, 3};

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
uint8_t sourceByte(const LightInstance::Source& s, uint32_t off, uint32_t pc) {
    return copiedWord(s, off & ~3u, pc).bytes[off & 3];
}
// The word at `off` taken from the source as it is.
void takeWord(LightInstance& to, const LightInstance::Source& s, uint32_t off, uint32_t pc) {
    const CopiedWord w = copiedWord(s, off, pc);
    std::memcpy(to.bytes + off, w.bytes, 4);
    to.from[off / 4] = w.from;
}
// A color's byte as the VFP's conversion gives it, held to 0 to 255.
uint8_t colorByte(float v) {
    const int32_t i = albw_f32_to_s32(v);
    return uint8_t(i < 0 ? 0 : i > 0xFF ? 0xFF : i);
}
// The bytes of the four colors, in the order both fades go through them.
const uint8_t kColorBytes[12] = {0x34, 0x35, 0x36, 0x30, 0x31, 0x32, 0x38, 0x39, 0x3A, 0x3C, 0x3D, 0x3E};
// Where a fade reads its source's words, for the stops with no source.
struct SourceReads {
    uint32_t take54, take58, move54, move58, word4C, direction[3];
};
// The rest of both fades: for a spot's kinds (`reach`) +0x54 and +0x58 taken or moved toward the source's and +0x4C
// taken; for the kinds with a direction, that moved toward the source's and made unit length.
void fadeRest(LightInstance& l, const LightInstance::Source& src, bool take, float t, bool reach, const SourceReads& at) {
    if (reach) {
        if (take) {
            takeWord(l, src, 0x54, at.take54);
            takeWord(l, src, 0x58, at.take58);
        } else {
            for (const auto& [off, pc] : {std::pair<uint32_t, uint32_t>{0x54, at.move54}, {0x58, at.move58}}) {
                const float own = l.floatAt(off);
                l.setWord(off, albw_f32_bits(albw_vfp_mla(own, sourceFloat(src, off, pc) - own, t)));
            }
        }
        takeWord(l, src, 0x4C, at.word4C);
    }
    if (l.bytes[0x28] != 9 && l.bytes[0x28] != 0xB)
        return;
    float d[3];
    for (uint32_t i = 0; i < 3; ++i) {
        const float own = l.floatAt(0x40 + 4 * i);
        d[i] = albw_vfp_mla(own, t, sourceFloat(src, 0x40 + 4 * i, at.direction[i]) - own);
    }
    float lengthSq = d[0] * d[0];
    lengthSq = albw_vfp_mla(lengthSq, d[1], d[1]);
    lengthSq = albw_vfp_mla(lengthSq, d[2], d[2]);
    const float inverse = 1.0f / std::sqrt(lengthSq);
    for (uint32_t i = 0; i < 3; ++i)
        l.setWord(0x40 + 4 * i, albw_f32_bits(d[i] * inverse));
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

// The original's pointers compared first, then each signed byte, up to 0x40001 of them. FIX (A): a name word that is not a
// pointer of the file, or a name running past its part, is read by the original where the PC has nothing of it
// (docs/fixes.md).
bool LightInstance::named(const char* name, uint32_t readAt) const {
    const BchWordFrom& w = from[0];
    if (!w.file)
        originalFaults(readAt, "a light's name word that is not the file's: read as an address");
    const BchTarget t = bchTarget(*w.file, w.at, readAt);
    const char* const text = reinterpret_cast<const char*>(t.host);
    if (text == name)
        return true;
    for (uint32_t k = 0; k <= 0x40000; ++k) {
        if (k >= t.room)
            originalFaults(readAt, "a light's name past the end of its part");
        const int8_t a = int8_t(text[k]);
        const int8_t b = int8_t(name[k]);
        if (b != a)
            return false;
        if (b == 0)
            return true;
    }
    return false;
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
    for (uint8_t off : kColorBytes) {
        const int32_t c = bytes[off];
        setByte(off, colorByte(albw_vfp_mla(float(c), float(-c), t)));
    }
    const uint8_t kind = bytes[0x28];
    fadeRest(*this, src, take, t, kind == 0xA || kind == 0xB,
             {0x002FF3B4, 0x002FF3BC, 0x002FF3CC, 0x002FF3DC, 0x002FF3F0, {0x002FF408, 0x002FF424, 0x002FF438}});
}

// 0x002FEC08
void LightInstance::moveToward(const Source& src, bool take, float t) {
    for (uint8_t off : kColorBytes) {
        const int32_t c = bytes[off];
        setByte(off, colorByte(albw_vfp_mla(float(c), float(sourceByte(src, off, 0x002FEC10) - c), t)));
    }
    const uint8_t kind = bytes[0x28];
    fadeRest(*this, src, take, t, (kind == 0xA || kind == 0xB) && sourceByte(src, 0x28, 0x002FEF7C) != 9,
             {0x002FEF90, 0x002FEF98, 0x002FEFA8, 0x002FEFB8, 0x002FEFCC, {0x002FEFE4, 0x002FF000, 0x002FF014}});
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
        originalFaults(0x0010E4C8, "no light to copy: copied from null");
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
            if (e->named(kLightEffects[n], 0x0026F3CC))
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

const LightInstance* LightCtrl::effectLight(uint32_t noListAt, uint32_t noLightAt) const {
    if (!lists[0])   // FIX (A): the original reads through null
        originalFaults(noListAt, "no first list: read through null");
    const LightInstance* const l = lists[0]->at(effects[m08 < 16 ? m08 : 0]);
    if (!l)   // FIX (A): the original reads through null
        originalFaults(noLightAt, "no light at the effect's index: its source read through null");
    return l;
}

LightInstance& LightCtrl::copy(uint32_t noListAt, uint32_t noLightAt) const {
    if (!lists[1])   // FIX (A): the original reads through null
        originalFaults(noListAt, "no second list: read through null");
    LightInstance* const l = lists[1]->at(0);
    if (!l)   // FIX (A): the original reads or writes through null
        originalFaults(noLightAt, "no copy in the second list: read or written through null");
    return *l;
}

namespace {

// FIX (A), here and in `holds`: for a number that is no effect's (-1 with none) the original reads past its table.
uint8_t rankOf(uint8_t effect, uint32_t readAt) {
    if (effect >= 16)
        originalFaults(readAt, "a light set off with no such effect: its rank read outside the effects' table");
    return kEffectRanks[effect];
}

// Whether the effect `effect` holds.
bool holds(uint8_t effect, uint32_t readAt) {
    if (effect >= 16)
        originalFaults(readAt, "a fade with no effect: its row read outside the effects' table");
    return kEffectHolds[effect];
}

// How far a fade of `frames` frames is once this frame, its `count`th, is done.
float fadeShareOf(uint32_t count, float frames) { return float(int32_t(count + 1)) / frames; }

// The end of a fade as the original tests it, on the float's bits as a signed word: a NaN ends it unless its sign is set.
bool faded(float share) { return int32_t(albw_f32_bits(share)) >= 0x3F800000; }

}  // namespace

// 0x0026F4EC
void LightCtrl::start(uint8_t effect, const float at[3]) {
    if (m08 != 0xFF && rankOf(m08, 0x0026F508) > rankOf(effect, 0x0026F50C))
        return;
    m08 = effect;
    m40 = 0;
    for (int i = 0; i < 3; ++i)
        m44[i] = at[i];
    state.changeState(1);   // 0x00660BA4: FadeIn
}

// The copy given everything of the effect's light but its colors, which start at 0.
void LightCtrl::enterFadeIn() {
    m73 = 0;
    const LightInstance* const from = effectLight(0x0026F840, 0x0026F85C);
    copy(0x0026F860, 0x002FF06C).fadeToward(from->source, true, 1.0f);   // 0x002FF068
    copy(0x0026F880, 0x0026F898).setByte(0x29, 1);
}

void LightCtrl::executeFadeIn() {
    const bool hold = holds(m08, 0x0026F570);
    const float t = fadeShareOf(state.count, m08 == 0xF ? 60.0f : m08 == 0xC ? 30.0f : hold ? 8.0f : 3.0f);
    const LightInstance* const from = effectLight(0x0026F5BC, 0x0026F5D8);
    copy(0x0026F5DC, 0x002FEC0C).moveToward(from->source, true, t);   // 0x002FEC08
    m71 = 1;
    if (faded(t))
        state.changeState(hold ? 2 : 3);
}

void LightCtrl::enterLoop() {}   // 0x0026F788: bx lr

void LightCtrl::executeLoop() {
    m71 = 1;
    if (!m72)
        state.changeState(3);
}

void LightCtrl::enterFadeOut() {}   // 0x0026F8D0: bx lr

void LightCtrl::executeFadeOut() {
    const float t = fadeShareOf(state.count, holds(m08, 0x0026F6A4) ? 30.0f : 20.0f);
    const LightInstance* const from = effectLight(0x0026F6D4, 0x0026F6F0);
    copy(0x0026F6F4, 0x002FF06C).fadeToward(from->source, false, t);   // 0x002FF068
    m71 = 1;
    if (faded(t))
        state.changeState(0);
}

void LightCtrl::enterManual() {
    m73 = 0;
    copy(0x0026F8B0, 0x0026F8C8).setByte(0x29, 1);
}

void LightCtrl::executeManual() {
    m71 = 1;
    if (!m72)
        state.changeState(0);
}

// 0x0026F910
void LightCtrl::step() {
    if (!m70)
        return;
    if (m73)
        m71 = 0;
    state.executeState(0x0026F974);
    const int32_t points = m50.ptrNum;
    if ((m08 == 7 || m08 == 8) && state.current >= 1 && points != 0) {
        const auto at = [this](int32_t i) { return static_cast<const float*>(m50.ptrs[i]); };
        float middle[3] = {0.0f, 0.0f, 0.0f};   // 0x007A9260
        for (int32_t i = 0; i < points; ++i) {
            if (!at(i))   // FIX (A): the original reads through null
                originalFaults(0x00115C58, "a light's point that is null: read through null");
            vec3_add(middle, middle, at(i));
        }
        float spread = 0.0f;
        if (points > 1) {
            vec3_scale(middle, middle, 1.0f / float(points));
            const float x = middle[0] - at(0)[0], y = middle[1] - at(0)[1], z = middle[2] - at(0)[2];
            spread = std::sqrt(albw_vfp_mla(albw_vfp_mla(x * x, y, y), z, z));
        }
        const float share = 0.07f;   // 0x0026FB28
        for (int i = 0; i < 3; ++i)
            m44[i] = albw_vfp_mla(m44[i], middle[i] - m44[i], share);
        m6C = albw_vfp_mla(m6C, spread - m6C, share);
        LightInstance& l = copy(0x0026FAD4, 0x0026FAF4);
        l.setWord(0x54, albw_f32_bits(m6C + albw_f32_from_bits(gLightEffectWords[0])));
        l.setWord(0x58, albw_f32_bits(m6C + albw_f32_from_bits(gLightEffectWords[1])));
    }
    m72 = 0;
    m50.ptrNum = 0;
}

// 0x0026F16C
LightInstance* LightCtrl::hold(const float position[3]) {
    m08 = 0xF;
    m72 = 1;
    std::memcpy(m44, position, sizeof m44);
    if (state.current != 4)
        state.changeState(4);   // inline
    if (!lists[1])   // FIX (A): the original reads through null
        originalFaults(0x0026F2D4, "no second list: read through null");
    return lists[1]->at(0);
}

}  // namespace display
}  // namespace albw
