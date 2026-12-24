// The balls that hold Link (0x00341D28), decompiled by hand: one at his head and one at his feet, each asked of the world, which pushes him
// out of its walls and tells his listener what he stands on. docs/link.md, "The balls that hold him".
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/collision/line.h"
#include "game/common/not_ported.h"
#include "game/common/way_math.h"
#include "game/engine/vec_math.h"
#include "game/player/hit_receiver.h"
#include "game/player/player_model.h"
#include "game/player/player_step.h"
#include "game/player/state_machine.h"

namespace albw {
namespace player {

namespace {

constexpr float kRadius = 0.4f;
constexpr float kMost = 4.0f;          // of the radii a way may be long and still be gone in steps
constexpr int32_t kHalf = 0x3F000000;   // 0.5, the bits

// FIX (A): docs/fixes.md
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something of the balls that hold Link is not there: used through null");
    return *object;
}

void copy(float to[3], const float from[3]) { std::memcpy(to, from, 3 * sizeof(float)); }

// Something over his head: less of him is shown, unless an event has him.
void showLess(const Player& him, LinkModel* model, uint32_t at) {
    if (him.notInEvent())
        there(model, at).m104 = 0.5f;
}

}  // namespace

// 0x0052EB7C
bool Player::notInEvent() const { return there(m614, 0x0053F5E0).stateKind() != 0x14; }

// 0x0053F6D8
bool StateMachine::slipsAtWalls() const {
    switch (current) {
    case 0x02:
    case 0x41:
    case 0x4E:
    case 0x51:
    case 0x68:
    case 0x69:
    case 0x89: return false;
    default: return stateKind() != 0x16;
    }
}

// 0x0053FD00
bool StateMachine::strikes() const { return current == 0x2A || current == 0x34 || current == 0x38; }

// His place moved, and +0x16E: whether a ball has pushed him along the ground. `first`: whatever it was before.
void PlayerPart604::moveBy(const float way[3], bool first) {
    vec3_add(place, place, way);
    const bool level = albw_fcmp_eq(way[0], 0.0f) && albw_fcmp_eq(way[2], 0.0f);
    m16E = !level || (!first && m16E != 0);
}

// The ball at his head, from just under it up into it, for what hangs over him; told, a second, a fifth larger, that only sees.
void PlayerPart604::holdHead(bool tells, bool pushed) {
    const Player& him = *player;
    const StateMachine& machine = *him.m614;
    const int16_t state = machine.current;
    const bool high = state == 8 || state == 0x3C || state == 0x3B || state == 0x3E;
    there(place, 0x00341DD0);
    float at[3];
    headPlace(at, him, 0x00341DE4);
    if (!albw_fcmp_eq(m158[2], 0.0f)) {
        float ahead[3];
        way_along(ahead, there(angle, 0x00341E10), m158[2]);   // 0x004D80A4
        ahead[1] = 0.0f;
        vec3_add(at, ahead, at);
    }
    if (high)
        at[1] = at[1] + 0.4f;
    if (albw_fcmp_le(at[1], place[1]))
        at[1] = place[1];
    const bool low = albw_fcmp_gt(place[1], at[1]) || machine.stateKind() == 8;
    float over[3];
    vec3_sub(over, at, place);
    const float aside = albw_f32_canon(__builtin_sqrtf(albw_vfp_mla(over[0] * over[0], over[2], over[2])));
    if (int32_t(albw_f32_bits(aside)) > kHalf || machine.strikes()) {
        at[1] = place[1] + 0.2f;
    } else {
        const float behind[3] = {0.0f, 0.2f, -0.2f};
        vec3_add(at, place, behind);
    }
    if (high)
        at[1] = at[1] + 1.0f;
    if (low)
        at[1] = place[1] + 0.2f;
    at[1] = albw_f32_canon(at[1]);

    const float under[3] = {0.0f, -0.2f, 0.0f};
    vec3_add(m504, at, under);
    const float radius = (high ? 1.3f : 1.0f) * kRadius;
    float push[3] = {};
    LineQuery ball;
    ball.place = pushed ? push : nullptr;
    ball.listener = tells ? &told : nullptr;
    ball.number = number;
    ball.mask = 0x18;
    ball.to = at;
    ball.from = m504;
    ball.gathered = m16C;
    ball.m29 = !high;
    ball.m2C = radius;
    ball.m30[1] = radius;
    m164 = 1;
    if (gStepParts.ball(ball, 2.0f, kMost))
        showLess(him, model, 0x00342084);
    if (!high)
        push[1] = 0.0f;
    moveBy(push, true);

    if (!tells)
        return;
    LineQuery wide;
    wide.mask = 0x18;
    wide.to = at;
    wide.from = m504;
    wide.gathered = m16C;
    wide.m29 = !high;
    wide.m2C = wide.m30[1] = radius * 1.2f;
    if (gStepParts.ball(wide, 2.0f, kMost))
        showLess(him, model, 0x003421B0);
}

// A last one with +0x17C's height and size, for his state, along the way he came.
void PlayerPart604::holdLow(bool pushed) {
    float push[3] = {};
    const float radius = albw_f32_canon(m17C[1] * kRadius);
    float from[3], to[3];
    copy(from, lastPlace);
    copy(to, place);
    from[1] = to[1] = m17C[0];
    LineQuery ball;
    ball.place = pushed ? push : nullptr;
    ball.number = number;
    ball.mask = 0x39;
    ball.to = to;
    ball.from = from;
    ball.gathered = m16C;
    ball.m2C = ball.m30[1] = radius;
    gStepParts.ball(ball, 2.0f, kMost);
    push[1] = 0.0f;
    moveBy(push, false);
}

// 0x00341D28
void PlayerPart604::hold(bool tells, bool pushed) {
    if (tells)
        m1E0 = 0;
    const StateMachine& machine = there(there(player, 0x00341D4C).m614, 0x0053F7B8);
    if (machine.falling())
        return;
    uint8_t atHead = 0;
    if (m166) {
        holdHead(tells, pushed);
        atHead = m4B9[0];
    }

    // At his feet, from where he was to where he is
    float push[3] = {};
    const int16_t state = machine.current;
    const float size = m52D ? 0.8f : state == 0x45 || state == 0x49 ? 1.25f : 1.0f;
    float from[3];
    copy(from, &there(lastPlace, 0x00342240));
    if (!(albw_fcmp_eq(m4D8[0], 0.0f) && albw_fcmp_eq(m4D8[1], 0.0f) && albw_fcmp_eq(m4D8[2], 0.0f)))
        vec3_add(from, from, m4D8);
    LineQuery ball;
    ball.place = pushed ? push : nullptr;
    ball.listener = tells ? &told : nullptr;
    ball.number = number;
    ball.mask = state == 0x46 || state == 0x4E ? 0x5FF : 0x5BF;
    ball.to = place;
    ball.from = from;
    ball.gathered = m16C;
    ball.m2C = size * kRadius;
    ball.m30[1] = albw_vfp_mla(pushed ? 0.0f : -0.2f, size, kRadius);
    m164 = 0;
    gStepParts.ball(ball, 1.0f, kMost);
    // Against a wall with no floor under him: again from there, let down a little
    for (int32_t i = 0; i < 3 && m4B9[0] && !m4B9[1]; ++i) {
        m4B9[0] = 0;
        m4B9[1] = 0;
        if (pushed && machine.slipsAtWalls())
            push[1] = -0.05f;
        moveBy(push, false);
        push[0] = push[1] = push[2] = 0.0f;
        if (!ground.m20)
            ground.clear();
        gStepParts.ball(ball, 2.0f, kMost);
    }
    m4B9[2] = m4B9[1];
    if (m169 && !(ground.flags & 1) && !(ground.flags & 8) && !m168)
        m168 = 1;
    const uint8_t atFeet = m4B9[0];
    m4B9[3] = atFeet;
    moveBy(push, false);
    m4B9[0] = atHead | atFeet;

    if (m167 && tells)
        holdLow(pushed);
}

}  // namespace player
}  // namespace albw
