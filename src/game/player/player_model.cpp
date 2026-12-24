// Link's drawn model (player_model.h), decompiled by hand. docs/link-models.md, "His body".
#include "game/player/player_model.h"

#include <cfloat>
#include <cmath>
#include <cstring>
#include <initializer_list>
#include <new>

#include "crt/arm_arith.h"
#include "game/actor/actor_profile.h"
#include "game/common/angle_leaves.h"
#include "game/common/follow_view.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/way_math.h"
#include "game/common/world_objects.h"
#include "game/engine/camera_math.h"
#include "game/engine/euler_angles.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/holder_2c3034.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/player/effect_slots.h"
#include "game/player/link_models.h"
#include "game/sead/heap.h"

namespace albw {

using display::AnimatorPlay;
using display::AnimatorRequest;
using display::BchResource;
using display::FollowingView;
using display::ModelAnimator;
using display::ModelInstance;
using display::ModelInstanceArg;
using sead::SafeString;

namespace {

// FIX (A), here and at each originalFaults below: a read or a write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something Link's drawn model needs is not there, or has no room: used through null");
    return *object;
}

constexpr uint32_t kLink = 0x20;   // the word at 0x006930E0: his actor kind

const LinkModels& linkModels(uint32_t at, uint32_t modelsAt) {
    return there(there(Object00711010::sInstance, at).models, modelsAt);
}

// 0x0055326C: the file his motions and the animations of his versions are in.
const BchResource* motionFile() { return static_cast<const BchResource*>(actorProfile(kLink)->models[1]); }

// The name each animator is made with is not read (ModelAnimator's constructor).
ModelAnimator* newAnimator(int32_t count) {
    void* const block = sead::allocFromCurrentHeap(ModelAnimator::k3dsSize, sizeof(ModelAnimator));   // 0x0010BAB4
    if (!block)
        return nullptr;
    auto* const made = new (block) ModelAnimator(count, nullptr, 1);   // 0x0016A2FC
    made->address3ds = sead::Heap::address3ds(block);
    return made;
}

// The animation at frame 0, to be written into the model though it stands still.
void toStart(AnimatorPlay& play) {
    if (albw_fcmp_eq(play.m08, 0.0f))
        return;
    play.m08 = 0.0f;
    play.m26 = 1;
}

// `file`'s material animation `name` played by `animator` on `instance`, held at frame 0. `rateAt` is where the original stops it.
void holdVersion(ModelAnimator* animator, const char* name, ModelInstance& instance, uint32_t rateAt) {
    ModelAnimator::setMaterials(animator, 0, SafeString(name), motionFile());   // 0x00169608
    animator->setUp(-1, -1, nullptr);                                           // 0x0016A02C
    animator->bindTo(0, instance);                                              // 0x00133870
    animator->playAgain(AnimatorRequest(0, 10, 0));                             // 0x0016898C
    AnimatorPlay& play = there(animator->plays0.ptr, rateAt);
    play.m10 = 0.0f;
    toStart(play);
    animator->step();   // 0x00169A80
}

// The second axis of a joint's place, or its third.
void axisOf(float out[3], const float place[12], int axis) {
    for (int row = 0; row < 3; ++row)
        std::memcpy(&out[row], &place[4 * row + axis], sizeof(float));
}

}  // namespace

// 0x0028DD64
LinkModel::Motion::Motion(ModelInstance* of, bool isUpper) : upper(isUpper), instance(of) {
    animator = newAnimator(kLinkMotions);
    const LinkModels& models = linkModels(0x0028DDEC, 0x0028DDF8);
    for (int32_t n = 0; n < kLinkMotions; ++n)
        there(animator, 0x0016A2A8).set(uint32_t(n), models.motions[n]);   // 0x0016A2A4
    animator->setUp(0x20, 0x80, nullptr);                                  // 0x0016A02C
    if (upper) {
        animator->leaveOut(*instance, SafeString("waist_jnt"));   // 0x00584D1C
        for (const char* name : {"skl_root", "center"})
            animator->leaveOut(uint16_t(instance->joint(SafeString(name))));
    } else {
        animator->leaveOut(*instance, SafeString("stomach_jnt"));   // 0x00584D1C
    }

    const LinkMotionRow& row = gameTables().linkMotions[number];
    AnimatorRequest request(number, m06 ? 10 : 0, 0);
    AnimatorRequest::Play& play = request.plays[0];
    play.from = albw_fcmp_ls(0.0f, row.from) ? row.from : 0.0f;
    play.rate = row.rate;
    play.last = albw_fcmp_ge(row.last, 0.0f) ? row.last : -1.0f;
    play.loop = int8_t(row.loops);
    animator->playAgain(request);     // 0x0016898C
    animator->apply(*instance, 0);    // 0x00168E9C
}

// 0x0028D7DC
void LinkModel::Motion::takeMotions() {
    const LinkModels& models = linkModels(0x0028D7F0, 0x0028D7FC);
    for (int32_t n = 0; n < kLinkMotions; ++n)
        there(animator, 0x0016A2A8).set(uint32_t(n), models.motions[n]);   // 0x0016A2A4
}

// 0x0028C954
LinkModel::LinkModel(uint32_t address3ds)
    : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds),
      instance([] {
          ModelInstanceArg arg(linkModels(0x0028C994, 0x0028C99C).models[0]);
          arg.type = 1;
          arg.flags = 1;
          return display::createModelInstance(arg);   // 0x002C2D00
      }()),
      parts{newAnimator(1), newAnimator(1), newAnimator(1), newAnimator(1), newAnimator(1), newAnimator(1)},
      view([] {
          void* const block = sead::allocFromCurrentHeap(0x18C, sizeof(FollowingView));       // 0x0010BAB4
          return block ? new (block) FollowingView(sead::Heap::address3ds(block)) : nullptr;   // 0x0030022C
      }()),
      upper(instance, true), lower(instance, false) {
    FollowingView::setUp(view, 0x80, 0x80, 2, true, nullptr, 0);   // 0x002FF8A4; the size's words are at 0x0070FBF0
    const float offset[3] = {0.0f, 0.89f, 0.0f};                   // 0x0079605C
    std::memcpy(view->offset, offset, sizeof offset);
    if (albw_fcmp_ne(view->m164, 1.1f))
        view->flags |= FollowingView::kNewProjection;
    view->m164 = 1.1f;

    ModelInstanceArg arg(linkModels(0x0028CCF8, 0x0028CCFC).seconds[0]);
    arg.type = 1;
    arg.mode = 1;
    arg.skeleton = instance->skeleton;
    second = display::createModelInstance(arg);   // 0x002C2D00
    second->setLayer(0xA0);                       // slot +0x10
    second->flags |= 0x90000;

    ModelInstance& link = *instance;
    holdVersion(parts[kBody], "Link_Change", link, 0x0028CF10);
    holdVersion(parts[kSheath], "Link_SheathChange", link, 0x0028CFC4);
    sheathMesh = link.meshNamed(SafeString("sheath_mesh"));   // 0x00584C14
    holdVersion(parts[kBracelets], "Link_BraceletChange", link, 0x0028D090);
    braceletMesh = link.meshNamed(SafeString("bracelet_mesh"));
    holdVersion(parts[kGloves], "Link_GloveChange", link, 0x0028D15C);
    holdVersion(parts[kBoots], "Link_BootsChange", link, 0x0028D210);
    holdVersion(parts[kFace], "Link_FaceChange", link, 0x0028D2C8);
    toStart(*parts[kFace]->plays0.ptr);
    parts[kFace]->step();

    const auto joint = [&link](const char* name) { return link.joint(SafeString(name)); };   // 0x00564A78
    joints = {joint("skl_root"),  joint("center"),    joint("chest_jnt"),     joint("head_jnt"),  joint("neck_jnt"),
              joint("cl_LhandA"), joint("cl_RhandA"), joint("Lshoulder_jnt"), joint("LlegB_jnt"), joint("RlegB_jnt")};
    // The joints the first instance asks jointCall about as it places them. FIX (A): one the model hasn't is marked past its joints.
    const auto flagsOf = [&link](uint32_t number, uint32_t at) -> uint32_t& {
        const display::BchSkeleton& skeleton = *link.skeleton;
        if (number >= skeleton.poseCount)
            originalFaults(at, "a joint Link's model hasn't: another's flags changed past them");
        return skeleton.poses[number].flags;
    };
    flagsOf(joints.leftShoulder, 0x0028D45C) |= display::joint::kAsked;
    flagsOf(joints.head, 0x0028D47C) |= display::joint::kAsked;
    flagsOf(joints.leftHand, 0x0028D49C) |= display::joint::kAsked;
    flagsOf(joints.chest, 0x0028D4BC) &= ~display::joint::kAsked;
    link.m16C = &jointCall;
    link.placeJoints();                           // 0x004CEAF0
    link.m134 = albw_f32_bits(1.0f);
    m100 = 1.0f;
    m104 = 1.0f;
    for (int32_t i = 0; i < 3; ++i)
        bodyColors[i] = *link.stateWord(0, i);    // 0x00584CA8
}

// 0x0028D570
LinkModel::~LinkModel() = default;

namespace {

constexpr uint32_t kArmLimit = 0x20000000;    // at +0x128: from here on the arm is left as the motion has it
constexpr uint32_t kHeadLimit = 0x20000000;   // the word at 0x0070FB8C: how far round the head turns from the way he faces, 45 degrees

void putAxis(float place[12], const float in[3], int axis) {
    for (int row = 0; row < 3; ++row)
        std::memcpy(&place[4 * row + axis], &in[row], sizeof(float));
}

float lengthOf(const float v[3]) { return std::sqrt(albw_vfp_mla(albw_vfp_mla(v[0] * v[0], v[1], v[1]), v[2], v[2])); }

// `place` turned so that its axis `held` lies along `way`: the one after it is made square to that and to the one before, and that one
// square to both.
void holdAxis(float place[12], const float way[3], int held) {
    const int before = (held + 2) % 3, after = (held + 1) % 3;
    float a[3], b[3] = {way[0], way[1], way[2]}, c[3];
    axisOf(a, place, before);
    vec3_normalize(b);
    vec3_cross(c, a, b);
    vec3_normalize(c);
    vec3_cross(a, b, c);
    putAxis(place, b, held);
    putAxis(place, a, before);
    putAxis(place, c, after);
}

// How far up `way` points: its product with (0, 1, 0), added up as the code does.
float upward(const float way[3]) { return albw_vfp_mla(albw_vfp_mla(way[0] * 0.0f, way[1], 1.0f), way[2], 0.0f); }

// Whether `x` is past `most` or below its negative, compared as words: signed for the first, unsigned for the second.
bool past(float x, float most) { return albw_f32_bits_s(x) > albw_f32_bits_s(most) || albw_f32_bits(x) > albw_f32_bits(-most); }

void turnTo(float way[3], uint32_t angle) { player::vec3_rotate_y(gameTables().sinCos, way, angle - way_angle(way)); }

// The part of 0x003790A0 from 0x00379520 on: the way the head's second axis is to point, for it to face what is at `at`. `up` is the
// way it points by the motion, `facing` the way he faces.
void headWay(float way[3], const float at[3], const float head[3], const float up[3], uint32_t facing) {
    vec3_sub(way, at, head);
    vec3_normalize(way);
    uint32_t angle = way_angle(way);
    if (past(upward(way), 0.8f)) {   // nearly straight above or below: ahead, and half as far up
        angle = facing;
        turnTo(way, facing);
        float sum[3];
        vec3_add(sum, way, up);
        vec3_scale_by_reciprocal(way, sum, 2.0f);
        vec3_normalize(way);
    }
    float flat[3] = {way[0], 0.0f, way[2]}, ahead[3];
    vec3_normalize(flat);
    way_along(ahead, facing, 1.0f);
    const float alike = albw_vfp_mla(albw_vfp_mla(flat[0] * ahead[0], flat[1], 0.0f), flat[2], ahead[2]);
    if (albw_f32_bits(alike) > albw_f32_bits(-0.5f)) {   // behind him: ahead again
        angle = facing;
        turnTo(way, facing);
    } else if (kHeadLimit < angle_size(facing - angle)) {
        const uint32_t most = facing + kHeadLimit, least = facing - kHeadLimit;
        angle = angle_size(most - angle) < angle_size(least - angle) ? most : least;
        turnTo(way, angle);
    }

    // What he may look up or down: less when he faces away from the camera, within a quarter turn of 0x80000000.
    const float turned = float(angle_size(facing + 0x80000000u)) * 0x1p-31f;
    const float limit = albw_f32_bits_s(turned) < 0x3F000000 ? 0.6f : 0.8f;
    const float height = upward(way);
    if (albw_fcmp_gt(height, limit) || albw_f32_bits(height) > albw_f32_bits(-0.6f)) {
        if (albw_f32_bits_s(std::sqrt(albw_vfp_mla(way[0] * way[0], way[2], way[2]))) < albw_f32_bits_s(0.01f)) {
            way_along(way, angle, 1.0f);
            way[1] = 5.0f;
        }
        way[1] *= 0.4f;
        if (albw_fcmp_lo(height, 0.0f))
            way[1] *= 0.4f;
        vec3_normalize(way);
    }
}

// Whether each of `v` is within 0.01 of 0. A NaN is not.
bool nearNothing(const float v[3]) {
    for (int i = 0; i < 3; ++i)
        if (!(v[i] >= -0.01f && v[i] <= 0.01f))
            return false;
    return true;
}

}  // namespace

// 0x003790A0
int32_t LinkModel::JointCall::placed(display::BchSkeleton&, int32_t number) {
    LinkModel& link = *owner;
    const uint32_t joint = uint32_t(number);
    float(*const places)[12] = link.instance->skeleton->inverses;
    const auto holding = [&link](std::initializer_list<int16_t> motions) {
        for (const int16_t n : motions)
            if (link.upper.number == n)
                return link.m128 < int32_t(kArmLimit);
        return false;
    };
    if (joint == link.joints.leftShoulder) {
        if (holding({0x16, 0x17, 0x18, 0x19, 0x1E, 0x1F, 0x76})) {
            approach(link.shoulderUp, link.mBC, 0.1f, 0.05f, FLT_MAX);
            vec3_normalize(link.shoulderUp);
            holdAxis(places[joint], link.shoulderUp, 1);
        } else {
            axisOf(link.shoulderUp, places[joint], 1);
        }
    }
    if (joint == link.joints.leftHand) {
        if (holding({0x1A, 0x1B, 0x1C, 0x1D, 0x2C, 0x2D})) {
            const float way[3] = {-link.mBC[0], -link.mBC[1], -link.mBC[2]};
            approach(link.handOut, way, 0.1f, 0.05f, FLT_MAX);
            vec3_normalize(link.handOut);
            holdAxis(places[joint], link.handOut, 2);
        } else {
            axisOf(link.handOut, places[joint], 2);
        }
    }
    if (joint == link.joints.head) {
        float axes[3][3];
        for (int i = 0; i < 3; ++i)
            axisOf(axes[i], places[joint], i);
        const float(&up)[3] = axes[1];
        if (link.mCB) {
            float at[3], way[3];
            axisOf(at, places[joint], 3);
            headWay(way, link.mD0, at, up, link.m124);
            if (link.mCD) {
                std::memcpy(link.headUp, way, sizeof way);
                std::memset(link.mE8, 0, sizeof link.mE8);
            } else if (link.mCA) {
                spring(link.headUp, link.mE8, way, link.m11C[0], link.m11C[1]);
            } else if (nearNothing(up)) {
                link.mCB = 0;
                std::memcpy(link.headUp, up, sizeof up);
            } else if (spring(link.headUp, link.mE8, up, link.m11C[0], link.m11C[1], 0.01f)) {
                link.mCB = 0;
            }
            holdAxis(places[joint], link.headUp, 1);
            mtx34_scale_columns(places[joint], lengthOf(axes[0]), lengthOf(axes[1]), lengthOf(axes[2]));   // 0x004918CC
        } else {
            std::memcpy(link.headUp, up, sizeof up);
            link.mCA = 0;
        }
    }
    if (joint == link.joints.chest) {
        float turn[12];
        mtx34_from_euler_pitch_y(gameTables().sinCos, turn, link.m118, link.m114, 0);   // 0x00491E80
        mtx34_multiply(places[joint], places[joint], turn);                             // 0x001157FC
    }
    return 0;
}

}  // namespace albw
