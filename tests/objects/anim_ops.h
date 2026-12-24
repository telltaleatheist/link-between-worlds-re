// A model's animations played (docs/animations.md, "How the game plays one"): our side of startup_anim.py, which says what
// each operation is.
#ifndef ALBW_TESTS_OBJECTS_ANIM_OPS_H
#define ALBW_TESTS_OBJECTS_ANIM_OPS_H

#include <cmath>
#include <cstring>
#include <string>
#include <utility>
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

inline ModelAnimator* gAnimator = nullptr;

inline H3dFrame gSlot;   // 'yaslot'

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
            if (s.key || s.rounds)   // read since the clip started
                out += words(s.part, 4) + ",";
        }
    return out + "&" + (inst ? model(*inst) : "");
}

// What an animator is made of: its kind, its table, its joints left out, and what it is asked next.
inline std::string whole(const ModelAnimator& a) {
    std::string out = hx(uint32_t(a.kind)) + "," + hx(uint32_t(a.tableSize)) + ":";
    for (int32_t i = 0; a.table && i < a.tableSize; ++i)
        out += hx(area_ops::a3(a.table[i])) + ",";
    out += ":" + hx(uint32_t(a.stepNum)) + "," + hx(uint32_t(a.stepMax)) + "," + hx(uint32_t(a.slotCount)) + ":";
    for (int32_t i = 0; i < a.stepNum; ++i)
        out += hx(a.steps[i]) + ",";
    out += ":" + hx(uint32_t(a.next.count)) + "," + hx(uint32_t(a.next.frames)) + "," + hx(a.next.keep);
    for (int32_t i = 0; i < a.next.count && i < AnimatorRequest::kRoom; ++i) {
        const AnimatorRequest::Play& p = a.next.plays[i];
        out += "|" + hx(uint32_t(p.number)) + "," + words(&p.from, 4) + "," + hx(uint8_t(p.loop));
    }
    return out;
}

// A name for a lookup: '@n' animation n's own, '#k' joint k's and '%k' mesh k's in the model's name trees, '-' none, or itself.
inline std::string nameOf(const std::string& word, const BchResource* bch, const ModelInstance* inst) {
    const auto text = [](const H3dResource& h, BchRef at) { return std::string(reinterpret_cast<const char*>(bchTarget(h, at, 0).host)); };
    if (word == "-")
        return "";
    const uint32_t n = word.size() > 1 ? uint32_t(std::strtoul(word.c_str() + 1, nullptr, 16)) : 0;
    if (word[0] == '@') {
        const BchAnimation& a = *static_cast<BchAnimation*>(bch->animations.ptrs[n]);
        return text(*a.h3d, a.record);
    }
    if (word[0] != '#' && word[0] != '%')
        return word;
    const BchModel& m = *inst->model;
    const BchTarget tree = bchTarget(*m.h3d, {m.model.section, m.model.offset + (word[0] == '#' ? 0x78 : 0x8C)}, 0);
    return text(*m.h3d, {tree.ref.section, tree.ref.offset + 12 * (n + 1) + 8});
}

inline AnimatorPlay& playOf(uint32_t list, uint32_t i) { return (list ? gAnimator->plays1 : gAnimator->plays0).ptr[i]; }

template <class X>
bool op(const std::string& op, const std::vector<std::string>& text, X x, ModelInstance* inst, sead::LoadedResource* last,
        std::string& answer) {
    ModelAnimator* const a = gAnimator;
    if (op == "yanew") {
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
    } else if (op == "yaask" || op == "yaplay" || op == "yaagain" || op == "yawant") {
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
        else if (op == "yawant")
            a->ask(r);
        else if (op == "yaagain")
            a->playAgain(r);
        else
            answer = hx(a->play(r)) + " " + area_ops::animator(*a);
        if (op == "yawant" || op == "yaagain")
            answer = whole(*a) + " " + area_ops::animator(*a);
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
    } else if (op == "yaname") {
        const char* const name = a->nameOf(x(0));
        answer = *name ? name : "-";
    } else if (op == "yaa") {
        const uint32_t v = x(1);
        switch (x(0)) {
        case 0x00: a->kind = int32_t(v); break;
        case 0x08: a->table = nullptr; break;
        case 0x88: a->m88 = toFloat(v); break;
        case 0x8C: a->m8C = toFloat(v); break;
        case 0x94: a->slots = nullptr; break;
        case 0xA4: a->effects = v ? area_ops::noted() : nullptr; break;
        }
    } else if (op == "yai") {
        static std::vector<float> made;
        switch (x(0)) {
        case 0x20: inst->states = nullptr; break;
        case 0x50: inst->model = nullptr; break;
        case 0x5C: inst->meshes.ptrs[x(1)] = nullptr; break;
        case 0x5E: std::swap(inst->meshes.ptrs[0], inst->meshes.ptrs[x(1)]); break;
        case 0x5D: inst->meshes.ptrNum = int32_t(x(1)); break;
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
    } else if (op == "yabytes") {
        for (size_t i = 0; 2 * i < text[1].size(); ++i)
            dynamic_cast<BchResource*>(last)->h3d->header[x(0) + i] = uint8_t(std::stoul(text[1].substr(2 * i, 2), nullptr, 16));
    } else if (op == "yaslot") {
        const H3dResource& h = *dynamic_cast<BchResource*>(last)->h3d;
        gSlot.key = x(0) ? x(0) - albw_ctr::le32(h.header + 8) + 1 : 0;
        gSlot.rounds = int32_t(x(1));
        gSlot.from = toFloat(x(2));
        gSlot.until = toFloat(x(3));
        for (size_t i = 0; i < 4; ++i)
            gSlot.part[i] = toFloat(x(4 + i));
    } else if (op == "yacurve") {
        const H3dResource& h = *dynamic_cast<BchResource*>(last)->h3d;
        const BchRef curve{kBchContents, x(0) - albw_ctr::le32(h.header + 8)};
        answer.clear();
        for (size_t i = 1; i < text.size(); ++i) {
            const float v = h3dReadCurve(h, curve, {&gSlot, 1}, toFloat(x(i)));
            answer += words(&v, 1) + ":" + hx(gSlot.key ? h.contents.address3ds + gSlot.key - 1 : 0) + "," + words(&gSlot.rounds, 7) + ";";
        }
    } else if (op == "yadoor") {
        static albw::Actor00726954& door = *::new objtest::QuietSwingDoor;
        const std::string gone = text.size() > 1 ? text[1] : "";
        door.instance = gone == "i" ? nullptr : inst;
        door.animator = gone == "a" ? nullptr : a;
        albw::player::gameHost().call1E4090(&door, int32_t(x(0)));
        answer = line(inst);
    } else if (op == "yatrack") {
        const auto& clip = *static_cast<const BchAnimation*>(dynamic_cast<BchResource*>(last)->animations.ptrs[x(0)]);
        answer.clear();
        for (size_t i = 2; i < text.size(); ++i) {
            uint32_t bits[16] = {0xFFFFFFFFu};
            for (uint32_t k = 1; k < 16; ++k)
                bits[k] = 0x3F800000u + k;
            BchBonePose pose;
            static_assert(sizeof pose == sizeof bits, "a joint's pose is 16 words");
            std::memcpy(static_cast<void*>(&pose), bits, sizeof pose);
            albw::player::gameHost().call568068(clip, &pose, int32_t(x(1)), toFloat(x(i)));
            std::memcpy(bits, &pose, sizeof bits);
            float shown[16];
            std::memcpy(shown, bits, sizeof shown);
            answer += words(shown, 16) + ";";
        }
    } else if (op == "yafind") {
        const auto* const bch = dynamic_cast<BchResource*>(last);
        const std::string name = nameOf(text[2], bch, inst), gone = text.size() > 3 ? text[3] : "";
        (x(0) ? ModelAnimator::setMaterials : ModelAnimator::setJoints)(gone == "a" ? nullptr : a, x(1), sead::SafeString(name.c_str()), gone == "r" ? nullptr : bch);
        answer = whole(*a);
    } else if (op == "yabind") {
        BchAnimation& clip = *a->table[x(0) < uint32_t(a->tableSize) ? x(0) : 0];
        std::memset(clip.targets.data, 0x77, 2 * clip.targets.size);
        answer = hx(a->bindTo(x(0), *inst));
        for (uint32_t i = 0; i < clip.targets.size; ++i)
            answer += "," + hx(clip.targets.data[i]);
        answer += ";" + model(*inst);
    } else if (op == "yareq") {
        const AnimatorRequest r(int32_t(x(0)), int32_t(x(1)), uint8_t(x(2)));
        const AnimatorRequest::Play& p = r.plays[0];
        answer = hx(uint32_t(r.count)) + "," + hx(uint32_t(AnimatorRequest::kRoom)) + "," + hx(uint32_t(p.number)) + "," + words(&p.from, 4) + "," + hx(uint8_t(p.loop)) + "," +
                 hx(uint32_t(r.frames)) + "," + hx(r.keep);
    } else if (op == "yaout") {
        a->leaveOut(*inst, sead::SafeString(nameOf(text[0], nullptr, inst).c_str()));
        answer = whole(*a);
    } else if (op == "yasetup") {
        sead::ScopedCurrentHeapSetter current(albw::ResourceRoot::sInstance->slots[0].heap);
        a->setUp(int32_t(x(0)), int32_t(x(1)), nullptr);
        answer = whole(*a);
    } else if (op == "yajoint" || op == "yamesh") {
        const std::string name = nameOf(text[0], nullptr, inst);
        answer = hx(op == "yajoint" ? inst->joint(sead::SafeString(name.c_str())) : uint32_t(inst->meshNamed(sead::SafeString(name.c_str()))));
    } else if (op == "yarest") {
        const std::string gone = text.empty() ? "" : text[0];
        ModelInstance::rest(gone == "i" ? nullptr : inst, gone == "a" ? nullptr : a);
        answer = whole(*a) + ";" + model(*inst);
    } else if (op == "yastates") {
        sead::ScopedCurrentHeapSetter current(albw::ResourceRoot::sInstance->slots[0].heap);
        const BchModel& m = *inst->model;
        if (text.size() > 2) {   // the first material's flags in the file
            const BchTarget t = bchTarget(*m.h3d, bchTarget(*m.h3d, {m.model.section, m.model.offset + 0x34}, 0).ref, 0);
            t.host[4] = uint8_t(x(2)), t.host[5] = uint8_t(x(2) >> 8);
        }
        BchStateSet set;
        inst->model->buildStates(set, x(0) ? renderHeap() : nullptr, x(1) ? renderHeap() : nullptr);
        answer = hx(area_ops::a3(set.states)) + "," + hx(set.count);
        for (uint32_t i = 0; i < set.count; ++i)
            answer += "," + hx(set.states[i].flags);
    } else if (op == "yaarg") {
        const ModelInstanceArg r(inst->model);
        const bool none = !r.source && !r.heap && !r.workHeap && !r.slotHeap && !r.slotHeap2 && !r.skeleton && !r.states && !*r.resourceName.cstr() && !*r.modelName.cstr();
        answer = hx(area_ops::a3(r.model)) + "," + hx(none) + "," + hx(r.flags) + "," + hx(r.type) + "," + hx(r.mode) + "," + hx(r.ownStates) + "," + hx(r.layer);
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
