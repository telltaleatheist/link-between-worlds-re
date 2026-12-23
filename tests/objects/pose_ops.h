// Our side of startup_pose.py's ops: a model instance and its joints placed.
#ifndef ALBW_TESTS_OBJECTS_POSE_OPS_H
#define ALBW_TESTS_OBJECTS_POSE_OPS_H

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "game/graphics/bch_model.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_singleton.h"
#include "game/sdk/h3d_pose.h"
#include "h_ops.h"

namespace objtest {
namespace pose_ops {

using namespace albw::display;
using h_ops::hx;

inline float toFloat(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

constexpr uint32_t kNanBits = 0x7FC00000;

// Words of floats, every NaN alike.
inline std::string floats(const void* p, size_t n) {
    std::string out;
    for (size_t i = 0; i < n; ++i) {
        uint32_t v;
        std::memcpy(&v, static_cast<const uint8_t*>(p) + 4 * i, 4);
        out += (i ? "," : "") + hx((v & 0x7FFFFFFF) > 0x7F800000 ? kNanBits : v);
    }
    return out;
}

// What 0x004CEAF0 writes: the instance's matrices, then each joint's flags and place, and its scale so far for kind 2.
inline std::string placed(const ModelInstance& m) {
    std::string out = hx(m.flags) + ";" + floats(m.matrixB0, 12) + ";" + floats(m.rotation, 9) + ";" + floats(m.matrix104, 12);
    const BchSkeleton* const sk = m.skeleton;
    if (!sk || !sk->poses || !sk->inverses)
        return out;
    for (uint32_t i = 0; i < sk->poseCount; ++i) {
        const BchBonePose& pose = sk->poses[i];
        out += "|" + hx(pose.flags) + ":" + floats(pose.scale, 3) + ":" + floats(pose.matrix, 12) + ":" + floats(sk->inverses[i], 12);
        if (sk->m1CCount)
            out += ":" + floats(sk->m1C + 12 * i, 3);
    }
    return out;
}

// What the instance's +0x16C is given: it notes each joint it is told of, moves it and answers as asked.
struct Call : H3dJointCall {
    std::map<int32_t, uint32_t> answers;
    std::string told;
    int32_t placed(BchSkeleton& sk, int32_t joint) override {
        told += hx(uint32_t(joint)) + ":" + hx(sk.poses[joint].flags) + ":" + floats(sk.inverses[joint], 12) + ",";
        const auto answer = answers.find(joint);
        if (answer == answers.end())
            return 0;
        for (int k = 0; k < 12; ++k)
            sk.inverses[joint][k] = float(joint + 1) + 0.25f * float(k);
        return int32_t(answer->second);
    }
};
inline Call& call() {
    static Call c;
    return c;
}

template <class X>
bool op(const std::string& kind, const std::vector<std::string>& text, X x, ModelInstance* inst, std::string& answer) {
    if (kind[0] != 'j')
        return false;
    BchSkeleton* const sk = inst->skeleton;
    auto put = [&](void* p, size_t from) {
        for (size_t i = from; i < text.size(); ++i) {
            const uint32_t v = x(i);
            std::memcpy(static_cast<uint8_t*>(p) + 4 * (i - from), &v, 4);
        }
    };
    if (kind == "jflag") {
        for (uint32_t i = x(0); i < x(1); ++i)
            sk->poses[i].flags = (sk->poses[i].flags & x(2)) | x(3);
    } else if (kind == "jscale") {
        put(sk->poses[x(0)].scale, 1);
    } else if (kind == "jown") {
        put(sk->poses[x(0)].matrix, 1);
    } else if (kind == "jat") {
        put(sk->inverses[x(0)], 1);
    } else if (kind == "jall") {
        put(sk->m1C + 12 * x(0), 1);
    } else if (kind == "jparent") {
        sk->ids[x(0)] = uint16_t(x(1));
    } else if (kind == "jkind") {
        sk->kind = uint8_t(x(0));
    } else if (kind == "jcount") {
        sk->idCount = x(0);
    } else if (kind == "ji") {
        switch (x(0)) {
        case 0x74: put(inst->scale, 1); break;
        case 0x80: put(inst->matrix80, 1); break;
        case 0xB0: put(inst->matrixB0, 1); break;
        case 0xE0: put(inst->rotation, 1); break;
        case 0x104: put(inst->matrix104, 1); break;
        case 0x134: put(&inst->m134, 1); break;
        case 0x138: put(&inst->m138, 1); break;
        case 0x164: put(&inst->flags, 1); break;
        default: std::abort();
        }
    } else if (kind == "jskin") {
        inst->skinned = uint8_t(x(0));
    } else if (kind == "jcall") {
        call().answers.clear();
        for (size_t i = 1; i + 1 < text.size(); i += 2)
            call().answers[int32_t(x(i))] = x(i + 1);
        inst->m16C = x(0) ? &call() : nullptr;
    } else if (kind == "jlean") {
        RenderSingleton& s = *RenderSingleton::sInstance;
        s.m2B80 = x(0);
        for (size_t i = 0; i < 15; ++i)
            (i < 3 ? s.m2B68[i] : i < 6 ? s.m2B74[i - 3] : s.m2B84[i - 6]) = toFloat(x(i + 1));
    } else if (kind == "jnone") {
        switch (x(0)) {
        case 0: inst->skeleton = nullptr; break;
        case 1: sk->poses = nullptr; break;
        case 2: RenderSingleton::sInstance = nullptr; break;
        case 3: sk->poseCount = sk->idCount = 0; break;
        default: std::abort();
        }
    } else if (kind == "jshare" || kind == "jturn") {
        const float facing[3] = {toFloat(x(0)), toFloat(x(1)), toFloat(x(2))};
        const RenderSingleton& s = *RenderSingleton::sInstance;
        float out[9];
        if (kind == "jturn") {
            s.leanTurn(out, facing, toFloat(x(3)), toFloat(x(4)));
        } else {
            out[0] = s.leanShare(facing, toFloat(x(3)), toFloat(x(4)));
        }
        answer = floats(out, kind == "jturn" ? 9 : 1);
    } else if (kind == "jplace" || kind == "jpose") {
        if (kind == "jpose")
            inst->placeJoints();
        else
            h3dPlaceJoints(*sk, x(0) ? inst->matrix104 : nullptr, x(1) ? &call() : nullptr);
        answer = call().told + ";" + placed(*inst);
        call().told.clear();
    } else {
        return false;
    }
    return true;
}

}  // namespace pose_ops
}  // namespace objtest

#endif
