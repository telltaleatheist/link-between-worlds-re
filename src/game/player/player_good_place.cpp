// Where Link last stood well (0x0034097C), decompiled by hand: after the balls that hold him, whether this is a place he can be put back at
// after a fall, and the places kept. docs/link.md, "Where he last stood well".
#include <cfloat>
#include <cstring>
#include <variant>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/collision/line.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/way_math.h"
#include "game/common/world_objects.h"
#include "game/engine/vec_math.h"
#include "game/player/player_step.h"
#include "game/player/state_machine.h"

namespace albw {
namespace player {

namespace {

constexpr float kStepUp = 0.25f;            // the floor beside him is this near his height, or there is none
constexpr int32_t kStepUpBits = 0x3E800000;
constexpr int32_t kApartBits = 0x3FC00000;   // 1.5
constexpr uint32_t kLowest = 0xC1A00000;     // -20, the bits: below it he has fallen out of the world
constexpr uint32_t kPlain = 0x20000;         // a state's flag: his places are kept in it
// What he can stand on for good: the words at 0x006935F4, 0x006935CC, 0x006935D0, 0x006935EC, 0x006935F8, 0x0069307C, 0x00693078, 0x006935E8,
// 0x006935F0, 0x00693070, 0x0069306C and 0x0069345C: MapPartsFixed, MapField, MapDungeon, MapFixed, AreaLoad, MassBlockColorBlue and Red,
// MapBlock, MapSurfaceFixed, MapSurfaceFloor, MapSurfaceRoom and MojWaterModel1.
constexpr uint32_t kFirm[] = {0x165, 0x15B, 0x15C, 0x163, 0x166, 7, 6, 0x162, 0x164, 4, 3, 0xFF};
constexpr uint32_t kFloatRoom = 0;           // the word at 0x00693060: MapFloatRoom

// FIX (A): docs/fixes.md
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something of where Link stood well is not there: used through null");
    return *object;
}

void copy(float to[3], const float from[3]) { std::memcpy(to, from, 3 * sizeof(float)); }

bool isZero(float v) { return albw_fcmp_eq(v, 0.0f); }
bool isZero3(const float v[3]) { return isZero(v[0]) && isZero(v[1]) && isZero(v[2]); }

// On a floor that is not too steep to stand on.
bool standsWell(const PlayerPart604::Ground& ground) { return (ground.flags & 1) && (!(ground.flags & 2) || (ground.flags & 4)); }

}  // namespace

// 0x0053FC7C
bool StateMachine::keepsNoPlace() {
    if (mBC[0xCD - 0xBC] == 0)
        return true;
    there(slot, 0x0053FC8C);
    if (action().request != -2 || frames < 2)
        return true;
    const PlayerPart604::Ground& ground = there(there(player, 0x0053FCAC).m604, 0x0053FCB0).ground;
    if ((ground.m04 & 0x80) && ground.kind == 0xC && stateKind() != 8)   // in deep water, but not swimming
        return true;
    return !stateHas(kPlain, 0x0053FCE8);
}

// 0x0053FF58
bool StateMachine::staysPut() {
    switch (stateKind()) {
    case 1:
        if (current == 0x17)   // 0x00556F8C, through his action's +0x2C
            return false;
        break;
    case 2:
        if (const auto* const own = std::get_if<StandInAction<2>>(&there(slot, 0x0053FFA4)); own && own->m160 != 0)
            return false;
        break;
    case 6:
        if (const auto* const own = std::get_if<StandInAction<6>>(&there(slot, 0x0053FFB8)); own && own->m144 != 0)
            return false;
        break;
    default: break;
    }
    switch (current) {
    case 0x43:
    case 0x45:
    case 0x46:
    case 0x4E:
    case 0x74:
    case 0x75:
    case 0x77: return false;
    default: return stateKind() != 1;
    }
}

// Whether all he has touched in this step is the ground itself, not an actor that may move or be gone. `floats`: a floor that floats counts too.
bool PlayerPart604::onlyGround(bool floats) const {
    for (int32_t i = 0; i < touchedActors.count; ++i) {
        const uint32_t touchedNumber = touchedActors.data[i];
        if (touchedNumber == 0)
            continue;
        const Actor* const actor = Object00706E20::find(Object00706E20::sInstance, touchedNumber);
        if (!actor)
            return false;
        const uint32_t kind = actor->kind();
        bool firm = floats && kind == kFloatRoom;
        for (const uint32_t k : kFirm)
            firm |= kind == k;
        if (!firm)
            return false;
    }
    return true;
}

// How far from his own height the floor at `at` is, as its bits; far away when there is none within a quarter of a unit of `at`.
int32_t PlayerPart604::floorApart(const float at[3], uint32_t layers) {
    const float from[3] = {at[0], at[1] + kStepUp, at[2]};
    const float to[3] = {at[0], at[1] - kStepUp, at[2]};
    LineQuery down;
    down.listener = &ask3417D8;
    down.mask = 0xFF;
    down.to = to;
    down.from = from;
    down.gathered = 1;
    m1D4[1] = -FLT_MAX;
    const float floor = gStepParts.line(down, layers) ? m1D4[1] : -FLT_MAX;
    const float apart = albw_f32_canon(floor - place[1]);
    const uint32_t bits = albw_f32_bits(apart);
    return int32_t(albw_fcmp_le(apart, 0.0f) ? bits ^ 0x80000000u : bits);
}

// 0x0034097C
void PlayerPart604::ballsAndEdge() {
    m16E = 0;
    gStepParts.balls(*this, 1, 1);

    // Nothing asked of him and firm ground before and now: he stays where he was, but for what carries him.
    if (standsWell(ground) && standsWell(groundBefore) && !albw_fcmp_hi((&there(speed, 0x003409EC))[1], 0.0f) && isZero3(&there(m60, 0x00340A00)) &&
        there(there(player, 0x00340A2C).m614, 0x0053FF60).staysPut()) {
        copy(&there(place, 0x00340A48), &there(lastPlace, 0x00340A44));
        vec3_add(place, place, m4D8);
        if (!isZero3(m4D8))
            gStepParts.balls(*this, 0, 1);
        ground = groundBefore;
        return;
    }

    // Is it a place to keep?
    if (!stands() || ((ground.flags & 2) && !(ground.flags & 4)))
        return;
    if (albw_f32_bits((&there(place, 0x00340B50))[1]) >= kLowest || m16E || m1E0)
        return;
    StateMachine& machine = there(there(player, 0x00340B74).m614, 0x0053FC7C);
    if (machine.keepsNoPlace() || machine.mBC[0xD0 - 0xBC] == 0 || touchedActors.count == 0)
        return;
    if (isZero(there(speed, 0x00340BAC)) && isZero(speed[2]) && isZero3(m4D8))
        return;
    const Room& room = there(Object00709DF8::sInstance, 0x00340C00).room;
    const bool floats = room.kind == 10 && room.number == 2 && Object0070C8E0::roomNumber(Object0070C8E0::sInstance) == 0;
    if (!onlyGround(floats))
        return;

    copy(good.m0C, good.at);
    float back[3] = {0.0f, 0.0f, 0.0f};
    if (!(isZero(m4D8[0]) && isZero(m4D8[2]) && albw_fcmp_gt(m4D8[1], 0.0f))) {   // carried straight up there is no edge
        // Eight lines down round him: the ways with no floor at his height, and how often it changes on the way round
        const uint32_t layers = floats ? 0xF : 1;
        float open[3] = {0.0f, 0.0f, 0.0f};
        int32_t openWays = 0, changes = 0;
        bool first = false, last = false;
        for (uint32_t i = 0; i < 8; ++i) {
            float way[3];
            way_along(way, i << 29, 1.0f);
            way[1] = 0.0f;
            const float at[3] = {albw_vfp_mla(place[0], way[0], 0.4f), place[1], albw_vfp_mla(place[2], way[2], 0.4f)};
            const bool isOpen = floorApart(at, layers) > kStepUpBits;
            if (isOpen) {
                vec3_add(open, open, way);
                ++openWays;
            }
            if (i == 0)
                first = isOpen;
            else if (last != isOpen)
                ++changes;
            last = isOpen;
        }
        if (first != last)
            ++changes;
        if (openWays != 0) {   // away from the edge, further the more of it there is; and a floor there
            vec3_normalize(open);
            for (int i = 0; i < 3; ++i)
                back[i] = -open[i];
            vec3_scale(back, back, float(openWays > 5 ? 5 : openWays) * 0.15f);
            float at[3];
            vec3_add(at, place, back);
            if (floorApart(at, layers) > kStepUpBits)
                return;
        }
        if (openWays == 8 || changes >= 3)   // on a point, or a bridge
            return;
        if (!isZero3(back)) {   // no wall between
            float to[3];
            vec3_add(to, place, back);
                    LineQuery line;
            line.listener = &ask3418B8;
            line.mask = 0xFF;
            line.to = to;
            line.from = place;
            line.gathered = 1;
            if (gStepParts.line(line, 0xF))
                return;
        }
    }
    float at[3];
    vec3_add(at, place, back);
    keepPlace(at, false, false);
}

// 0x003418E0
bool PlayerPart604::ballMeets(const float at[3], bool gathered) {
    const Room& room = there(Object00709DF8::sInstance, 0x00341964).room;
    float high = 2.0f;
    if (room.kind == 0x14 && Object0070C8E0::roomNumber(Object0070C8E0::sInstance) == 0xD)
        high = 3.5f;
    if (room.kind == 9)
        high = 1.8f;
    const float to[3] = {at[0], at[1] + 0.1f, at[2]};
    const float from[3] = {to[0], to[1] + high, to[2]};
    LineQuery ball;
    ball.listener = &ask3417D0;
    ball.number = number;
    ball.mask = 0x5BF;
    ball.to = to;
    ball.from = from;
    ball.gathered = gathered;
    ball.m2C = ball.m30[1] = 0.4f;
    return gStepParts.ball(ball, 2.0f, 4.0f);
}

// 0x00341A34
bool PlayerPart604::keepPlace(const float at[3], bool all, bool anywhere) {
    if (!anywhere && ballMeets(at, true))
        return false;
    copy(good.at, at);
    good.room = there(Object00709DF8::sInstance, 0x00341A84).room;
    good.m24 = (ground.m04 & 0x80) && ground.kind == 0xC;   // deep water
    if (all) {
        for (Place& kept : older) {
            kept = good;
            copy(kept.m0C, good.at);
        }
        return true;
    }
    const auto apart = [this](const Place& from) {
        const float x = good.at[0] - from.at[0], z = good.at[2] - from.at[2];
        return int32_t(albw_f32_bits(albw_f32_canon(__builtin_sqrtf(albw_vfp_mla(x * x, z, z))))) > kApartBits;
    };
    if (!apart(older[0]) || !apart(older[1]))
        return true;
    for (int i = 3; i > 0; --i)
        older[i] = older[i - 1];
    older[0] = good;
    return true;
}

}  // namespace player
}  // namespace albw
