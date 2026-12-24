// Link's own step (0x00342C24), decompiled by hand: his speed becomes a new place, slopes pull him down, what he stands on slows him, and
// a wall he could go into is looked for. docs/link.md, "His step, as ported".
#include "game/player/player_step.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/collision/ball.h"
#include "game/collision/collision_mgr.h"
#include "game/collision/gathered.h"
#include "game/collision/wall_shapes.h"
#include "game/common/follow_view.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/model_instance.h"
#include "game/player/flat_link.h"
#include "game/player/player_model.h"
#include "game/player/state_machine.h"
#include "game/sead/mathf.h"
#include "game/sound/ground_sound.h"

namespace albw {
namespace player {

namespace {

constexpr uint32_t kIntoWall = 0xFA;   // the save's flag: he can go into walls
constexpr float kLeast = 0.00099999993f;   // 0x3A83126E, one below the nearest to 0.001
constexpr float kNothing[3] = {0.0f, 0.0f, 0.0f};   // sead's Vector3f::zero (0x007A9260)

// FIX (A), here and at each originalFaults below: a read or a write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something Link's step works on is not there: used through null");
    return *object;
}

void copy(float to[3], const float from[3]) { std::memcpy(to, from, 3 * sizeof(float)); }

bool isZero(float v) { return albw_fcmp_eq(v, 0.0f); }
bool isZero3(const float v[3]) { return isZero(v[0]) && isZero(v[1]) && isZero(v[2]); }

float lengthLevel(float x, float z) { return __builtin_sqrtf(albw_vfp_mla(x * x, z, z)); }

// Held to 0 to 1; a NaN stays.
float share(float v) { return albw_fcmp_lo(v, 0.0f) ? 0.0f : albw_fcmp_gt(v, 1.0f) ? 1.0f : v; }

// The wall found is one of those whose kind is 0xF.
bool kindF(const PlayerContacts& found) { return (found.m3BAC & 0x7E0) == 0x1E0; }

void searchStandIn(PlayerContacts& found, WallSearch& search) {
    if (there(Object0070B728::sInstance, 0x00584BB0).flag(kIntoWall))
        notPorted(0x001EA96C);
    found.forget();
    found.m3BAE = 0;
    found.m3BB4.ptrNum = 0;
    // Where it would have looked: a box about him, its middle and half its longest side
    vec3_add(found.m30, search.at, search.m38);
    copy(found.m54, search.axes[1]);
    const float wide = (search.m50[0] + search.m50[1]) * search.m60;
    const float low[3] = {-wide, 0.0f, -wide}, high[3] = {wide, search.m4C, wide};
    float half[3];
    for (int32_t i = 0; i < 3; ++i) {
        found.m7C[i] = albw_f32_canon(low[i] + found.m30[i]);
        found.m88[i] = albw_f32_canon(high[i] + found.m30[i]);
        found.m94[i] = albw_f32_canon((found.m7C[i] + found.m88[i]) * 0.5f);
        half[i] = albw_f32_canon((found.m88[i] - found.m7C[i]) * 0.5f);
    }
    const float across = albw_fcmp_gt(half[0], half[1]) ? half[0] : half[1];
    found.mA0 = albw_fcmp_gt(across, half[2]) ? across : half[2];
}

}  // namespace

StepParts gStepParts = {
    [](const FacesQuestion& question) {
        BallQuery ball;
        ball.mask = question.kinds;
        ball.to = question.to;
        ball.from = question.from;
        ball.radius = question.m2C[0];
        std::copy(question.m2C + 1, question.m2C + 4, ball.offset);
        gatherAround(CollisionMgr::sInstance, ball, question.number, 0xFF);
    },
    [](const LineQuery& question, uint32_t layers) { return CollisionMgr::line(CollisionMgr::sInstance, question, layers); },
    [](PlayerPart604::Ground& ground, const LineAnswer& on, int32_t below) { ground.take(on, below != 0); },
    [](PlayerPart604& moves, int32_t tells, int32_t pushed) { moves.hold(tells != 0, pushed != 0); },
    [](const LineQuery& question, float least, float most) {
        LineQuery asked = question;   // how long the way is, is written into it
        return CollisionMgr::ball(CollisionMgr::sInstance, asked, 0xFF, least, most);
    },
    [](PlayerPart604& moves) { moves.ballsAndEdge(); },
    [](PlayerPart604& moves) { moves.roundCorner(); },
    [](uint8_t kind) { sound::groundSound(kind); },
    searchStandIn,
    [](PlayerPart604&) { notPorted(0x003408B4); },
    [](PlayerPart604&) { notPorted(0x00341C30); },
    [](const WallWay&, float*, const float*, const WallWay&) { notPorted(0x001E44C4); },
    [](FlatLink&, WallSearch&, int32_t, int32_t, float, uint16_t) { notPorted(0x002D3194); },
    [](FlatLink&) { notPorted(0x002D18BC); },
    [](PlayerContacts&, float*, int32_t, float) -> bool { notPorted(0x001E9098); },
};

// --- what the step asks his machine ---

// 0x0053F608
bool StateMachine::looksForWall() const {
    const Player& him = there(player, 0x0053F618);
    if (him.m6C5 || him.m6C7)
        return false;
    if (stateKind() == 0)
        return him.m5AC.flat() || there(m1C, 0x00552FC0).stands() || albw_fcmp_hs(him.m3DC[1], 0.0f);
    switch (current) {
    case 0x4E:
    case 0x51:
    case 0x61:
    case 0x62:
    case 0xAB:
    case 0xAC: return true;
    case 0x5F: return him.m5AC.flat();
    default: return false;
    }
}

// 0x0053F72C
bool StateMachine::slowsWhenLet() const { return uint16_t(current) == 0x43 || !there(m1C, 0x00552FC0).stands(); }

// 0x0053FB04
bool StateMachine::roundsCorners() const { return stateHas(0x8000, 0x0053FB10); }

// 0x00540084
bool StateMachine::heldToFloor() const {
    return current != 0x59 && current != 0x5D && !(current >= 0x63 && current <= 0x66) && current != 0x89;
}

// --- his speed and his place ---

// His speed toward the way his state asks for; free, only a little of it in the air, on ice and in deep water, with what pushes him.
void PlayerPart604::gainSpeed(int32_t how) {
    if (wall->flat()) {
        speed[0] = m60[0];
        speed[2] = m60[2];
        return;
    }
    const auto gain = [this](float ratio) { vec3_scale_add(speed, m60, ratio, speed); };   // 0x00115DAC
    const auto full = [this] { return albw_vfp_mla(m158[0], 1.0f - m158[0], 0.015625f); };
    if (how == 1)
        gain(full());
    if (how != 0)
        return;
    if (m52C || (stands() && !m52B && !onIce() && !inDeepWater()))
        gain(full());
    else if (inDeepWater())
        gain(0.015f);
    else if (onIce())
        gain(0.05f);
    vec3_add(speed, speed, m510);
    vec3_add(speed, speed, m51C);
    vec3_scale(speed, speed, m530);
}

// His place by his speed and by what carries him (+0x4D8).
void PlayerPart604::move() {
    m168 = m169 = m16A = 0;
    if (wall->flat())
        return;
    if (!isZero(speed[0]) || !isZero(speed[2]) || !isZero(m4D8[0]) || !isZero(m4D8[2])) {
        if (ground.flags & 1) {
            moveOnGround();
        } else {
            place[0] = albw_f32_canon(speed[0] + m4D8[0] + place[0]);
            place[2] = albw_f32_canon(speed[2] + m4D8[2] + place[2]);
        }
    }
    place[1] = albw_f32_canon(speed[1] + m4D8[1] + place[1]);
}

// Along the ground: it draws him down where it is steep, and he goes as far along it as he would on level ground, up it or down it.
void PlayerPart604::moveOnGround() {
    const float across[3] = {-ground.normal[2], 0.0f, ground.normal[0]};
    float sine, cosine;
    angle_table_pair(gameTables().sinCos, &sine, &cosine, slopeOf(ground.normal));   // 0x0055B350, 0x00115154
    float push[3] = {0.0f, 0.0f, 0.0f};
    float down[3];
    vec3_cross(down, across, ground.normal);
    down[1] = 0.0f;
    if (!isZero(down[0]) || !isZero(down[2])) {
        vec3_normalize(down);
        const bool steep = (ground.flags & 2) && !(ground.flags & 4);
        vec3_scale(down, down, (steep ? m158[1] : 1.0f) * 0.025f);
        vec3_scale(down, down, sine);
        vec3_scale(down, down, cosine);
        vec3_add(push, push, down);
    }
    vec3_scale_add(speed, push, albw_vfp_mla(m158[0], 1.0f - m158[0], 0.015625f), speed);

    const float turn = albw_vfp_mls(across[2] * speed[0], across[0], speed[2]);
    place[0] = albw_f32_canon(albw_vfp_mla(place[0], speed[0] + m4D8[0], cosine));
    place[2] = albw_f32_canon(albw_vfp_mla(place[2], speed[2] + m4D8[2], cosine));
    const float far = lengthLevel(speed[0], speed[2]) + lengthLevel(m4D8[0], m4D8[2]);
    if (albw_fcmp_lo(turn, 0.0f)) {
        place[1] = albw_f32_canon(albw_vfp_mla(place[1], far, sine));
        m169 = 1;
    } else {   // twice as far down: he stays on the ground
        place[1] = albw_f32_canon(albw_vfp_mls(place[1], far * sine, 2.0f));
        m16A = 1;
    }
}

void PlayerPart604::gatherFaces() {
    FacesQuestion question;
    question.number = number;
    question.to = place;
    question.from = lastPlace;
    gStepParts.gatherFaces(question);
}

// His state takes him along (on stairs, say): he stands on what he stood on, level, and is lifted to the floor when that is less than half
// a unit up.
void PlayerPart604::takenAlong(StateMachine& machine) {
    ground = groundBefore;
    ground.normal[0] = 0.0f;
    ground.normal[1] = 1.0f;
    ground.normal[2] = 0.0f;
    if (machine.heldToFloor()) {
        const float from[3] = {place[0], place[1] + 1.0f, place[2]};
        const float to[3] = {place[0], place[1] - 20.0f, place[2]};
        LineQuery question;
        question.listener = &ask3417D8;
        question.mask = 0xFF;
        question.gathered = 1;
        question.to = to;
        question.from = from;
        m1D4[1] = -FLT_MAX;
        const float floor = gStepParts.line(question, 0xF) ? m1D4[1] : -FLT_MAX;
        if (!albw_fcmp_hi(place[1], floor) && albw_fcmp_lt(floor, place[1] + 0.5f))
            place[1] = floor;
    }
    const auto onStairs = [&machine] { return machine.current >= 0x63 && machine.current <= 0x66; };
    if (wall->flat())
        gStepParts.flatMove(*this);
    else if (!onStairs())
        gStepParts.balls(*this, 1, 0);
    if (onStairs()) {   // level ground of the kind 5
        ground.clear();
        LineAnswer on;
        on.normal[1] = 1.0f;
        on.kind = 0xA2;
        gStepParts.stand(ground, on, 0);
    }
}

// --- the wall before him ---

void PlayerPart604::lookFlat(WallSearch& search, StateMachine& machine, int32_t side) {
    gStepParts.flatPlace(*this);
    PlayerContacts& found = there(contacts, 0x00343574);
    gStepParts.flatTurn(*wall, search.m38, found.m3B40, *wall);
    search.moves[0] = speed[0];
    search.moves[1] = speed[1];
    copy(search.axes[0], found.m3B4C);
    copy(search.axes[1], found.m3B58);
    copy(search.axes[2], found.m3B64);
    copy(search.at, found.m3B40);
    search.m9C = &found.m3BA4;
    search.mA0 = &found.m3BA8;
    search.m6C = 1.0f;
    search.m70 = m58;
    search.m94 = uint16_t(machine.current) == 0x5F;
    search.m95 = m52A;
    search.flat = 1;
    search.m90 = m30;
    const float along = speed[0];
    gStepParts.flatSize(there(m28, 0x002D3194), search, machine.current, side, albw_fcmp_le(along, 0.0f) ? -along : along, found.m3BAC);
    search.m58[0] = search.m58[1] = 0.7225f;
}

void PlayerPart604::lookFree(WallSearch& search, const float moved[3]) {
    there(m28, 0x002D2AD8).setBody(1);
    m54 = 0.0f;
    copy(search.at, place);
    const bool low = there(Object00709DF8::sInstance, 0x0034371C).room.kind == 0xE && (ground.m04 & 2) && ground.kind == 0xC;
    search.at[1] = (low ? -0.18f : 0.0f) + search.at[1];
    const float* const m = there(there(model, 0x0053ECEC).instance, 0x00343758).matrix80;   // 0x0053ECEC
    for (int32_t i = 0; i < 3; ++i)
        for (int32_t k = 0; k < 3; ++k)
            search.axes[i][k] = m[4 * k + i];
    float up[3];
    vec3_scale(up, search.axes[1], 0.05f);
    vec3_add(search.at, search.at, up);
    search.moved = moved;
    search.free = m16C;
    search.m90 = m30;
}

void PlayerPart604::wallFound(int32_t side) {
    PlayerContacts& found = *contacts;
    copy(wall->m18, found.m3B70);
    copy(wall->m24, found.m3B88);
    copy(wall->m30, found.m3B7C);
    copy(wall->m3C, found.m3B94);
    if (!wall->flat()) {
        m58 = share(found.m3B58[1]);
        copy(wall->m08, found.m3B64);
        if (kindF(found))
            found.m3BAE = 0;
        return;
    }
    wall->m00[3] = 0;
    float out[3];
    vec3_scale(out, found.m3B64, 0.01f);
    vec3_add(place, out, found.m3B40);
    *angle = sead::angleIdx(found.m3B4C[2], found.m3B4C[0]) + (side != 0 ? 0x80000000u : 0u);   // 0x004904CC
    copy(wall->m08, found.m3B64);
    wall->m14 = found.m3BA4;
    float ahead[3];
    const bool is = gStepParts.flatAhead(found, ahead, int8_t(m52E), (side != 0 ? -1.0f : 1.0f) * 3.0f);
    const float* const way = is ? ahead : found.m3B64;
    m5C = sead::angleIdx(way[2], way[0]);
    if (kindF(found))
        wall->m00[1] = 1;
    // Not while he stands still
    if (!albw_fcmp_ls(-1.1920929e-07f, speed[0]) || !albw_fcmp_ls(speed[0], 1.1920929e-07f))
        m58 = albw_f32_canon(albw_vfp_mla(m58, share(found.m3B58[1]) - m58, 0.1f));
}

void PlayerPart604::noWall() {
    if (!wall->flat())
        wall->m00[3] = 0;
    else if (++wall->m00[3] >= 3)
        player->askWall(true, 0);
    wall->m08[0] = 0.0f;   // sead's Vector3f::ez (0x007A9248)
    wall->m08[1] = 0.0f;
    wall->m08[2] = 1.0f;
}

void PlayerPart604::lookForWall(StateMachine& machine) {
    const int32_t side = int8_t(wall->m00[0]);
    if (!machine.looksForWall() || machine.stateKind() == 0xF) {
        there(contacts, 0x001FE4D4).forget();
        return;
    }
    float moved[3];
    vec3_sub(moved, place, lastPlace);
    WallSearch search;
    if (wall->flat())
        lookFlat(search, machine, side);
    else
        lookFree(search, moved);
    PlayerContacts& found = there(contacts, 0x00343864);
    gStepParts.search(found, search);
    if (found.m3BAE == 2 && !(isZero(search.moves[0]) && isZero(search.moves[1]))) {   // kept where he was: tried again without his way
        search.moves[0] = search.moves[1] = 0.0f;
        gStepParts.search(found, search);
    }
    wall->m00[1] = 0;
    wall->m00[2] = found.m3BAE != 0;
    if (found.m3BAE != 0)
        wallFound(side);
    else
        noWall();
    m52E = 0;
    m30 = 0;
    if (wall->flat())
        gStepParts.flatMade(there(m28, 0x002D18BC));
    WallMemory& memory = there(WallMemory::sInstance, 0x00343BC0);
    for (auto& things : memory.things)
        things.clear();
    memory.faceCount = 0;
    for (sead::OffsetList& list : contacts->lists08)
        list.clear();
}

// --- how fast he slows ---

// His speed brought to `down` straight down and nothing along the ground; once nothing asks him to go on and he hardly moves on his
// own, at once: all of it, or without what is straight down.
void PlayerPart604::slowTo(float down, bool all) {
    const bool steep = (ground.flags & 2) && !(ground.flags & 4);
    m158[0] = steep ? 0.0f : m4D0 * 0.5f;
    if (isZero3(m60) && albw_fcmp_lt(lengthLevel(speed[0] - m4D8[0], speed[2] - m4D8[2]), m158[0] * 0.0125f)) {
        speed[0] = 0.0f;
        if (all)
            speed[1] = 0.0f;
        speed[2] = 0.0f;
        return;
    }
    const float goal[3] = {0.0f, down, 0.0f};
    approach(speed, goal, m158[0], kLeast, FLT_MAX);   // 0x004D838C
}

void PlayerPart604::slowDown(int32_t how, StateMachine& machine) {
    const int16_t state = machine.current;
    const auto toward = [this](float down, float ratio, float least) {
        const float goal[3] = {0.0f, down, 0.0f};
        approach(speed, goal, ratio, least, FLT_MAX);
    };
    if (m52C) {
        if (uint16_t(state) == 0x45)
            slowTo(0.0f, true);
        else
            slowTo(speed[1], false);
    } else if (state == 0x4E || state == 4 || state == 5 || state == 0x3B) {
        ;
    } else if (inDeepWater()) {
        toward(0.0f, m500 * 0.02f, 0.0f);
    } else if (onIce()) {
        toward(0.0f, m4FC * (isZero3(m60) ? 0.02f : 0.05f), kLeast);
    } else if (state == 0x3D || !isZero3(m51C)) {
        toward(speed[1], 0.1f, kLeast);
    } else if (m4B9[0] && state == 7 && uint16_t(machine.previous) == 0x45) {
        speed[0] = 0.0f;
        speed[2] = 0.0f;
    } else if (how == 1 || (stands() && !m52B)) {
        slowTo(0.0f, true);
    }
    if (isZero3(m4D8) && machine.slowsWhenLet())
        approach(speed, kNothing, 0.015625f, kLeast, FLT_MAX);
    if (machine.roundsCorners() && stands())
        gStepParts.corner(*this);
}

// 0x00342C24
void PlayerPart604::step(int32_t how) {
    StateMachine& machine = there(there(player, 0x00342C50).m614, 0x00342C54);
    if (!wall->flat() && uint16_t(machine.current) != 0x67)
        wall->m14 = 0;
    if (m4D4)
        *angle += m4F0;
    if (player->m6C6)
        return;
    gainSpeed(how);
    move();
    forget();
    m16C = !wall->flat();
    if (m16C)
        gatherFaces();
    if (albw_f32_bits(place[1]) >= 0xC1A00000u) {   // 20 below, or lower
        m4B8 = 1;
        return;
    }
    if (how == 1) {
        takenAlong(machine);
    } else if (how == 0) {
        if (wall->flat())
            gStepParts.flatMove(*this);
        else
            gStepParts.ballsAndEdge(*this);
        player->effects.setGround(ground.kind);
    }
    lookForWall(machine);
    for (int32_t i = 0; i < touches.count; ++i) {
        touches.normals[i][1] = 0.0f;
        vec3_normalize(touches.normals[i]);
    }
    if ((how == 0 || how == 1) && !wall->flat())
        slowDown(how, machine);
    player->lightBy(ground.kind, ground.m01);
    player->splashIn(m534 != 0, m534);
    still();
    gStepParts.groundSound(ground.kind);
}

}  // namespace player
}  // namespace albw
