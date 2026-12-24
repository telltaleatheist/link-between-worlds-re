// NintendoWare's h3d animation player's work on a model (h3d_play.h), decompiled by hand.
#include "game/sdk/h3d_play.h"

#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/game_sine.h"
#include "game/common/not_ported.h"
#include "game/engine/camera_math.h"
#include "game/sdk/h3d_curve.h"
#include "game/sdk/h3d_element.h"
#include "game/sdk/h3d_pose.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::le16;
using albw_ctr::le32;

using joint::kMoved;
using joint::kNoMove;
using joint::kNoScale;

constexpr uint32_t kNoTarget = 0xFFFF;

BchRef plus(BchRef r, uint32_t off) { return {r.section, r.offset + off}; }

float floatAt(const uint8_t* p) { return albw_f32_from_bits(le32(p)); }

// An animation's tracks: the list of their entries (the record's +0x0C) and how many (+0x10).
struct Tracks {
    Tracks(const H3dResource& h, BchRef animation, uint32_t countPc, uint32_t listPc, uint32_t entryPc_)
        : count(le32(bchBytes(h, plus(animation, 0x10), 4, countPc))), entryPc(entryPc_) {
        if (count)
            list = bchTarget(h, plus(animation, 0xC), listPc);
    }
    BchRef entry(uint32_t i) const {
        const BchRef word = plus(list.ref, 4 * i);
        bchBytes(*list.file, word, 4, entryPc);
        return bchTarget(*list.file, word, entryPc).ref;
    }
    uint32_t count;
    uint32_t entryPc;
    BchTarget list;
};

// Track `i`'s target. FIX (A): more tracks than targets are read by the original past the array, or through null.
uint32_t targetOf(const H3dTargets& t, uint32_t i, uint32_t faultAt) {
    if (i >= t.size)
        originalFaults(faultAt, "an animation's track past its targets");
    return t.data[i];
}

// The pose of joint `n`. FIX (A): a joint past the skeleton's is written by the original past its poses.
BchBonePose& poseOf(BchSkeleton& skeleton, uint32_t n, uint32_t faultAt) {
    if (n >= skeleton.poseCount)
        originalFaults(faultAt, "an animation moves a joint past the skeleton's");
    return skeleton.poses[n];
}

// A part of a joint in an entry of curves: the flag of each of its three numbers when it is one that stays the same, the
// flags that say the entry leaves the part alone, and where the numbers (or their curves) are.
struct CurvePart {
    uint32_t left;
    uint32_t same[3];
    uint32_t at;
};
constexpr CurvePart kSize = {0x70000, {0x40, 0x80, 0x100}, 0xC};
constexpr CurvePart kTurn = {0x380000, {0x200, 0x400, 0x800}, 0x18};
constexpr CurvePart kPlace = {0x1C00000, {0x2000, 0x4000, 0x8000}, 0x24};

// A number of an entry: itself, or its curve's value at the frame.
float numberOf(const H3dResource& h, BchRef entry, const uint8_t* bytes, uint32_t at, bool same, const H3dFrames* slots,
               float frame) {
    if (same)
        return floatAt(bytes + at);
    const BchRef curve = bchTarget(h, plus(entry, at), 0x005670E8).ref;
    return slots ? h3dReadCurve(h, curve, *slots, frame) : h3dCurveAt(h, curve, frame);   // with no slots 0x005670A0
}

// The three numbers of a part; false when the entry leaves the part alone.
bool readPart(float out[3], const CurvePart& part, const H3dResource& h, BchRef entry, const uint8_t* bytes,
              const H3dFrames* slots, float frame) {
    const uint32_t flags = le32(bytes + 8);
    if (flags & part.left)
        return false;
    for (uint32_t k = 0; k < 3; ++k)
        out[k] = numberOf(h, entry, bytes, part.at + 4 * k, flags & part.same[k], slots, frame);
    return true;
}

constexpr float kTurnToTable = 40.7436654f;   // 0x4222F983: 256 / (2 pi)

// The matrix of a turn about x, y and z, its place left as it is.
void turnMatrix(float m[12], const float turn[3]) {
    const float x = turn[0] * kTurnToTable;
    const float y = turn[1] * kTurnToTable;
    const float z = turn[2] * kTurnToTable;
    albw_crt::game_euler_matrix(x, y, z, false, m);   // 0x003E1F40
}

void setPlace(float m[12], const float place[3]) {
    m[3] = place[0];
    m[7] = place[1];
    m[11] = place[2];
}

// 0x00690ADC: the track of curves at `entry` written into a joint's pose; 0x00690E0C with no slots.
void playCurves(const H3dResource& h, BchRef entry, BchBonePose& pose, const H3dFrames* slots, float frame) {
    const uint8_t* const bytes = bchBytes(h, entry, 0x30, 0x00690AF0);
    float v[3];
    if (readPart(v, kSize, h, entry, bytes, slots, frame)) {
        std::memcpy(pose.scale, v, sizeof v);
        pose.flags &= ~kNoScale;
    }
    pose.flags &= ~kNoMove;
    if (readPart(v, kTurn, h, entry, bytes, slots, frame))
        turnMatrix(pose.matrix, v);
    if (readPart(v, kPlace, h, entry, bytes, slots, frame))
        setPlace(pose.matrix, v);
}

// A part of a joint in a baked entry: the flag of a value that stays the same, the flag that leaves the part alone, and
// where the pointer to its values is.
struct BakedPart {
    uint32_t left, same, at;
};
constexpr BakedPart kBakedSize = {0x20, 4, 0xC};
constexpr BakedPart kBakedTurn = {0x10, 2, 0x10};
constexpr BakedPart kBakedPlace = {0x8, 1, 0x14};

bool readBakedPart(float* out, uint32_t n, const BakedPart& part, const H3dResource& h, BchRef entry,
                   const uint8_t* bytes, float frame, uint32_t samePc) {
    const uint32_t flags = le32(bytes + 8);
    if (flags & part.left)
        return false;
    const BchTarget t = bchTarget(h, plus(entry, part.at), flags & part.same ? samePc : 0x00566F78);
    if (flags & part.same) {
        const uint8_t* const v = bchBytes(*t.file, t.ref, 4 * n, samePc);
        for (uint32_t k = 0; k < n; ++k)
            out[k] = floatAt(v + 4 * k);
    } else if (n == 3) {
        h3dReadBaked3(out, *t.file, t.ref, frame);
    } else {
        h3dReadBaked4(out, *t.file, t.ref, frame);
    }
    return true;
}

// 0x005680A0: the baked track at `entry` written into a joint's pose.
void playBaked(const H3dResource& h, BchRef entry, BchBonePose& pose, float frame) {
    const uint8_t* const bytes = bchBytes(h, entry, 0x18, 0x005680B8);
    float size[3], turn[4], place[3];
    if (readBakedPart(size, 3, kBakedSize, h, entry, bytes, frame, 0x005680D8)) {
        std::memcpy(pose.scale, size, sizeof size);
        pose.flags &= ~kNoScale;
    }
    pose.flags &= ~kNoMove;
    // The matrix's place is kept only when the entry leaves it alone; it is written below otherwise.
    if (readBakedPart(turn, 4, kBakedTurn, h, entry, bytes, frame, 0x003E1DC8))
        albw_crt::game_quat_matrix(turn, false, pose.matrix);   // 0x003E1DC8
    if (readBakedPart(place, 3, kBakedPlace, h, entry, bytes, frame, 0x0056819C))
        setPlace(pose.matrix, place);
}

// The four places of a pose's matrix that hold its turn while parts are added up: a quaternion's x, y, z and w.
constexpr int kQuaternionAt[4] = {0, 1, 2, 4};

void addThree(float* const at[3], const float v[3], float weight) {
    for (int k = 0; k < 3; ++k)
        *at[k] = albw_vfp_mla(*at[k], v[k], weight);
}

void addSize(BchBonePose& pose, const float v[3], float weight) {
    float* const at[3] = {&pose.scale[0], &pose.scale[1], &pose.scale[2]};
    addThree(at, v, weight);
}

void addPlace(BchBonePose& pose, const float v[3], float weight) {
    float* const at[3] = {&pose.matrix[3], &pose.matrix[7], &pose.matrix[11]};
    addThree(at, v, weight);
}

// A turn added to the one there; one that points the other way (the same turn as its negative) is turned round first.
void addTurn(BchBonePose& pose, const float q[4], float weight) {
    float* const m = pose.matrix;
    float dot = m[kQuaternionAt[0]] * q[0];
    for (int k = 1; k < 4; ++k)
        dot = albw_vfp_mla(dot, m[kQuaternionAt[k]], q[k]);
    if (albw_fcmp_lo(dot, 0.0f))
        weight = -weight;
    for (int k = 0; k < 4; ++k)
        m[kQuaternionAt[k]] = albw_vfp_mla(m[kQuaternionAt[k]], q[k], weight);
}

// 0x00690F94: the track of curves at `entry`, times `weight`, added to a joint's pose.
void addCurves(const H3dResource& h, BchRef entry, BchBonePose& pose, const H3dFrames& slots, float frame,
               float weight) {
    const uint8_t* const bytes = bchBytes(h, entry, 0x30, 0x00690840);
    float v[3];
    if (readPart(v, kSize, h, entry, bytes, &slots, frame))
        addSize(pose, v, weight);
    if (readPart(v, kTurn, h, entry, bytes, &slots, frame)) {
        float m[12] = {}, q[4];
        turnMatrix(m, v);
        mtx34_to_quat(q, m);   // 0x003E1C24
        addTurn(pose, q, weight);
    }
    if (readPart(v, kPlace, h, entry, bytes, &slots, frame))
        addPlace(pose, v, weight);
}

// 0x006912A8: the baked track at `entry`, times `weight`, added to a joint's pose.
void addBaked(const H3dResource& h, BchRef entry, BchBonePose& pose, float frame, float weight) {
    const uint8_t* const bytes = bchBytes(h, entry, 0x18, 0x006907F4);
    float v[4];
    if (readBakedPart(v, 3, kBakedSize, h, entry, bytes, frame, 0x006912F0))
        addSize(pose, v, weight);
    if (readBakedPart(v, 4, kBakedTurn, h, entry, bytes, frame, 0x00691348))
        addTurn(pose, v, weight);
    if (readBakedPart(v, 3, kBakedPlace, h, entry, bytes, frame, 0x006913E0))
        addPlace(pose, v, weight);
}

// 0x006784F8: a joint's added parts divided by their weights, its turn made a matrix again; false when the turns added up
// to nothing, which leaves it unturned.
bool finishJoint(BchBonePose& pose, const float weights[3]) {
    float* const m = pose.matrix;
    if (!albw_fcmp_eq(weights[0], 0.0f)) {
        pose.flags &= ~kNoScale;
        for (float& s : pose.scale)
            s = s / weights[0];
    }
    if (!albw_fcmp_eq(weights[2], 0.0f)) {
        pose.flags &= ~kNoMove;
        for (int k : {3, 7, 11})
            m[k] = m[k] / weights[2];
    }
    if (albw_fcmp_eq(weights[1], 0.0f))
        return true;
    pose.flags &= ~kNoMove;
    float length = m[kQuaternionAt[0]] * m[kQuaternionAt[0]];
    for (int k = 1; k < 4; ++k)
        length = albw_vfp_mla(length, m[kQuaternionAt[k]], m[kQuaternionAt[k]]);
    if (albw_fcmp_eq(length, 0.0f)) {
        for (int k = 0; k < 12; ++k)
            if (k % 4 != 3)
                m[k] = k % 5 == 0 ? 1.0f : 0.0f;
        return false;
    }
    const float share = 1.0f / __builtin_sqrtf(length);
    float q[4];
    for (int k = 0; k < 4; ++k)
        q[k] = m[kQuaternionAt[k]] * share;
    albw_crt::game_quat_matrix(q, false, m);   // 0x003E1DC8
    return true;
}

// A color's part as a byte: held to 0 to 1 (a NaN kept, whose byte is 0), then rounded.
uint32_t colorByte(float v) {
    if (albw_fcmp_gt(v, 1.0f))
        v = 1.0f;
    else if (albw_fcmp_lo(v, 0.0f))
        v = 0.0f;
    return albw_f32_to_u32(albw_vfp_mla(0.5f, v, 255.0f)) & 0xFF;
}

// The word of a material's state that color track kind `kind` writes; none for the others.
uint32_t* colorOf(BchMaterialState& state, uint32_t kind) {
    if (kind >= 1 && kind <= 11)
        return &state.m24[kind - 1];
    switch (kind) {
    case 0x0C: return &state.borders[0];
    case 0x0E: return &state.borders[1];
    case 0x10: return &state.borders[2];
    case 0x12: return &state.m50;
    default: return nullptr;
    }
}

// 0x003FD364: the parts of a color `mask` names (bits 16 to 19, red first) put in the state's word.
void setColor(BchMaterialState& state, const float v[4], uint32_t mask, uint32_t kind) {
    uint32_t* const word = colorOf(state, kind);
    if (!word)
        originalFaults(0x003FD444, "a color track of a kind with no color: read through null");
    for (uint32_t k = 0; k < 4; ++k)
        if (mask & (0x10000u << k))
            *word = (*word & ~(0xFFu << 8 * k)) | colorByte(v[k]) << 8 * k;
}

}  // namespace

uint16_t h3dTrackForm(const H3dResource& h, BchRef animation, uint32_t listPc, uint32_t entryPc, uint32_t formPc) {
    const BchTarget list = bchTarget(h, plus(animation, 0xC), listPc);
    bchBytes(*list.file, list.ref, 4, entryPc);
    const BchTarget entry = bchTarget(*list.file, list.ref, entryPc);
    return le16(bchBytes(*entry.file, entry.ref, 8, formPc) + 6);
}

// 0x00568068
void h3dPlayTrack(const H3dResource& h, BchRef animation, uint32_t i, BchBonePose& pose, float frame) {
    if (h3dTrackForm(h, animation, 0x0056806C, 0x00568070, 0x00568074) == kTrackMatrices)
        return;
    const Tracks tracks(h, animation, 0x0056806C, 0x0056806C, 0x00568080);
    const BchRef entry = tracks.entry(i);
    if (le16(bchBytes(h, entry, 8, 0x00568084) + 6) == kTrackBaked)
        playBaked(h, entry, pose, frame);   // 0x005680A0
    else
        playCurves(h, entry, pose, nullptr, frame);   // 0x00690E0C
}

// 0x006905DC
void h3dPlayJoints(const H3dResource& h, BchRef animation, BchSkeleton& skeleton, const H3dTargets& targets,
                   const H3dFrames& slots, float frame) {
    const uint16_t form = h3dTrackForm(h, animation, 0x006905F8, 0x00690600, 0x00690604);
    if (form == kTrackCurves) {
        const Tracks tracks(h, animation, 0x006906A8, 0x006906D0, 0x006906DC);
        for (uint32_t i = 0; i < tracks.count; ++i) {
            const uint32_t n = targetOf(targets, i, 0x006906C4);
            if (n == kNoTarget)
                continue;
            BchBonePose& pose = poseOf(skeleton, n, 0x00690AF8);
            playCurves(h, tracks.entry(i), pose, &slots, frame);   // 0x00690ADC
            pose.flags |= kMoved;
        }
    } else if (form == kTrackBaked) {
        const Tracks tracks(h, animation, 0x00690614, 0x00690734, 0x00690740);
        for (uint32_t i = 0; i < tracks.count; ++i) {
            const uint32_t n = targetOf(targets, i, 0x00690728);
            if (n == kNoTarget)
                continue;
            BchBonePose& pose = poseOf(skeleton, n, 0x005680C0);
            playBaked(h, tracks.entry(i), pose, frame);   // 0x005680A0
            pose.flags |= kMoved;
        }
    } else {
        const Tracks tracks(h, animation, 0x00690614, 0x0069063C, 0x0069064C);
        for (uint32_t i = 0; i < tracks.count; ++i) {
            const uint32_t n = targetOf(targets, i, 0x00690630);
            if (n == kNoTarget)
                continue;
            const BchRef range = plus(tracks.entry(i), 8);
            const uint8_t* const r = bchBytes(h, range, 0x10, 0x00566F78);
            const float at = h3dWrapFrame(r, frame);   // 0x00566F70
            uint32_t k = albw_f32_to_u32(at);
            if (albw_fcmp_eq(floatAt(r + 4), at))
                ++k;
            const BchTarget matrices = bchTarget(h, plus(range, 0xC), 0x001119FC);
            const uint8_t* const m = bchBytes(*matrices.file, plus(matrices.ref, 0x30 * k), 0x30, 0x001119FC);
            if (n >= skeleton.inverseCount)   // FIX (A): written by the original past the joints' matrices
                originalFaults(0x00111A08, "an animation moves a joint past the skeleton's");
            for (int j = 0; j < 12; ++j)
                skeleton.inverses[n][j] = floatAt(m + 4 * j);   // 0x001119F4
            skeleton.inverted[n] = true;
        }
    }
}

// 0x0069077C
void h3dBlendJoints(const H3dResource& h, BchRef animation, BchSkeleton& skeleton, const H3dJointWeights& weights,
                    const H3dTargets& targets, const H3dFrames& slots, float frame, float weight) {
    const bool curves = h3dTrackForm(h, animation, 0x0069079C, 0x006907A8, 0x006907B0) == kTrackCurves;
    const Tracks tracks(h, animation, curves ? 0x0069080C : 0x006907C0, curves ? 0x00690830 : 0x006907E4,
                        curves ? 0x00690838 : 0x006907EC);
    const uint32_t left[3] = {curves ? kSize.left : kBakedSize.left, curves ? kTurn.left : kBakedTurn.left,
                              curves ? kPlace.left : kBakedPlace.left};
    for (uint32_t i = 0; i < tracks.count; ++i) {
        const uint32_t n = targetOf(targets, i, curves ? 0x00690824 : 0x006907D8);
        if (n == kNoTarget)
            continue;
        const BchRef entry = tracks.entry(i);
        const uint32_t flags = le32(bchBytes(h, entry, 0xC, curves ? 0x00690840 : 0x006907F4) + 8);
        BchBonePose& pose = poseOf(skeleton, n, 0x0069086C);
        constexpr uint32_t kSumPlaces[2][3] = {{0x006909A0, 0x006909DC, 0x00690A18}, {0x0069085C, 0x00690894, 0x006908D0}};
        for (int k = 0; k < 3; ++k)   // FIX (A): read by the original through null, or past the weights
            if (!(flags & left[k]) && 3 * n + 2 >= weights.count)
                originalFaults(kSumPlaces[curves][k], "two animations at once on a model with no weights");
        float* const sum = weights.data + 3 * n;
        float* const m = pose.matrix;
        float* const parts[3][4] = {
            {&pose.scale[0], &pose.scale[1], &pose.scale[2], nullptr},
            {&m[kQuaternionAt[0]], &m[kQuaternionAt[1]], &m[kQuaternionAt[2]], &m[kQuaternionAt[3]]},
            {&m[3], &m[7], &m[11], nullptr},
        };
        for (int k = 0; k < 3; ++k)
            if (!(flags & left[k]) && albw_fcmp_eq(sum[k], 0.0f))
                for (float* const v : parts[k])
                    if (v)
                        *v = 0.0f;
        if (curves)
            addCurves(h, entry, pose, slots, frame, weight);   // 0x00690F94
        else
            addBaked(h, entry, pose, frame, weight);   // 0x006912A8
        for (int k = 0; k < 3; ++k)
            if (!(flags & left[k]))
                sum[k] = sum[k] + weight;
    }
}

// 0x00678674
void h3dFinishJoints(const H3dJointWeights& weights, BchSkeleton& skeleton) {
    bool finishing = true;
    for (uint32_t n = 0; n < skeleton.poseCount; ++n) {
        if (finishing && 3 * n + 2 >= weights.count)   // FIX (A): read by the original through null, or past the weights
            originalFaults(0x006786BC, "two animations at once on a model with no weights");
        finishing = finishing && finishJoint(skeleton.poses[n], weights.data + 3 * n);   // 0x006784F8
        skeleton.poses[n].flags |= kMoved;
    }
}

// 0x0068FDFC
void h3dPlayMaterials(const H3dResource& h, BchRef animation, BchStateSet* states, const H3dTargets& targets,
                      const H3dTextures& textures, const H3dFrames& slots, float frame) {
    const Tracks tracks(h, animation, 0x0068FE10, 0x0068FE58, 0x0068FE5C);
    for (uint32_t i = 0; i < tracks.count; ++i) {
        const uint32_t n = targetOf(targets, i, 0x0068FE30);
        if (n == kNoTarget)
            continue;
        const BchRef entry = tracks.entry(i);
        const uint8_t* const head = bchBytes(h, entry, 0xC, 0x0068FE60);
        const uint32_t kind = le16(head + 4);
        const uint32_t form = le16(head + 6);
        const uint32_t flags = le32(head + 8);
        if (!states)
            originalFaults(0x0068FE4C, "a material animation on a model with no states: read through null");
        if (n >= states->count)   // FIX (A): written by the original past the states, or through null
            originalFaults(form == 5 ? 0x003FD444 : form == 2 ? 0x0068FF78 : form == 6 ? 0x00690138 : 0x00690090,
                           "an animation moves a material past the model's");
        BchMaterialState& state = states->states[n];
        // Bit k of the flags: number k stays the same; bit 8 + k: it is left alone.
        const auto number = [&](uint32_t k, float& v) {
            const uint8_t* const bytes = bchBytes(h, entry, 0xC + 4 * k + 4, 0x005670E8);
            if (!(flags & (0x100u << k)))
                v = numberOf(h, entry, bytes, 0xC + 4 * k, flags & (1u << k), &slots, frame);
        };
        // The one number of the forms 0 and 6. FIX (A): left alone, the original goes on with what a register held.
        const auto only = [&](uint32_t pc) {
            if (flags & 0x100)
                originalFaults(pc, "a material's track with no value: a register's old value used");
            float v = 0.0f;
            number(0, v);
            return v;
        };
        if (form == 5) {
            float v[4] = {};
            for (uint32_t k = 0; k < 4; ++k)
                number(k, v[k]);
            setColor(state, v, ~(flags & 0xF00) << 8, kind);   // 0x003FD364
        } else if (form == 2) {
            // Kinds 0x13 to 0x1B: size, turn and place of each of three coordinators, a turn being one number.
            const uint32_t which = kind - 0x13;
            if (which >= 9 || which % 3 == 1)
                originalFaults(0x0068FF78, "a material's track of two numbers for what has none: read through null");
            float* const v = &state.coordinators[which / 3][which % 3 == 0 ? 1 : 4];
            number(0, v[0]);
            number(1, v[1]);
        } else if (form == 0) {
            const float v = only(0x00690090);
            if (kind == 0x14 || kind == 0x17 || kind == 0x1A)
                state.coordinators[(kind - 0x14) / 3][3] = v;
        } else if (form == 6) {
            const uint32_t t = uint32_t(albw_f32_to_s32(only(0x006900EC)));
            if (t >= textures.size)   // FIX (A): read by the original past the animation's textures
                originalFaults(0x00690104, "a material's track shows a texture past the animation's");
            if (kind != 0xD && kind != 0xF && kind != 0x11)
                continue;
            const uint32_t which = (kind - 0xD) / 2;
            const uint32_t pc = which == 0 ? 0x00690124 : which == 1 ? 0x0069017C : 0x006901B0;
            const BchWordFrom& word = textures.data[t];
            if (!word.file || !bchIsSet(*word.file, word.at, pc))
                originalFaults(pc, "a material's track shows a texture the file has not: read through null");
            const BchTarget texture = bchTarget(*word.file, word.at, pc);
            const uint8_t format = bchBytes(*texture.file, texture.ref, 0x1C, pc)[0x18];
            state.textureWords[2 * which] = {texture.file, plus(texture.ref, 8 * which)};
            state.textureWords[2 * which + 1] = {texture.file, plus(texture.ref, 8 * which + 4)};
            const uint8_t bit = uint8_t(1u << which);
            state.formatC = format == 0xC ? state.formatC | bit : state.formatC & ~bit;
        }
    }
}

// 0x00567F30
void h3dPlayVisibility(const H3dResource& h, BchRef animation, BchBits& bits, const H3dTargets& targets, float frame) {
    const Tracks tracks(h, animation, 0x00567F4C, 0x00567F74, 0x00567F7C);
    for (uint32_t i = 0; i < tracks.count; ++i) {
        const uint32_t n = targetOf(targets, i, 0x00567F68);
        if (n == kNoTarget)
            continue;
        const BchRef entry = tracks.entry(i);
        const uint8_t* const bytes = bchBytes(h, entry, 0x1C, 0x00567F84);
        const uint32_t count = le32(bytes + 0x18);
        // Bit `at` of the track's bits, one a frame.
        uint32_t at = 0;
        uint32_t pc = 0x00567FD4;
        if (count != 1) {
            const float inside = h3dWrapFrame(bytes + 8, frame) - floatAt(bytes + 8);
            const bool last = albw_fcmp_eq(floatAt(bytes + 0xC), inside);
            at = last ? count - 1 : albw_f32_to_u32(inside);
            pc = last ? 0x00567FBC : 0x00567FF0;
        }
        const BchTarget values = bchTarget(h, plus(entry, 0x14), pc);
        const bool shown = *bchBytes(*values.file, plus(values.ref, at >> 3), 1, pc) >> (at & 7) & 1;
        if (le16(bytes + 4) != 0x2F) {
            bits.filled = shown;
            continue;
        }
        if (!bits.bits || n >= bits.count)   // FIX (A): written by the original past the bits, or through null
            originalFaults(0x0056804C, "an animation shows a mesh past the model's");
        const uint8_t bit = uint8_t(1u << (n & 7));
        bits.bits[n >> 3] = shown ? bits.bits[n >> 3] | bit : bits.bits[n >> 3] & ~bit;
    }
}

}  // namespace display
}  // namespace albw
