// Kind 0 of Link's state actions (action_wait.h; docs/link.md, "Kind 0: standing, walking and jumping").
#include "game/player/action_wait.h"

#include <cstring>

#include "crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/engine/mtx_math.h"
#include "game/player/state_machine.h"

namespace albw {
namespace player {

namespace {

// The way and the speed's sideways length as the enter handler writes them: the Player's +0x3DC gets the table's two
// values for `angle`, each times `length`, with `up` between them.
void setLeap(StateAction& a, uint32_t angle, float length, float up) {
    float x, z;
    angle_table_pair(a.machine->host.sinCos(), &x, &z, angle);
    a.m34[0] = x * length;
    a.m34[1] = up;
    a.m34[2] = z * length;
}

uint32_t wordOf(float f) {
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}

}  // namespace

// 0x005468EC
int32_t canLeap(StateAction& action, uint32_t* angle, float a, float b) {
    StateMachineHost& host = action.machine->host;
    Probe377220 probe;
    host.call377220(&probe, action.player->m2CC, 0.2f, 1, 1);
    return host.call5465D0(&action, &probe, angle, a, b);
}

// 0x0034AF60
WaitAction::WaitAction(Player* player_, StateMachine* machine_)
    : StateAction(player_, machine_), m80(*angle), m84(*angle) {}

// 0x0034AFB4
WaitAction::~WaitAction() {
    m50->m52B = 0;
}

// 0x00347FE8
void WaitAction::enter(const StateChange& change) {
    StateMachineHost& host = machine->host;
    switch (change.to) {
    case 0:   // Wait
        if (model->m3C.m14 == 0x4F || model->m3C.m14 == 0x50)
            host.call28C8EC(model, 4);
        return;
    case 2:   // Jump: asked for with nothing written (0x00349190, 0x002D6904)
    case 3: { // KokkoJump: asked for by 0x00349190 when 0x00588BE4 answers 0x71 or 0x72 for the actor at the Player's +0x620
        m88 = position[1];
        // An eighth of a turn: 2^28 (0x4D800000) made an integer at run time by 0x00114608.
        const uint32_t eighth = 0x10000000u;
        m80 = ((m80 + eighth) >> 29) << 29;
        int32_t reach = 3;
        const uint32_t octant = (m80 + eighth) >> 29;
        if (octant == 0 || octant == 1 || octant == 7) {
            canLeap(*this, &m80, 1.5f, 3.0f);
            if (canLeap(*this, &m80, 3.5f, 6.0f) != 0)
                reach = 6;
        } else if (octant == 4) {
            canLeap(*this, &m80, 1.25f, 3.0f);
            if (canLeap(*this, &m80, 1.75f, 6.0f) != 0)
                reach = 6;
            if (canLeap(*this, &m80, 3.0f, 9.0f) != 0)
                reach = 9;
        } else {
            canLeap(*this, &m80, 0.5f, 3.0f);
            if (canLeap(*this, &m80, 2.5f, 6.0f) != 0)
                reach = 6;
        }
        // +0x80 read again: 0x005465D0 is given it and may change it.
        const uint32_t now = (m80 + eighth) >> 29;
        float length = 0.12f, up = 0.4f;
        if (now == 0 || now == 1 || now == 7)
            length = 0.14f;
        else if (now == 4)
            length = 0.1f;
        if (reach == 6) {
            length = length * 1.2f;
            up = up * 1.2f;
        }
        ActorListEnds* ends = host.actorListEnds();
        if (host.call5841A8(0x11, ends->first) != ends->end) {   // 0x11: the word at 0x006930A4
            length = 0.08f;
            up = 0.3f;
        }
        setLeap(*this, m80, length, up);
        m50->m52B = 1;
        host.call4EAA98(host.object711F50());
        return;
    }
    case 4:   // HammerJump
    case 5: { // HammerJumpBig: both asked for by 0x00290784, which writes +0x00 (a byte, nonzero for 5) and +0x04
        m58 = change.params.get32(0x04);   // the action's +0x0C: the way
        if (change.to == 4) {
            setLeap(*this, m58, 0.05f, 0.6f);
            host.call4EA104(host.object711F50(), sead::SafeString("SE_PL_JUMP_S"), 0);
            return;
        }
        if (change.params.get8(0x00) != 0)   // +0x08
            setLeap(*this, m58, 0.1f, 0.9f);
        host.call28C8EC(model, 1);
        host.call4EA104(host.object711F50(), sead::SafeString("SE_PL_JUMP_L"), 0);
        return;
    }
    case 6:   // HammerJumpBigLanding
    case 7:   // Landing: 0x003A7A14 (kind 14's frame) writes +0x01 when it asks; the other askers write nothing
        m70 = 0;
        m71 = wordOf(m34[1]) > 0xBE800000u ? 1 : 0;   // -0.25, as an unsigned word
        if (change.to == 7 && change.params.get8(0x01) != 0) {   // the action's +0x09
            float at = host.call53EDAC(&model->m3C);
            host.call28D700(&model->m3C, at, 1.0f);
            at = host.call53EDAC(&model->m3C);
            host.call28D700(&model->m5C, at, 1.0f);
        }
        return;
    case 8:   // Flutter
    case 9:   // DashStagger
    case 10:  // IceStagger
        host.call28C8EC(model, 1);
        return;
    default:  // Move, and any state from 11 up
        return;
    }
}

// 0x00349214
void WaitAction::frame(int16_t state, uint32_t flag) {
    if (!g_standInLog)
        notPorted(0x00349214);
    g_standInLog->framed(0x00349214, state, flag);
}

// 0x0034914C
void WaitAction::slot18() {
    if (m74 == 0)
        return;
    machine->host.call29218C(machine, m78, m7C, 0, 0);
    m74 = 0;
    m78 = -1;
    m7C = 0;
}

}  // namespace player
}  // namespace albw
