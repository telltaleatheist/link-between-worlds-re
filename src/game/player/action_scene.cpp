// Kind 20 of Link's state actions (action_scene.h; docs/link.md, "What a scene does with him").
#include "game/player/action_scene.h"

#include "crt/arm_arith.h"
#include "game/common/met_actors.h"
#include "game/common/object_0070bb18.h"
#include "game/common/stage_file.h"
#include "game/engine/vec_math.h"
#include "game/player/player_parts.h"
#include "game/player/state_machine.h"
#include "game/sead/heap.h"

namespace albw {
namespace player {

namespace {

constexpr uint32_t kHalfTurn = 0x80000000u;
constexpr float kInFront = 0.15f;   // how far before a warp he is put
constexpr float kNowhere[3] = {0.0f, 0.0f, 0.0f};

void copy(float out[3], const float from[3]) {
    for (int i = 0; i < 3; ++i)
        out[i] = from[i];
}

void stand(float speed[3]) { copy(speed, kNowhere); }

const albw::RailPoint* pointAt(const albw::Rail& rail, uint32_t i) { return rail.points.ptrs && uint32_t(rail.points.size()) > i ? rail.points.at(int32_t(i)) : nullptr; }

}  // namespace

// 0x0038F194
void SceneCover::covered() { notPorted(0x0038F194); }

// 0x002DA3A4
SceneAction::SceneAction(Player* player_, StateMachine* machine_)
    : StateAction(player_, machine_), mB4(*angle), cover(sead::Heap::address3dsOf(this) + 0xB8, machine_) {
    copy(m100, position);
    copy(m10C, position);
}

// 0x002DA4B8
SceneAction::~SceneAction() {
    if (machine->mBC[0xC8 - 0xBC] != 0)
        return;
    m50->m166 = 1;
    player->m6C6 = 0;
    model->m100 = 1.0f;
    if (uint16_t(machine->current) == 0x90)
        machine->host.call1DC844(player, 0);
}

// 0x002D8484
void SceneAction::frame(int16_t state, uint32_t flag) {
    if (!g_standInLog)
        notPorted(0x002D8484);
    g_standInLog->framed(0x002D8484, state, flag);
}

// 0x005469FC
float SceneAction::railLength(const albw::Rail& along) const {
    const albw::RailPoint* const begin = rail ? pointAt(*rail, 0) : nullptr;
    if (!begin)   // FIX (A): docs/fixes.md
        originalFaults(0x00546A48, "a rail with no points");
    float before[3], total = 0.0f, t = 0.05f;
    copy(before, begin->position);
    for (int i = 0; i < 20; ++i) {
        const albw::RailPoint* const first = pointAt(along, 0);
        const albw::RailPoint* const last = pointAt(along, uint32_t(along.points.size()) - 1);
        if (!first || !last)   // FIX (A): docs/fixes.md
            originalFaults(0x00115D70, "a rail with no points");
        const float left = 1.0f - t, t3 = t * 3.0f, tt = t * t;
        const float weights[4] = {left * left * left, t3 * left * left, t3 * t * left, tt * t};
        const float* const corners[4] = {first->position, first->handles[m74 != 0 ? 0 : 1], last->handles[m74 != 0 ? 1 : 0], last->position};
        float now[3], part[3];
        vec3_scale(now, corners[0], weights[0]);
        for (int k = 1; k < 4; ++k) {
            vec3_scale(part, corners[k], weights[k]);
            vec3_add(now, now, part);
        }
        t += 0.05f;
        const float x = now[0] - before[0], y = now[1] - before[1], z = now[2] - before[2];
        total += __builtin_sqrtf(albw_vfp_mla(albw_vfp_mla(x * x, y, y), z, z));
        copy(before, now);
    }
    return total;
}

void SceneAction::playBoth(int32_t motion, bool fade, int32_t frames) {
    machine->host.playAnim(&model->upper, motion, 1, fade, frames);
    machine->host.playAnim(&model->lower, motion, 1, fade, frames);
}

// 0x002D71E4: a motion a scene gives him, with what goes with some of them.
void SceneAction::enterOneAnm(const StateChange& change) {
    StateMachineHost& host = machine->host;
    const auto sound = [&](const char* name) { host.call4EA104(host.object711F50(), sead::SafeString(name), 0); };
    const auto putAway = [&] {
        if (change.params.get8(0x04) != 0)
            host.call2919DC(machine);
    };
    m58 = *angle;
    if (uint16_t(change.from) == 0x90)
        host.call1DC844(player, 0);
    const int32_t motion = int16_t(change.params.get32(0x00));
    switch (motion) {
    case 0x00:
        playBoth(motion, true, 0x19);
        mFD = 1;
        putAway();
        break;
    case 0x53:
        playBoth(motion, false, 6);
        mFD = 2;
        m50->m166 = 0;
        break;
    case 0x70:   // the Triforce held up
        playBoth(motion, true, 6);
        mFD = 1;
        host.call28C8EC(model, 1);
        sound("SE_PL_EVENT_TRIFORCE_UP");
        putAway();
        m58 = *angle + kHalfTurn;
        break;
    case 0x72: {
        const bool swims = (m50->ground.m04 & 0x80) != 0 && m50->ground.kind == 0xC;
        playBoth(swims ? 0x63 : motion, true, 0x18);
        mFD = swims;
        putAway();
        model->m100 = 0.0f;
        break;
    }
    case 0x73:   // the sword held up
        sound("SE_PL_EVENT_SWORD_UP");
        host.call28C8EC(model, 3);
        playBoth(motion, true, 6);
        mFD = 0;
        putAway();
        host.call1DC3C4(player, kNowhere, 1);
        break;
    case 0x74:
        playBoth(motion, false, 6);
        mFD = 0;
        if (*m44 != 0)
            host.playAnim(&model->upper, 0x59, 1, true, 6);
        break;
    case 0x89:   // the sword held up, the Triforce his
        playBoth(motion, true, 6);
        mFD = 1;
        host.call28C8EC(model, 3);
        sound("SE_PL_EVENT_SWORD_UP_AFTER_TRIFORCE");
        host.call297298(host.object711F50(), 0xF);
        putAway();
        for (const char* const effect : {"TriForceGet", "TriForceGetPose"})
            if (player->effects.m20)
                host.call4A1B9C(player->effects.m20, effect);
        break;
    case 0x8F:
    case 0x90:
    case 0xAF:
        playBoth(motion, true, 6);
        mFD = 1;
        putAway();
        break;
    case 0x9B:
        playBoth(motion, true, 6);
        mFD = 3;
        mFE = 0x9C;
        putAway();
        break;
    case 0xAA:
        playBoth(motion, true, 6);
        mFD = 0;
        break;
    case 0xAB:
        playBoth(motion, true, 6);
        mFD = 0;
        m50->m166 = 0;
        player->m6C6 = 1;
        break;
    default:
        break;
    }
}

// 0x002D7168
void SceneAction::enter(const StateChange& change) {
    StateMachineHost& host = machine->host;
    model->m100 = 1.0f;
    const auto lightUp = [&] {
        host.call1DE2B0(player, 1);
        host.call1DE330(player, 1);
    };
    switch (change.to) {
    case 0x7E:   // OneAnm
        enterOneAnm(change);
        break;
    case 0x7F: {   // RailWalk
        const uint32_t n = change.params.get8(0x02);
        const StageRails* const rails = host.call581B9C() ? &host.call582250() : nullptr;
        rail = rails && uint32_t(rails->size()) > n ? rails->at(int32_t(n)) : nullptr;
        m74 = change.params.get8(0x03);
        if (rail) {
            const albw::RailPoint* const first = pointAt(*rail, 0);
            if (!first)   // FIX (A): docs/fixes.md
                originalFaults(0x002D78A0, "a rail with no points");
            copy(m80, first->position);
            m8C = railLength(*rail);
        }
        m78 = 0;
        m7C = 0;
        break;
    }
    case 0x80:   // Pullup
        actor = change.params.get32(0x08);
        break;
    case 0x81:   // TakeAlong
        actor = change.params.get32(0x08);
        m76 = 0;
        break;
    case 0x82: {   // TakeAlongBandolero: he looks away from the bandit
        actor = change.params.get32(0x08);
        m76 = 0;
        if (const Actor00726A64* const bandit = asDeedActor(host, host.actorById(actor))) {
            float to[3];
            vec3_sub(to, bandit->m3D0, position);
            m58 = host.call68C690(to) + kHalfTurn;
        }
        break;
    }
    case 0x83: {   // WarpHoleOut
        m75 = 0;
        actor = change.params.get32(0x08);
        copy(m94, position);
        Actor* const hole = host.actorById(actor);
        if (hole && host.isActorType725B44(hole))
            copy(m94, static_cast<Actor006F64F4*>(hole)->m3D0);
        m94[2] += kInFront;
        stand(m34);
        mA0 = 0;
        lightUp();
        Actor* const told = host.actorById(actor);
        if (told && host.isActorType72688C(told))
            host.actorCall4C(static_cast<Actor0072688C*>(told));
        Actor* const other = host.actorById(actor);
        mF9 = other && host.isActorType725FB8(other);
        mFA = mF9 && static_cast<Actor00725FB8*>(other)->m478 == 1;
        mFC = 1;
        break;
    }
    case 0x84:   // WarpHoleIn
    case 0x88:   // WarpSagesIn
        position[2] += kInFront;
        host.call4EB178(host.object711F50());
        host.call1DE2B0(player, 1);
        break;
    case 0x85: {   // WarpFloorOut
        stand(m34);
        actor = change.params.get32(0x08);
        mA4 = host.call53EE20(&model->upper);
        mA0 = 0;
        lightUp();
        mF8 = int8_t(change.params.get8(0x05));
        if (mF8 != 0)
            cover.place = change.params.place;
        Actor* const floor = host.actorById(actor);
        if (floor && host.isActorType725E88(floor))
            host.call19C330(static_cast<Actor00725E88*>(floor));
        mFB = 1;
        break;
    }
    case 0x86: {   // WarpFloorIn
        mA0 = 0;
        player->m6BC = 1;
        *angle = mB4;
        float half[3];
        vec3_scale(half, mA8, 0.5f);
        vec3_sub(position, position, half);
        host.call4EB178(host.object711F50());
        break;
    }
    case 0x87:   // WarpSagesOut
        m75 = 0;
        actor = 0;
        position[2] += kInFront;
        stand(m34);
        mA0 = 0;
        lightUp();
        host.call587F74(host.object711F50(), sead::SafeString("SE_S_WARP_HOLE_SAGE_IN"), 0);
        break;
    case 0x89:   // BroomRide
        copy(m100, position);
        actor = change.params.get32(0x08);
        copy(m10C, position);
        host.call28C8EC(model, 0);
        stand(m34);
        break;
    case 0x8C: {   // BroomTransferIn: the lights go to 25 over him
        copy(m100, position);
        actor = change.params.get32(0x08);
        const Object70BB18* const lights = host.object70BB18();
        const float up[3] = {0.0f, 1.0f, 0.0f};   // [0x007A923C], sead's Vector3f::ey
        float over[3];
        vec3_scale(over, up, 25.0f);
        vec3_add(over, player->m3D0, over);
        for (int32_t i = 0; i < lights->m90; ++i) {
            const Object70BB18Entry* const entry = lights->m98[i];
            if (entry->m20)
                host.call3879AC(entry->m20, over);
            if (entry->m24)
                host.call3879AC(entry->m24, over);
        }
        if (void* const wayIn = machine->parts[4])
            host.call2FD11C(wayIn, 1);
        break;
    }
    case 0x8D:   // BroomLandA
        m77 = 0;
        break;
    case 0x8E:   // CrossResult
        m124 = int16_t(change.params.get32(0x00));
        playBoth(m124, true, 6);
        mFD = 0;
        if (m124 == 0x89) {
            host.call4EA104(host.object711F50(), sead::SafeString("SE_PL_EVENT_CROSS_SWORD_UP"), 0);
            host.call28C8EC(model, 3);
        } else if (m124 == 0x93 || m124 == 0x94) {
            host.call28C8EC(model, m124 == 0x93 ? 4 : 5);
            machine->m84 = 0xFF;   // 0x002904EC
        }
        break;
    case 0x8F:   // DemoWalkToTarget
        m12C = 0;
        for (int i = 0; i < 3; ++i)
            m94[i] = change.params.getF(0x10 + 4 * i);
        m58 = change.params.get32(0x1C);
        m128 = -1;
        break;
    case 0x90:   // DemoNoMainGame
        host.call1DC844(player, 1);
        break;
    default:   // BroomWait and BroomTransferOut go on as they were
        break;
    }
}

}  // namespace player
}  // namespace albw
