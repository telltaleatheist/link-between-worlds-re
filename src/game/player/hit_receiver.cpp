// What can hit Link (hit_receiver.h), decompiled by hand.
#include "game/player/hit_receiver.h"

#include "crt/arm_arith.h"
#include "game/actor/actor_profile.h"
#include "game/common/not_ported.h"
#include "game/common/way_math.h"
#include "game/engine/mtx_math.h"
#include "game/engine/sin_cos_table.h"
#include "game/engine/vec_math.h"
#include "game/graphics/model_instance.h"
#include "game/player/player.h"
#include "game/player/player_model.h"
#include "game/player/state_machine.h"
#include "game/sdk/h3d_model.h"
#include "game/sead/ptr_array.h"

namespace albw {
namespace player {

namespace {

enum State : int16_t { SwordWalk = 0x2C, SwimDive = 0x42, DashShot = 0x45, DashBreak = 0x46, AnmFromFlow = 0x96, FlowRailMove = 0x97 };

template <class T>
T* there(T* p, uint32_t address) {   // FIX (A): docs/fixes.md
    if (!p)
        originalFaults(address, "what can hit Link reads through null");
    return p;
}

void set3(float out[3], float x, float y, float z) {
    out[0] = x;
    out[1] = y;
    out[2] = z;
}

// Where joint `joint` of his model is: 0x0053ECB4 for his head's, 0x0053ECF8 (`code`) for his center's. `read` is where
// the caller reads the matrix.
void jointPlace(float out[3], const Player& player, uint32_t LinkModel::Joints::*joint, uint32_t code, uint32_t read) {
    const LinkModel& model = *there(player.model, code);
    const display::BchSkeleton& skeleton = *there(there(model.instance, code + 8)->skeleton, code + 0x10);
    const float* const m = there(skeleton.inverses, read)[model.joints.*joint];
    set3(out, m[3], m[7], m[11]);
}

void centerPlace(float out[3], const Player& player, uint32_t read) { jointPlace(out, player, &LinkModel::Joints::center, 0x0053ECF8, read); }

// 0x0052E860: how much bigger than usual the ball at his feet is.
float bodyScale(const Player& player) {
    switch (there(player.m614, 0x0052E868)->current) {
    case SwordWalk:
    case AnmFromFlow:
    case FlowRailMove: return 1.25f;
    case DashShot: return 1.2f;
    default: return 1.0f;
    }
}

// 0x0054012C: whether others can touch him: never while he is a painting; and while he hops back from what he dashed
// into (DashBreak), not once the state has run 2 frames, unless he is below where he stood by then.
bool canBeTouched(const Player& player) {
    if (player.m5AC.flat())
        return false;
    StateMachine& machine = *player.m614;
    if (machine.current != DashBreak)
        return true;
    const auto& action = *there(std::get_if<StandInAction<9>>(machine.slot), 0x00540154);
    if (albw_fcmp_gt(action.m78, action.m80))
        return true;
    return !(albw_fcmp_hs(there(action.position, 0x00540170)[1] + 1.0f, action.m78) && machine.frames >= 2);
}

}  // namespace

void headPlace(float out[3], const Player& player, uint32_t read) { jointPlace(out, player, &LinkModel::Joints::head, 0x0053ECB4, read); }

// 0x003623F8
HitReceiver::HitReceiver(Player* player_, uint32_t address3ds)
    : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds),
      player(there(player_, 0x00362434)),
      place(player->m3D0),
      angle(&player->m3E8),
      target(address3ds + 0x264),
      paintingTarget(address3ds + 0x2C8) {
    set3(body.position, place[0], place[1] + 0.4f, place[2]);
    body.half = 0.4f;
    set3(head.position, place[0], place[1], place[2]);
    head.half = 0.4f;
    set3(ahead.position, place[0], place[1] + 0.5f, place[2]);
    ahead.half = 0.5f;
    set3(around.position, place[0], place[1] + 0.5f, place[2]);
    around.half = 1.0f;

    m398 = kFound;
    m39C = pointers;
    m3A0 = m3A4 = nodes;
    for (int32_t i = 0; i + 1 < kFound; ++i)
        nodes[i].next = &nodes[i + 1];

    const auto join = [this](CollisionTarget& t, Shape& shape, uint32_t list) {
        shape.update();
        t.shape = &shape;
        t.setActor(player->m2CC);
        t.hit.m1 = 0x11;
        t.hit.kind = 0;
        t.hit.m10 = 0;
        there(CollisionMgr::sInstance, 0x0010F1DC)->addTarget(t, list);
    };
    join(target, body, 8);
    join(paintingTarget, painting, 0xE);
    head.m2C |= 0x400000;
    onHit = Found(this, &HitReceiver::foundHit);
    onAhead = Found(this, &HitReceiver::foundAhead);
    onAround = Found(this, &HitReceiver::foundAround);
    onGuarded = Found(this, &HitReceiver::foundGuarded);
    on362198 = Found(this, &HitReceiver::found362198);
}

int32_t HitReceiver::foundHit(const LineAnswer*) { notPorted(0x00361B04); }
int32_t HitReceiver::foundAhead(const LineAnswer*) { notPorted(0x00361FA4); }
int32_t HitReceiver::foundGuarded(const LineAnswer*) { notPorted(0x00361BEC); }
int32_t HitReceiver::found362198(const LineAnswer*) { notPorted(0x00362198); }

// 0x003623E8
int32_t HitReceiver::foundAround(const LineAnswer*) {
    m5D2 = 1;
    return 0;
}

// 0x00361C34
void HitReceiver::step() {
    const bool isPainting = player->m5AC.flat();
    static constexpr float kRaise[3] = {0.0f, 0.4f, 0.0f};
    static constexpr float kCylinder[3] = {1.0f, 1.5f, 1.0f};

    // All of his place and none of his head's; a head at no number still makes this none.
    float feet[3], top[3], mixed[3];
    headPlace(top, *player, 0x00361C74);
    vec3_scale(feet, place, 1.0f);
    vec3_scale(top, top, 0.0f);
    vec3_add(mixed, feet, top);
    body.half = bodyScale(*player) * 0.4f;
    set3(body.position, mixed[0], place[1] + 0.4f, mixed[2]);
    if (player->m614->current == SwimDive)
        centerPlace(body.position, *player, 0x00361D30);
    if (player->m614->current == DashBreak)
        vec3_add(body.position, place, kRaise);

    headPlace(top, *player, 0x00361D8C);
    vec3_add(head.position, top, kRaise);

    set3(ahead.position, place[0], place[1] + 0.5f, place[2]);
    moveAlong(ahead.position, *angle, 0.5f);

    set3(around.position, place[0], place[1] + 1.0f, place[2]);

    float middle[3];
    centerPlace(middle, *player, 0x00361E34);
    moveAlong(middle, *angle, 0.3f);
    set3(guard.position, middle[0], place[1] + 0.75f, middle[2]);
    heartsLow(*player);   // asked, and the answer not used
    set3(guard.size, kCylinder[0], kCylinder[1], kCylinder[2]);

    if (isPainting) {
        float reach = there(player->m604, 0x00361EBC)->m54;
        if (albw_fcmp_le(reach, 0.0f))
            reach = -reach;
        reach *= 2.0f;
        float out[3] = {0.0f, 0.0f, 0.0f};
        way_along(out, *angle, reach);
        vec3_add(painting.position, place, out);
        painting.position[1] += 0.75f;
        set3(painting.size, kCylinder[0], kCylinder[1], kCylinder[2]);
    }

    for (Shape* const shape : {static_cast<Shape*>(&body), static_cast<Shape*>(&head), static_cast<Shape*>(&ahead),
                               static_cast<Shape*>(&around), static_cast<Shape*>(&guard), static_cast<Shape*>(&painting)})
        shape->update();
    target.on = canBeTouched(*player);
    paintingTarget.on = isPainting;
}

// 0x003619F4. FIX (A): a Player with no profile gets reactions at 0xE8.
void HitReceiver::prepareKind() {
    for (uint32_t i = 0; i < 2; ++i)   // 0x0054DDF4, which runs on into 0x0054DE00
        m5C8[i] = actorReaction(*there(there(player, 0x0054DDF4)->profile, 0x0054DDF4), i);
}

// 0x0052EEA4. `m599` counts quarters of a heart, as `m598` does.
bool heartsLow(const Player& player) {
    uint32_t low = 12;
    switch (player.m599) {
    case 3 * 4: low = 4; break;
    case 4 * 4:
    case 5 * 4: low = 6; break;
    case 6 * 4:
    case 7 * 4: low = 8; break;
    case 8 * 4:
    case 9 * 4: low = 10; break;
    default: break;
    }
    return player.m598 <= low;
}

// 0x00437950: the farther after the nearer; a distance that is no number counts as farther.
static int32_t byFar(const void* a, const void* b) {
    const float d = static_cast<const HitNode*>(a)->far - static_cast<const HitNode*>(b)->far;
    if (d == 0.0f)
        return 0;
    return d < 0.0f ? -1 : 1;
}

void HitReceiver::sortFound() {
    void* list[kFound];
    if (m394 < 0 || m394 > kFound)
        originalFaults(0x0048C258, "more actors found ahead of Link than there is room for");
    for (int32_t i = 0; i < m394; ++i)
        list[i] = m39C[i];
    sead::PtrArrayImpl found;
    found.ptrNum = m394;
    found.ptrNumMax = kFound;
    found.ptrs = list;
    found.shakerSort(byFar);
    for (int32_t i = 0; i < m394; ++i)
        m39C[i] = static_cast<HitNode*>(list[i]);
}

}  // namespace player
}  // namespace albw
