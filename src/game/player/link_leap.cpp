// Off a ledge (link_leap.h).
#include "game/player/link_leap.h"

#include <cmath>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/collision/collision_mgr.h"
#include "game/collision/shape.h"
#include "game/common/not_ported.h"
#include "game/common/way_math.h"
#include "game/engine/vec_math.h"
#include "game/player/player.h"
#include "game/player/state_action.h"

namespace albw {
namespace player {

namespace {

constexpr uint32_t kJump = 0x13;   // groundMaterialName: "Jump"
constexpr float kLeast = 0x1p-23f;

void copy3(float to[3], const float from[3]) {
    for (int32_t i = 0; i < 3; ++i)
        to[i] = from[i];
}

// How far a face looks up, by the bits of the sum the original makes with (0, 1, 0).
int32_t upOf(const LineAnswer& answer) {
    const float* const n = answer.normal;
    return albw_f32_bits_s(albw_f32_canon(albw_vfp_mla(albw_vfp_mla(n[0] * 0.0f, n[1], 1.0f), n[2], 0.0f)));
}

}  // namespace

// 0x00377220
void LeapProbe::begin(uint32_t number_, float radius_, bool edgesOnly_, bool notWalls_) {
    told.object = this;
    told.method = &LeapProbe::counts;
    number = number_;
    radius = radius_;
    kind = 0x1F;
    way = 0;
    edgesOnly = edgesOnly_;
    notWalls = notWalls_;
    facing = 0;
}

// 0x00377288
void LeapProbe::beginFacing(uint32_t way_) {
    begin(0, 0.0f, false, false);
    way = way_;
    facing = 1;
}

// 0x0037709C
int32_t LeapProbe::counts(const LineAnswer* answer) {
    const uint32_t type = answer->type();
    if (edgesOnly && answer->surface() == kJump && type != 2)
        return 0;
    if (notWalls && upOf(*answer) < 0x3DCCCCCD)   // 0.1
        return 0;
    if (answer->surface() == kJump && type == 2) {
        if (facing) {
            float ahead[3];
            way_along(ahead, way, 1.0f);
            ahead[1] = 0.0f;
            const float* const n = answer->normal;
            const float dot = albw_vfp_mla(albw_vfp_mla(n[0] * ahead[0], n[1], ahead[1]), n[2], ahead[2]);
            if (arm_fcmp(dot, 0.0f).gt())
                return 0;
        }
    } else if (type < 3 || type > 6 || upOf(*answer) > 0x3F7D70A4) {   // 0.99
        return 0;
    }
    surface = uint8_t(answer->surface());
    kind = answer->kind;
    copy3(normal, answer->normal);
    return 1;
}

// 0x00376DF8
bool LeapProbe::goes(const float from[3], const float to[3]) {
    float place[3];
    LineQuery query;
    query.place = place;
    query.listener = &told;
    query.number = number;
    query.mask = 0x5BF;
    query.m2C = radius;
    query.m30[1] = radius;

    float way_[3], start[3], end[3];
    vec3_sub(way_, to, from);
    float left = albw_f32_canon(std::sqrt(albw_vfp_mla(albw_vfp_mla(way_[0] * way_[0], way_[1], way_[1]), way_[2], way_[2])));
    const float step = radius * 2.0f;
    if (arm_fcmp(left, 0.0f).gt()) {
        const float part = step / left;
        for (float& v : way_)
            v = v * part;
    }
    copy3(start, from);
    vec3_add(end, start, way_);
    copy3(place, end);
    while (arm_fcmp(left, 0.0f).gt()) {
        if (!arm_fcmp(left, step).hi()) {
            copy3(end, to);
            copy3(place, to);
        }
        query.from = start;
        query.to = end;
        if (CollisionMgr::ball(CollisionMgr::sInstance, query, 0xFF, 2.0f, 4.0f))
            for (int32_t i = 0; i < 3; ++i) {
                const float moved = place[i] - end[i];
                if (arm_fcmp(-kLeast, moved).hi() || arm_fcmp(moved, kLeast).hi())
                    return true;
            }
        vec3_add(start, start, way_);
        vec3_add(end, end, way_);
        left = left - step;
        copy3(place, end);
    }
    return false;
}

// 0x005465D0
bool leapMeets(const StateAction& action, LeapProbe& probe, const uint32_t& angle, float length, float down) {
    probe.number = action.player->m2CC;
    probe.radius = 0.4f;
    float from[3] = {action.position[0], action.position[1] + 0.01f, action.position[2]};
    float to[3];
    copy3(to, from);
    moveAlong(to, angle, length);
    if (probe.goes(from, to))
        return true;
    copy3(from, to);
    to[1] = to[1] - down;
    return probe.goes(from, to);
}

}  // namespace player
}  // namespace albw
