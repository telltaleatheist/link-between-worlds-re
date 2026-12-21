#include "game/sdk/h3d_model.h"

#include <cstring>
#include <new>

#include "crt/arm_float.h"
#include "crt/arm_memcpy.h"
#include "crt/game_sine.h"
#include "game/common/not_ported.h"
#include "game/engine/mtx_math.h"

namespace albw {
namespace display {

namespace {

uint32_t le32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
float f32(const uint8_t* p) {
    const uint32_t w = le32(p);
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}
void floats(float* out, const uint8_t* p, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i)
        out[i] = f32(p + 4 * i);
}

BchRef plus(BchRef r, uint32_t off) { return {r.section, r.offset + off}; }

// 0x003FB500: `size` bytes at `alignment` from the cursor (3DS numbers), the cursor moved past them; none (0) for 0.
uint32_t take(uint32_t& cursor, uint32_t size, uint32_t alignment) {
    if (!size)
        return 0;
    const uint32_t at = (cursor + alignment - 1) & ~(alignment - 1);
    cursor = at + size;
    return at;
}

// The host place of a 3DS number taken from a block (`base` its 3DS address), or null for none.
template <class T>
T* hostAt(void* block, uint32_t base, uint32_t at) {
    return at ? reinterpret_cast<T*>(static_cast<uint8_t*>(block) + (at - base)) : nullptr;
}

}  // namespace

// 0x0056613C: the bytes of each block the model's object needs, and each array's count and bytes in them, for
// `sets` texture coordinate sets (3 here). The model's record: byte +1 its kind, +0x38 its materials' count, +0x68 and
// +0x6C a table of 0x1C-byte records and their count, +0x74 its bones' count, +0x80 a number of bits.
void h3dModelSizes(uint32_t s[24], const H3dResource& h, BchRef model, const uint8_t* m, uint32_t sets) {
    for (int i = 0; i < 6; ++i)
        s[i] = 0;
    const uint32_t per = ((sets * 7 * 2 + 0x12 + 0x11) & ~3u) << 3;
    const uint32_t materials = le16(m + 0x38);
    s[0] = materials * BchMaterialState::k3dsSize + 3;
    s[6] = materials;
    s[7] = materials * BchMaterialState::k3dsSize;
    if (materials && per) {
        s[9] = per * materials;
        s[8] = materials;
        s[1] += s[9] + 0xF;
    } else {
        s[9] = 0;
        s[8] = 0;
    }
    const uint32_t bones = le16(m + 0x74);
    s[2] += bones * 2 + 3;
    s[10] = bones;
    s[11] = bones * 2;
    s[2] += bones * 0x40 + 3;
    s[12] = bones;
    s[13] = bones * 0x40;
    s[2] += bones * 0x30 + 3;
    s[14] = bones;
    s[15] = bones * 0x30;
    if (m[1] == 2) {
        s[2] += bones * 12 + 3;
        s[16] = bones;
        s[17] = bones * 12;
    }
    const uint32_t bytes = (le32(m + 0x80) + 7) >> 3;
    s[18] = bytes;
    s[19] = bytes;
    if (bytes)
        s[3] += bytes + 3;
    uint32_t n = le32(m + 0x6C);
    s[4] += n * 8 + 3;
    s[20] = n;
    s[21] = n * 8;
    for (uint32_t j = 0; j < le32(m + 0x6C); ++j) {
        const BchTarget t = bchTarget(h, plus(model, 0x68), 0x005662A8);
        s[4] += le32(bchBytes(*t.file, plus(t.ref, 0x1C * j), 0x1C, 0x005662B4) + 4) * 0x18 + 3;
    }
    n = le32(m + 0x6C);
    s[5] += n * 12 + 3;
    s[22] = n;
    s[23] = n * 12;
    for (uint32_t j = 0; j < le32(m + 0x6C); ++j) {
        const BchTarget t = bchTarget(h, plus(model, 0x68), 0x0056630C);
        const uint32_t v = le32(bchBytes(*t.file, plus(t.ref, 0x1C * j), 0x1C, 0x00566318) + 0x14);
        s[5] += (((v >> 1) + (v & 1)) & 0xFF) * 8 + 3;
    }
}

// The material `i` of the model (0x2C bytes in its list, the model's +0x34).
BchRef h3dMaterialAt(const H3dResource& h, BchRef model, uint32_t i, uint32_t faultAt) {
    const BchTarget list = bchTarget(h, plus(model, 0x34), faultAt);
    return plus(list.ref, 0x2C * i);
}

// 0x00566508: state `i` filled from the material: from its parameters (+0x00), when it has them, the flags, colors,
// coordinators and words; its mappers' (+0x18) border colors; and each texture's (+0x04 to +0x0C) two words and
// whether its format is 0xC. FIX (A): a material with no mappers is read by the original through null (docs/fixes.md).
static void fillState(const H3dResource& h, BchRef model, uint32_t i, BchMaterialState& st) {
    const BchRef mat = h3dMaterialAt(h, model, i, 0x0056650C);
    if (bchIsSet(h, mat, 0x00566518)) {
        const BchTarget pt = bchTarget(h, mat, 0x00566518);
        const uint8_t* const p = bchBytes(*pt.file, pt.ref, 0xC4, 0x00566528);
        st.flags = uint16_t(st.flags | le16(p + 4));
        for (int k = 0; k < 5; ++k)
            st.m24[6 + k] = le32(p + 0x58 + 4 * k);
        for (int k = 0; k < 6; ++k)
            st.m24[k] = le32(p + 0x6C + 4 * k);
        st.m50 = le32(p + 0x84);
        st.m03 = uint8_t(p[0xA4] >> 4);
        for (int k = 0; k < 3; ++k)
            floats(st.coordinators[k], p + 0xC + 0x18 * k, 6);
        st.m08 = le32(p + 0xC0);
        st.m20 = le16(p + 0x54);
        st.m22 = le16(p + 0x56);
        st.hasParameters = true;
    }
    if (!bchIsSet(h, plus(mat, 0x18), 0x005665E0))
        originalFaults(0x005665E4, "a material with no texture mappers: their colors read through null");
    const BchTarget mt = bchTarget(h, plus(mat, 0x18), 0x005665E0);
    const uint8_t* const mp = bchBytes(*mt.file, mt.ref, 0x30, 0x005665E4);
    for (int k = 0; k < 3; ++k)
        st.borders[k] = le32(mp + 0xC + 0x10 * k);
    for (uint32_t k = 0; k < 3; ++k) {
        const BchRef word = plus(mat, 4 + 4 * k);
        if (!bchIsSet(h, word, 0x0056660C))
            continue;
        const BchTarget t = bchTarget(h, word, 0x0056660C);
        const uint8_t* const tp = bchBytes(*t.file, t.ref, 0x19, 0x00566618);
        st.textureWords[2 * k] = {t.file, plus(t.ref, 8 * k)};
        st.textureWords[2 * k + 1] = {t.file, plus(t.ref, 8 * k + 4)};
        if (tp[0x18] == 0xC)
            st.formatC = uint8_t(st.formatC | 1u << k);
        else
            st.formatC = uint8_t(st.formatC & ~(1u << k));
    }
}

// 0x00566A28: the unit's states built in its first block (`states`, +0x4C bytes) and each one's two work arrays laid
// out in its second (`work`, +0x50 bytes) at 16 bytes, then filled from its material (0x00566508). FIX (A): with no
// second block the original keeps the arrays' places as offsets from address 0; ours keeps those numbers and null
// pointers (docs/fixes.md).
void h3dBuildStates(BchStateSet& u, const H3dResource& h, BchRef model, const uint32_t* s, void* states, void* work,
                    uint32_t workAt) {
    const uint32_t count = s[7] / BchMaterialState::k3dsSize;
    if (s[7] && !states)
        originalFaults(count > 1 ? 0x00566AA8 : 0x00566B9C, "no room for a model's material states: built at 0");
    u.block = states;
    u.workBlock = work;
    u.states = s[7] ? static_cast<BchMaterialState*>(states) : nullptr;
    u.count = count;
    for (uint32_t i = 0; i < count; ++i)
        new (&u.states[i]) BchMaterialState();
    const uint32_t base = work ? workAt : 0;
    uint32_t cursor = base;
    for (uint32_t i = 0; i < count; ++i) {
        BchMaterialState& st = u.states[i];
        const uint32_t bytes = s[8] ? s[9] / s[8] : 0;   // 0x00110710
        uint32_t at = 0;
        if (bytes) {
            at = (cursor + 0xF) & ~0xFu;
            cursor = at + bytes;
        }
        st.words = bytes >> 3;
        for (int k = 0; k < 2; ++k) {
            uint32_t place = 0;
            if (st.words) {
                place = (at + 0xF) & ~0xFu;
                at = place + st.words * 4;
            }
            st.work[k] = work ? hostAt<uint32_t>(work, base, place) : nullptr;
            st.workAt[k] = place;
        }
        fillState(h, model, i, st);
    }
}

// 0x00566750: each bone's pose: its flags with bit 1 set, its scale (+0x08), and its matrix, the rotation of its
// angles (+0x14, in radians, turned into the sine table's units) moved by its translation (+0x20).
static void posesFrom(const H3dResource& h, BchRef model, BchSkeleton& sk) {
    for (uint32_t i = 0; i < sk.poseCount; ++i) {
        const BchTarget bt = bchTarget(h, plus(model, 0x70), 0x00566790);
        const uint8_t* const b = bchBytes(*bt.file, plus(bt.ref, 0x64 * i), 0x64, 0x005667A4);
        BchBonePose& pose = sk.poses[i];
        floats(pose.scale, b + 8, 3);
        const float units = albw_f32_from_bits(0x4222F983);   // 40.743664: radians to the table's units
        albw_crt::game_euler_matrix(f32(b + 0x14) * units, f32(b + 0x18) * units, f32(b + 0x1C) * units, true, pose.matrix);
        const float move[12] = {1, 0, 0, f32(b + 0x20), 0, 1, 0, f32(b + 0x24), 0, 0, 1, f32(b + 0x28)};
        mtx34_multiply(pose.matrix, move, pose.matrix);   // 0x00114E74
        pose.flags = le32(b) | 2;
    }
}

// 0x00566350: the skeleton's arrays laid out in its block (`block`, +0x54 bytes): the bones' numbers, poses, inverse
// matrices and, for a model of kind 2, 12 bytes a bone; each bone's number and its matrix (+0x2C) inverted, then the
// poses (0x00566750). FIX (A): with no block and bones to write, the original writes their numbers at address 0.
void h3dBuildSkeleton(BchSkeleton& sk, const H3dResource& h, BchRef model, const uint8_t* m, const uint32_t* s,
                      void* block, uint32_t blockAt) {
    const uint32_t base = block ? blockAt : 0;
    uint32_t cursor = base;
    const uint32_t ids = take(cursor, s[11], 4);
    sk.idCount = s[11] >> 1;
    const uint32_t poses = take(cursor, s[13], 4);
    sk.poseCount = s[13] >> 6;
    const uint32_t inverses = take(cursor, s[15], 4);
    sk.inverseCount = s[15] / 0x30;
    uint32_t extra = 0;
    if (m[1] == 2) {
        extra = take(cursor, s[17], 4);
        sk.m1CCount = s[17] / 12;
    }
    if (!block && sk.idCount)
        originalFaults(0x0056649C, "no room for a model's skeleton: its bones' numbers written at 0");
    if (block) {
        sk.ids = hostAt<uint16_t>(block, base, ids);
        sk.poses = hostAt<BchBonePose>(block, base, poses);
        sk.inverses = hostAt<float[12]>(block, base, inverses);
        sk.m1C = hostAt<uint8_t>(block, base, extra);
    }
    sk.inverted.assign(sk.idCount, false);
    bool moving = false;
    for (uint32_t i = 0; i < sk.idCount; ++i) {
        const BchTarget bt = bchTarget(h, plus(model, 0x70), 0x00566480);
        const uint8_t* const b = bchBytes(*bt.file, plus(bt.ref, 0x64 * i), 0x64, 0x00566498);
        sk.ids[i] = le16(b + 4);
        float matrix[12];
        floats(matrix, b + 0x2C, 12);
        sk.inverted[i] = mtx34_try_inverse(sk.inverses[i], matrix);   // 0x00114F58
        if (le32(b) & 0x70000)
            moving = true;
    }
    posesFrom(h, model, sk);
    sk.kind = m[1];
    if (moving) {
        sk.flags = uint8_t(sk.flags | 1);
        sk.flagsWritten = true;
    }
}

// 0x005666D4: the bits' place taken from the block's start (the sizes' word 19, aligned to 4), the record's count
// (+0x80) and (count + 7) / 8 bytes from where its +0x7C points copied there (0x0010E3C4). FIX (A): with bytes to copy
// and no block, the original copies them to their offset from address 0, faulting where 0x0010E3C4 first touches it.
void h3dBuildBits(BchBits& b, const H3dResource& h, BchRef model, const uint8_t* m, const uint32_t* s, void* block,
                  uint32_t blockAt) {
    const uint32_t base = block ? blockAt : 0;
    uint32_t cursor = base;
    const uint32_t at = take(cursor, s[19], 4);
    b.bits = block ? hostAt<uint8_t>(block, base, at) : nullptr;
    b.count = le32(m + 0x80);
    const uint32_t bytes = (b.count + 7) >> 3;
    if (bytes) {
        if (!b.bits)   // the copy's first store (or read) at `at` faults, where the copy's size and alignment say
            originalFaults(crt::memcpyFirstAccess(at, bchWordValue(h, plus(model, 0x7C), 0x00566720), bytes),
                           "no room for a model's bits: they are copied to address 0");
        const BchTarget t = bchTarget(h, plus(model, 0x7C), 0x00566720);
        std::memcpy(b.bits, bchBytes(*t.file, t.ref, bytes, 0x00566734), bytes);
    }
    b.filled = 1;
}

}  // namespace display
}  // namespace albw
