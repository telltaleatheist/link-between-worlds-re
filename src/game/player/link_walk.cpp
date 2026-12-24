// What Link's machine and kind 0's action ask as he stands and walks (link_walk.h).
#include "game/player/link_walk.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "game/collision/collision_mgr.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/engine/vec_math.h"
#include "game/graphics/model_animator.h"
#include "game/player/hit_receiver.h"
#include "game/player/player_states.h"
#include "game/player/state_machine.h"
#include "game/sead/mathf.h"

namespace albw {
namespace player {

namespace {

// The ground's flags 1 and 8, or +0x168.
bool onFloor(const PlayerPart604& moves) { return (moves.ground.flags & 9) != 0 || moves.m168 != 0; }

constexpr int32_t kFlippers = 0x1C;

}  // namespace

// 0x00552FDC
bool movingOnFloor(const PlayerPart604& moves, float below) {
    if ((moves.ground.flags & 9) == 0)
        return false;
    if (albw_fcmp_gt(0.0f, below))
        return true;
    if (albw_fcmp_eq(moves.m4CC, 0.0f))
        return false;
    const float* v = moves.speed;
    const float length = std::sqrt(albw_vfp_mla(albw_vfp_mla(v[0] * v[0], v[1], v[1]), v[2], v[2]));
    return albw_f32_bits_s(length) > 0x3D449BA6;   // 0.048, as a signed word
}

// 0x005531F8
bool turnsFromEdge(StateMachineHost& host, const PlayerPart604& moves, uint32_t* way) {
    uint32_t to = *way;
    const float x = moves.m4C0[0], z = moves.m4C0[2];
    if (!(albw_fcmp_eq(x, 0.0f) && albw_fcmp_eq(z, 0.0f))) {
        const uint32_t edge = sead::angleIdx(z, x);   // 0x004904CC, whose first float is x
        int32_t turn = int32_t(edge - to);
        if (0x638E38E3u > host.call58E2B8(&turn))
            return false;
        to = edge + 0x80000000u;
    }
    *way = to;
    return true;
}

// 0x001DCD60
int32_t jumpsOffEdge(StateMachineHost& host, Player& player, uint32_t* way, float below) {
    PlayerPart604* const moves = player.m604;
    if (!moves)
        originalFaults(0x00552FDC, "Link has nothing to stand with");   // FIX (A): docs/fixes.md
    return movingOnFloor(*moves, below) && turnsFromEdge(host, *moves, way) ? 1 : 0;
}

namespace {

// The motion that plays (+0x14 of its animator). FIX (A): docs/fixes.md.
display::AnimatorPlay& playing(const LinkModel::Motion& motion, uint32_t at) {
    if (!motion.animator || !motion.animator->plays0.ptr)
        originalFaults(at, "Link's motion has no animator");
    return *motion.animator->plays0.ptr;
}

}  // namespace

// 0x0028D7A4
void setRate(LinkModel::Motion& motion, float rate) {
    playing(motion, 0x0028D7A8).m10 = rate;
}

// 0x0053EE20
float rateOf(const LinkModel::Motion& motion) { return playing(motion, 0x0053EE24).m10; }

// 0x0053EE40
bool passedFrame(const LinkModel::Motion& motion, float frame) {
    const display::AnimatorPlay& play = playing(motion, 0x0053EE44);
    const float now = play.m08, before = play.m0C, last = play.m14;
    if (!albw_fcmp_hi(before, now))
        return albw_fcmp_lt(before, frame) && albw_fcmp_ge(now, frame);
    // Round its end since the step before.
    if (albw_fcmp_hi(last, before) && !albw_fcmp_le(frame, before) && albw_fcmp_ls(frame, last))
        return true;
    return !albw_fcmp_lt(frame, 0.0f) && !albw_fcmp_hi(frame, now);
}

// 0x002900EC
float walkSpeed(StateMachine& machine, int32_t flat) {
    StateMachineHost& host = machine.host;
    float speed = albw_f32_from_bits(flat ? 0x3DAF1AA0u : 0x3DC28F5Cu) * machine.m14->m24;   // 0.0855, 0.095
    const uint32_t held = *machine.action().m44;
    if (held != 0) {
        Actor* const actor = host.actorById(held);
        if (actor && host.isRateActor(actor))
            speed = host.actorRate(static_cast<Actor007260D0*>(actor)) * speed;
    }
    return speed;
}

// 0x002D56A8
void walkAiming(StateAction& action, float scale) {
    StateMachineHost& host = action.machine->host;
    const float pushed = action.m48->m24;
    if (arm_fcmp(pushed, 0.0f).le()) {
        host.playAnim(&action.model->lower, action.model->upper.number, 1, true, 6);
        return;
    }
    const float speed = (scale * albw_f32_from_bits(0x3D4CCCCDu)) * pushed;   // 0.05
    const uint32_t way = host.call54C998(action.m48, *action.angle);
    float x, z;
    angle_table_pair(host.sinCos(), &x, &z, way);
    action.m38[0] = speed * x;
    action.m38[2] = speed * z;
    float faces[3];
    host.call4D80A4(faces, *action.angle, 1.0f);
    faces[1] = 0.0f;
    float goes[3] = {action.m38[0], action.m38[1], action.m38[2]};
    vec3_normalize(goes);
    const float dot = albw_vfp_mla(albw_vfp_mla(faces[0] * goes[0], faces[1], goes[1]), faces[2], goes[2]);
    // Within an eighth of a turn of the way he faces or of straight behind him (0.7071, by the bits): forward or back, else sideways.
    const bool along = albw_f32_bits_s(dot) > 0x3F350565 || albw_f32_bits(dot) > 0xBF350565u;
    host.call2D5350(&action, 1, along ? 0xD : 0xE, speed);
}

// 0x002D5350
void walkMotion(StateAction& action, int32_t walk, int32_t seven, float speed) {
    StateMachineHost& host = action.machine->host;
    LinkModel& body = *action.model;
    const auto ask = [&](int32_t anim, int32_t frames) {
        if (walk == 0)
            host.playAnim(&body.upper, anim, 1, true, frames);
        host.playAnim(&body.lower, anim, 1, true, frames);
    };
    int32_t anim;
    float rate;
    if (albw_fcmp_eq(speed, 0.0f)) {
        rate = 1.0f;
        anim = 0;
        ask(anim, 6);
    } else if (albw_f32_bits_s(speed) > 0x3D851EB8) {   // 0.065, as a signed word (0x0028F1FC)
        anim = 10;
        rate = speed * albw_f32_from_bits(0x41B33333u);   // 22.4
        ask(anim, 6);
    } else if (albw_f32_bits_s(speed) > 0x3D0F5C29) {   // 0.035, as a signed word (0x0028F2B8)
        anim = seven;
        rate = speed * 32.0f;
        ask(anim, body.upper.number == 5 || body.upper.number == 6 ? 12 : 6);
    } else {
        anim = 5;
        rate = speed * albw_f32_from_bits(0x420CCCCDu);   // 35.2
        ask(anim, 12);
    }
    if (action.m40->flat())
        rate = rate * albw_f32_from_bits(0x3F666666u);   // 0.9
    if (*action.m44 != 0)
        host.playAnim(&body.upper, 0x59, 1, true, 6);
    if (walk == 0)
        host.call28D7A4(&body.upper, *action.m44 == 0 ? rate : 1.0f);
    host.call28D7A4(&body.lower, rate);
    host.footstepSounds(&action, anim, rate);
}

// 0x002D57FC
void stepSounds(StateAction& action, int32_t anim, float rate) {
    float first, second;
    switch (anim) {
    case 5:
    case 7:
        first = 16.0f, second = 46.0f;
        break;
    case 10:
        first = 38.0f, second = 8.0f;
        break;
    case 13:
        first = 15.0f, second = 33.0f;
        break;
    case 14:
        first = 23.0f, second = 0.0f;
        break;
    default:
        return;
    }
    if (action.m40->flat() || !onFloor(*action.m50))
        return;
    StateMachineHost& host = action.machine->host;
    LinkModel::Motion* const legs = &action.model->lower;
    if (host.call53EE40(legs, first) != 0 || host.call53EE40(legs, second) != 0)
        host.call4EB78C(rate);
}

// 0x002D55E8
int32_t groundState(StateAction& action) {
    const PlayerPart604& moves = *action.m50;
    const bool wet = (moves.ground.m04 & 0x80) != 0;
    int16_t state;
    if (wet && moves.ground.kind == 0xC) {
        if (action.player->part40C.m28[kFlippers] == 0) {   // 0x0052EE94
            state = 0x12;
        } else {
            // 0x00352198
            action.machine->host.logState(0.0f, &action.player->effects, sead::SafeString("ac_WaterFall"), 2);
            state = 0x3F;
        }
    } else if (wet && moves.ground.kind == 0xB) {
        state = 0x14;
    } else if (wet && moves.ground.kind == 6) {
        state = 0x13;
    } else {
        return 0;
    }
    action.request = state;
    return 1;
}

// 0x002D5A38
int32_t dropsDown(StateAction& action) {
    if (onFloor(*action.m50))
        return 0;
    if (!(albw_f32_bits(action.m34[1]) > 0xBE23D70Au))   // -0.16, as an unsigned word
        return 0;
    if (action.machine->host.call52E454(action.player, action.player->m3D0, albw_f32_from_bits(0x3F666666u), 1) == 0)
        return 0;
    action.request = 7;
    return 1;
}

// 0x002D5AB0
void sizeBack(StateAction& action) {
    const float size = action.model->mFC;
    action.model->mFC = albw_vfp_mla(size, 1.0f - size, albw_f32_from_bits(0x3D4CCCCDu));   // 0.05
}

// 0x005466E8
uint32_t swordAsked(StateAction& action, uint32_t* way, uint32_t from) {
    if (!onFloor(*action.m50))
        return 0;
    return action.machine->host.call54CB00(action.m48, way, from, action.player) == 0 ? 0x2A : 0;
}

// 0x003617B0
int32_t tryHits(StateMachineHost& host, HitReceiver& r, int32_t body, int32_t head) {
    r.m33F = 0;
    for (int i = 0; i < 3; ++i)
        r.m340[i] = r.m354[i] = r.m360[i] = 0.0f;
    r.m34C = 0;
    r.m350 = nullptr;
    r.m5D1 = 0;
    CollisionQuery q;
    q.listener = &r.onHit;
    q.room = -1;
    if (body != 0) {
        q.place = r.m354;
        q.number = r.target.number;
        q.reaction = r.m5C8[1];
        q.shape = &r.body;
        q.m20 = 1;
        r.m5D0 = 1;
        host.call4A9640(host.object709D28(), q, 0xC);
    }
    if (head != 0) {
        q.place = nullptr;
        q.number = r.target.number;
        q.reaction = r.m5C8[1];
        q.shape = &r.head;
        q.m20 = 1;
        r.m5D0 = 0;
        host.call4A9640(host.object709D28(), q, 0xC);
    }
    return int8_t(r.m33F);
}

// 0x00361910
int32_t tryShield(StateMachineHost& host, HitReceiver& r) {
    if (!shieldReady(host, *r.player) || r.player->m5AC.flat())
        return 0;
    r.guard.flags = 0xE0;
    r.guard.m2C |= 0x70;
    CollisionQuery q;
    q.listener = &r.onGuarded;
    q.first = &r.on362198;
    q.number = r.player->m2CC;
    q.room = -1;
    q.m14 = 0xFFFFFFFFu;
    q.reaction = r.m5C8[0];
    q.shape = &r.guard;
    return int32_t(host.call4A9640(host.object709D28(), q, 0xC));
}

// 0x0053F5F4
uint8_t previousKind(const StateMachine& machine) {
    if (machine.previous == -1)
        return 0xFF;   // the statics before the table (0x00711198)
    if (machine.previous < 0 || machine.previous >= kStateCount)
        originalFaults(0x0053F5FC, "a state outside the table");   // FIX (A): docs/fixes.md
    return kStates[machine.previous].kind;
}

// 0x0052E58C
bool shieldReady(StateMachineHost& host, Player& player) {
    StateMachine* const machine = player.m614;
    if (host.call54000C(machine) == 0 || host.call53F5E0(machine) != 3)
        return false;
    return previousKind(*machine) != 2 || machine->frames >= 0x14;
}

// 0x005299E4
bool insideActor(StateMachineHost& host, const Actor00725F18& actor) {
    const float* const place = host.object70FB60()->m1C;
    if (!albw_fcmp_lo(place[1], actor.m3D0[1] - 0.5f) || !actor.m410)
        return false;
    const Shape* const shape = actor.m410->first();   // 0x00589A74
    if (!shape)
        originalFaults(0x00529A4C, "an actor with no box");   // FIX (A): docs/fixes.md
    const float* const low = shape->boxMin;
    const float* const high = shape->boxMax;
    static constexpr float kUp02[3] = {0.0f, 0.2f, 0.0f};
    float at[3];
    vec3_add(at, place, kUp02);
    return albw_fcmp_ls(low[0], at[0]) && albw_fcmp_ls(at[0], high[0]) && albw_fcmp_ls(low[1], at[1]) &&
           albw_fcmp_ls(at[1], high[1]) && albw_fcmp_ls(low[2], at[2]) && albw_fcmp_ge(high[2], at[2]);
}

// 0x005530A4
bool fallsIn(StateMachineHost& host, const PlayerPart604& moves) {
    if (moves.wall->flat())
        return false;
    const Object00709DF8* const world = Object00709DF8::sInstance;
    if (!world)
        originalFaults(0x005530C0, "no world");   // FIX (A): docs/fixes.md
    if (world->room.kind != 10 || world->room.number != 0 || host.call581D60() != 3)
        return false;
    // Kind 0: the word at 0x00693060.
    for (Actor** at = host.call5841A8(0, host.actors()->begin); at != host.actors()->end; at = host.call5841A8(0, at + 1)) {
        Actor* const actor = *at;
        if (actor && host.isActorType725F18(actor) && insideActor(host, *static_cast<Actor00725F18*>(actor)))
            return true;
    }
    return false;
}

// 0x0054682C
int32_t heldLook(StateAction& action, uint32_t id) {
    const Object00709DF8* const world = Object00709DF8::sInstance;
    if (!world)
        originalFaults(0x00546838, "no world");   // FIX (A): docs/fixes.md
    if (world->room.kind == 7 || world->room.kind == 0x25)
        return 0;
    StateMachineHost& host = action.machine->host;
    Actor* const actor = host.actorById(id);
    if (actor && host.call588BE4(actor) == 0x6E)   // the word at 0x00693218
        return 6;
    return 0;
}

// 0x0055365C
uint8_t waitLooks(WaitAction& action, float out[3]) {
    const int16_t state = action.machine->current;
    if (state == 2 || state == 3) {   // Jump, KokkoJump: as high as the jump began
        if (albw_fcmp_gt(action.position[1], action.m88)) {
            std::memcpy(out, action.position, 3 * sizeof(float));
            std::memcpy(&out[1], &action.m88, sizeof(float));
            return 0;
        }
    } else if (action.player->m620 != 0 && heldLook(action, action.player->m620) == 6) {
        std::memcpy(out, action.position, 3 * sizeof(float));
        return 6;
    }
    std::memcpy(out, action.position, 3 * sizeof(float));   // 0x005467C0
    return 0;
}

}  // namespace player
}  // namespace albw
