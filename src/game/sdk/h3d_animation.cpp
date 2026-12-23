#include "game/sdk/h3d_animation.h"

#include "game/common/not_ported.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::le32;
using albw_ctr::le16;

BchRef plus(BchRef r, uint32_t off) { return {r.section, r.offset + off}; }

// Where entry `i` of a list is (the list's pointer word at `listAt`), read as the original reads it.
BchRef entryOf(const H3dResource& h, BchRef listAt, uint32_t i, uint32_t listPc, uint32_t entryPc) {
    const BchTarget list = bchTarget(h, listAt, listPc);
    const BchRef word = plus(list.ref, 4 * i);
    bchBytes(*list.file, word, 4, entryPc);
    return bchTarget(*list.file, word, entryPc).ref;
}

// The read places of one of the three binders (0x003FA0B0, 0x003FA1C8, 0x003FA2E0, the same code but for the record's
// offset of the model's name tree).
struct BindPlaces {
    uint32_t countAt;   // in the model's record: the count, the tree's pointer 4 bytes on
    uint32_t count, list, entry, kind, name;
};
constexpr BindPlaces kBind[3] = {
    {0x74, 0x003FA1E0, 0x003FA200, 0x003FA204, 0x003FA208, 0x003FA214},   // bones
    {0x38, 0x003FA0C8, 0x003FA0E8, 0x003FA0EC, 0x003FA0F0, 0x003FA0FC},   // materials
    {0x88, 0x003FA2F8, 0x003FA31C, 0x003FA320, 0x003FA324, 0x003FA330},   // shapes
};

}  // namespace

void h3dInitTargets(H3dTargets& t, uint16_t* data, uint32_t count) {
    t.data = data;
    t.size = count;
    if (count && !data)
        originalFaults(0x003FA418, "no room for an animation's targets: written through null");
    for (uint32_t i = 0; i < count; ++i)
        data[i] = 0xFFFF;
}

// 0x003FAF74
void h3dInitFrames(H3dFrames& f, H3dFrame* data, uint32_t count) {
    f.data = data;
    f.size = count;
    if (count && !data)
        originalFaults(0x003FAFA4, "no room for an animation's frames: written through null");
    for (uint32_t i = 0; i < count; ++i) {
        data[i].from = 0.0f;
        data[i].until = 0.0f;
        data[i].key = 0;
        data[i].rounds = 0;
    }
}

// 0x003FAEF8
void h3dClearFrames(const H3dFrames& f) {
    for (uint32_t i = 0; i < f.size; ++i) {
        f.data[i].from = 0.0f;
        f.data[i].until = 0.0f;
        f.data[i].key = 0;
        f.data[i].rounds = 0;
    }
}

void h3dInitTextures(H3dTextures& t, BchWordFrom* data, uint32_t count) {
    t.data = data;
    t.size = count;
    if (count && !data)
        originalFaults(0x003FB1C0, "no room for an animation's textures: written through null");
    for (uint32_t i = 0; i < count; ++i)
        data[i] = BchWordFrom{};
}

uint32_t h3dBindTargets(H3dTargets& t, const H3dResource& h, BchRef animation, const H3dResource& modelFile, BchRef model,
                        H3dTargetKind kind) {
    const BindPlaces& at = kBind[int(kind)];
    const uint32_t count = le32(bchBytes(h, plus(animation, 0x10), 4, at.count));
    if (count > t.size)
        return 0x80000001;
    bool missing = false, matched = false;
    for (uint32_t i = 0; i < count; ++i) {
        const BchRef entry = entryOf(h, plus(animation, 0xC), i, at.list, at.entry);
        if (le16(bchBytes(h, entry, 6, at.kind) + 4) == 0x30) {
            t.data[i] = 0;
            matched = true;
            continue;
        }
        uint32_t length = 0;
        const char* const name = bchName(h, entry, length, at.name);   // 0x00103CBC
        const uint16_t k = findName(modelFile, plus(model, at.countAt), name, length);   // 0x00564ABC
        t.data[i] = k;
        if (k == 0xFFFF)
            missing = true;
        else
            matched = true;
    }
    for (uint32_t i = count; i < t.size; ++i)
        t.data[i] = 0xFFFF;
    if (!matched)
        return 0x80008000;
    return missing ? 0x4000 : 0;
}

uint32_t h3dBindTextures(H3dTextures& t, const H3dResource& h, BchRef animation, const H3dResource& file) {
    const uint32_t count = le32(bchBytes(h, plus(animation, 0x1C), 4, 0x003FB098));
    if (count > t.size)
        return 0x80000001;
    bool missing = false, matched = false;
    for (uint32_t i = 0; i < count; ++i) {
        if (t.data[i].file)
            continue;
        const BchRef nameWord = [&] {
            const BchTarget list = bchTarget(h, plus(animation, 0x18), 0x003FB124);
            const BchRef word = plus(list.ref, 4 * i);
            bchBytes(*list.file, word, 4, 0x003FB130);
            return word;
        }();
        uint32_t length = 0;
        const char* const name = bchName(h, nameWord, length, 0x003FB13C);   // 0x00103CBC
        const uint16_t k = findName(file, BchRef{kBchContents, 0x28}, name, length);   // 0x00564ABC
        BchWordFrom found;
        if (k != 0xFFFF) {
            const BchTarget list = bchTarget(file, BchRef{kBchContents, 0x24}, 0x003FB160);
            const BchRef word = plus(list.ref, 4 * uint32_t(k));
            bchBytes(*list.file, word, 4, 0x003FB164);
            if (bchIsSet(*list.file, word, 0x003FB164))
                found = BchWordFrom{list.file, word};
        }
        if (found.file)
            matched = true;
        else
            missing = true;
        t.data[i] = found;
    }
    for (uint32_t i = count; i < t.size; ++i)
        t.data[i] = BchWordFrom{};
    if (!matched)
        return missing ? 0x80008000 : 0;
    return missing ? 0x4000 : 0;
}

void h3dMarkStates(const H3dResource& h, BchRef animation, BchStateSet* states, const H3dTargets& t) {
    const uint32_t count = le32(bchBytes(h, plus(animation, 0x10), 4, 0x005675C4));
    for (uint32_t i = 0; i < count; ++i) {
        // FIX (A): more tracks than targets is read by the original past the targets' array (docs/fixes.md).
        if (i >= t.size)
            originalFaults(0x005675E0, "an animation's track past its targets' array");
        const uint16_t n = t.data[i];
        const BchRef entry = entryOf(h, plus(animation, 0xC), i, 0x005675D8, 0x005675E4);
        if (n == 0xFFFF)
            continue;
        const uint16_t kind = le16(bchBytes(h, entry, 6, 0x005675F4) + 4);
        if (!states)   // FIX (A): read by the original through null
            originalFaults(0x005675F8, "a material animation on a model with no states: read through null");
        if (kind >= 0x1C || kind == 0 || kind == 0x0D || kind == 0x0F || kind == 0x11)
            continue;
        // FIX (A): a target past the model's states is written by the original past their block (docs/fixes.md).
        if (n >= states->count)
            originalFaults(kind <= 6 ? 0x00567690 : kind <= 11 ? 0x00567680 : 0x005676D8,
                           "an animation's material past the model's states");
        BchMaterialState& st = states->states[n];
        if (kind <= 11) {
            if (kind >= 7)
                st.flags |= 0x200;
            const uint32_t k = uint32_t(kind - 1) < 11 ? uint32_t(kind - 1) : 0;
            for (int j = 0; j < 6; ++j)
                if (((st.m08 >> (4 * j)) & 0xF) == k)
                    st.flags |= 0x400;
        } else if (kind == 0x12) {
            st.flags |= 0x800;
        } else if (kind <= 0x10) {
            st.flags |= 0x8000;
        } else if (kind <= 0x15) {
            st.flags |= 0x1000;
        } else if (kind <= 0x18) {
            st.flags |= 0x2000;
        } else {
            st.flags |= 0x4000;
        }
    }
}

}  // namespace display
}  // namespace albw
