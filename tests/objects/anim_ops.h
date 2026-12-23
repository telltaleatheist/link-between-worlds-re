// A model's animations played (docs/animations.md, "How the game plays one"): our side of startup_anim.py, which says what
// each operation is. The curves' own functions (h3d_curve.h), which have no port, are answered on both sides.
#ifndef ALBW_TESTS_OBJECTS_ANIM_OPS_H
#define ALBW_TESTS_OBJECTS_ANIM_OPS_H

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "area_ops.h"
#include "bch_image.h"
#include "cull_ops.h"
#include "game/app/resource_root.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_mgr.h"
#include "game/sdk/h3d_curve.h"
#include "platform/ctr/le_bytes.h"

namespace objtest {
namespace anim_ops {

using namespace albw::display;
using cull_ops::toFloat;
using cull_ops::words;
using h_ops::hx;

inline std::string gLog;           // the curves' functions called
inline uint32_t gGoOn = 0;         // 'yago'
inline uint32_t gFlat = 0;
inline ModelAnimator* gAnimator = nullptr;

inline float whole(float f) { return std::fabs(f) < 1e6f ? std::floor(f) : f; }

// The span a made-up curve has from `from` on: small numbers that every float holds exactly.
inline void span(H3dFrame& s, uint32_t slot, uint32_t kind, float from, float length) {
    const int32_t h = int32_t(slot * 7 + kind) + (std::fabs(from) < 1e6f ? int32_t(from) * 3 : 1) + 64;
    s.key = slot + 1;
    s.from = from;
    s.until = from + length;
    if (gFlat) {
        s.part[0] = float(std::abs(h) % int32_t(gFlat));
        s.part[1] = s.part[2] = s.part[3] = 0.0f;
        return;
    }
    s.part[0] = float(h % 23 - 9) * 0.125f;
    s.part[1] = float(h % 5 - 2) * 0.0625f;
    s.part[2] = float(h % 7 - 3) * 0.03125f;
    s.part[3] = float(h % 3 - 1) * 0.015625f;
}

template <uint32_t kKind>
void find(const H3dResource& h, BchRef curve, H3dFrame& s, float frame) {
    const uint8_t* const c = bchBytes(h, curve, 0x10, 0);
    const uint32_t slot = albw_ctr::le16(c + 0xA);
    gLog += ";F" + hx(kKind) + "," + hx(slot) + "," + words(&frame, 1);
    span(s, slot, kKind, whole(frame), 2.0f);
    s.rounds = 1;
}

template <uint32_t kKind>
uint32_t goOn(const H3dResource& h, BchRef curve, H3dFrame& s, float frame) {
    const uint8_t* const c = bchBytes(h, curve, 0x10, 0);
    const uint32_t slot = albw_ctr::le16(c + 0xA);
    gLog += ";G" + hx(kKind) + "," + hx(slot) + "," + words(&frame, 1);
    if (gGoOn == 0)
        return 0;
    span(s, slot, kKind, whole(frame) + (gGoOn == 2 ? 1.0f : 0.0f), 1.0f);
    ++s.rounds;
    return 1;
}

inline void answerCurves() {
    gH3dCurveParts = {{find<0>, find<1>, find<2>, find<3>, find<4>, find<5>, find<6>, find<7>},
                      {goOn<0>, goOn<1>, goOn<2>, goOn<3>, goOn<4>, goOn<5>, goOn<6>, goOn<7>}};
}

inline std::string takeLog() {
    std::string out;
    out.swap(gLog);
    return out;
}

// The model as the animations leave it: each joint's pose and matrix, the joints' weights, the meshes' bits and each
// material's state.
inline std::string model(const ModelInstance& inst) {
    std::string out;
    if (const BchSkeleton* const sk = inst.skeleton) {
        for (uint32_t i = 0; i < sk->poseCount; ++i)
            out += words(&sk->poses[i], 16) + "|";
        for (uint32_t i = 0; i < sk->inverseCount; ++i)
            out += words(sk->inverses[i], 12) + "|";
    }
    out += "/" + words(inst.weights.data, inst.weights.count) + "/";
    for (uint32_t i = 0; i < (inst.bits.count + 7) / 8; ++i)
        out += hx(inst.bits.bits[i]) + ",";
    out += hx(inst.bits.filled) + "/";
    if (inst.states)
        for (uint32_t i = 0; i < inst.states->count; ++i) {
            const BchMaterialState& s = inst.states->states[i];
            out += hx(s.flags) + "," + hx(s.formatC) + "," + words(s.m24, 11) + "," + hx(s.m50) + "," + words(s.coordinators, 18) +
                   "," + words(s.borders, 3);
            for (const BchWordFrom& w : s.textureWords)
                out += "," + hx(bchWordFrom(w));
            out += "|";
        }
    return out;
}

inline std::string line(const ModelInstance* inst) {
    std::string out = area_ops::animator(*gAnimator) + "&";
    for (int32_t i = 0; gAnimator->slots && i < gAnimator->slotCount; ++i)
        for (uint32_t k = 0; gAnimator->slots[i].m10 && k < gAnimator->slots[i].frames.size; ++k) {
            const H3dFrame& s = gAnimator->slots[i].frames.data[k];
            if (s.key)
                out += words(s.part, 4) + ",";
        }
    return out + "&" + takeLog() + "&" + (inst ? model(*inst) : "");
}

inline AnimatorPlay& playOf(uint32_t list, uint32_t i) { return (list ? gAnimator->plays1 : gAnimator->plays0).ptr[i]; }

template <class X>
bool op(const std::string& op, const std::vector<std::string>& text, X x, ModelInstance* inst, sead::LoadedResource* last,
        std::string& answer) {
    ModelAnimator* const a = gAnimator;
    if (op == "yaon") {
        answerCurves();
    } else if (op == "yago") {
        gGoOn = x(0);
        gFlat = x(1);
    } else if (op == "yanew") {
        const auto* const bch = dynamic_cast<BchResource*>(last);
        sead::ScopedCurrentHeapSetter current(albw::ResourceRoot::sInstance->slots[0].heap);
        void* const block = sead::allocFromCurrentHeap(ModelAnimator::k3dsSize, sizeof(ModelAnimator));
        gAnimator = new (block) ModelAnimator(int32_t(text.size()) - 1, nullptr, int32_t(x(0)));
        gAnimator->address3ds = sead::Heap::address3ds(block);
        for (size_t i = 1; i < text.size(); ++i)
            gAnimator->set(uint32_t(i - 1), text[i] == "n" ? nullptr : static_cast<BchAnimation*>(bch->animations.ptrs[x(i)]));
        gAnimator->setUp(-1, -1, inst);
        if (inst->skeleton)
            for (uint32_t i = 0; i < inst->skeleton->inverseCount; ++i)
                for (uint32_t k = 0; k < 12; ++k)
                    inst->skeleton->inverses[i][k] = float(16 * i + k);
        answer = line(inst);
    } else if (op == "yaask" || op == "yaplay") {
        AnimatorRequest r;
        r.count = int32_t(x(0));
        r.frames = int32_t(x(1));
        r.keep = uint8_t(x(2));
        for (size_t i = 0; 3 + 6 * i < text.size(); ++i) {
            AnimatorRequest::Play& p = r.plays[i];
            const size_t k = 3 + 6 * i;
            p.number = int32_t(x(k));
            p.from = toFloat(x(k + 1));
            p.rate = toFloat(x(k + 2));
            p.last = toFloat(x(k + 3));
            p.m10 = toFloat(x(k + 4));
            p.loop = int8_t(x(k + 5));
        }
        if (op == "yaask")
            a->next = r;
        else
            answer = hx(a->play(r)) + " " + area_ops::animator(*a);
    } else if (op == "yastep") {
        for (uint32_t i = 0; i < std::max(x(0), 1u); ++i)
            a->step();
        answer = line(nullptr);
    } else if (op == "yawrite") {
        a->apply(*inst, int32_t(x(0)));
        answer = line(inst);
    } else if (op == "yap") {
        AnimatorPlay& p = playOf(x(0), x(1));
        float* const floats[] = {&p.m08, &p.m0C, &p.m10, &p.m14};
        const uint32_t off = x(2), v = x(3);
        if (off >= 8 && off < 0x18)
            *floats[off / 4 - 2] = toFloat(v);
        else if (off == 0x20)
            p.m20 = toFloat(v);
        else
            (off == 0x24 ? p.m24 : off == 0x25 ? p.m25 : off == 0x26 ? p.m26 : p.m1C) = uint8_t(v);
    } else if (op == "yaa") {
        const uint32_t v = x(1);
        switch (x(0)) {
        case 0x00: a->kind = int32_t(v); break;
        case 0x88: a->m88 = toFloat(v); break;
        case 0x8C: a->m8C = toFloat(v); break;
        case 0x94: a->slots = nullptr; break;
        case 0xA4: a->mA4 = v; break;
        }
    } else if (op == "yai") {
        static std::vector<float> made;
        switch (x(0)) {
        case 0x20: inst->states = nullptr; break;
        case 0x24:
            if (x(1))
                inst->skeleton->poseCount = 0;
            else
                inst->skeleton = nullptr;
            break;
        case 0x34:
            made.assign(x(1), 0.0f);
            inst->weights = {};
            inst->weights.data = x(1) ? made.data() : nullptr;
            inst->weights.count = x(1);
            break;
        }
    } else if (op == "yaw") {
        for (size_t i = 0; i + 1 < text.size(); ++i)
            inst->weights.data[x(0) + i] = toFloat(x(i + 1));
    } else if (op == "yapose") {
        for (size_t i = 0; i + 2 < text.size(); ++i) {
            const uint32_t v = x(i + 2);
            std::memcpy(reinterpret_cast<uint8_t*>(&inst->skeleton->poses[x(0)]) + x(1) + 4 * i, &v, 4);
        }
    } else if (op == "yaword") {
        auto* const bch = dynamic_cast<BchResource*>(last);
        H3dResource& h = *bch->h3d;
        const uint32_t contents = albw_ctr::le32(h.header + 8);
        const auto placed = [&](uint32_t off) { return BchRef{kBchContents, off - contents}; };
        std::vector<BchRelocation> kept;
        for (const BchRelocation& r : h.relocations)
            if (r.at.section != kBchContents || r.at.offset != placed(x(0)).offset)
                kept.push_back(r);
        for (const BchRelocation& r : h.relocations)
            if (r.at.section == kBchContents && r.at.offset == placed(x(1)).offset)
                kept.push_back({placed(x(0)), r.to, r.type});
        h.relocations = kept;
        h.relocationsByPlace.clear();
    } else if (op == "yatarget") {
        a->slots[x(0)].targets.data[x(1)] = uint16_t(x(2));
    } else {
        return false;
    }
    return true;
}

}  // namespace anim_ops
}  // namespace objtest

#endif
