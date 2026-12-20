// Kind 0 of Link's state actions (action_wait.h; docs/link.md, "Kind 0: standing, walking and jumping").
#include "game/player/action_wait.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "game/common/float_leaves.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/engine/mtx_math.h"
#include "game/player/player_parts.h"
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

bool isRoom7Or25() {   // [0x00709DF8]'s +0x18 is 7 or 0x25
    const int8_t kind = Object00709DF8::sInstance->room.kind;
    return kind == 7 || kind == 0x25;
}

// What a jump's height above where it started makes of the model's +0xFC (Jump and KokkoJump): at least 1.0,
// compared as a signed word.
float jumpScale(const WaitAction& a) {
    const float s = 1.0f + 0.75f * ((a.position[1] - a.m88) - 0.0f) / 5.0f;
    return albw_f32_bits_s(s) < 0x3F800000 ? 1.0f : s;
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
        jumpSound(host, host.object711F50());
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
    StateMachineHost& host = machine->host;
    const bool ok = flag == 0 && host.call52E8A0(player) == 0;
    const uint32_t s = uint32_t(int32_t(state));
    if ((s == 0 || s == 1 || s == 9 || s == 10) && ok && !(machine->current == 4 || machine->current == 5)) {
        if (machine->m7C != 0 && host.input(0x0054C9F0, m48) != 0) {
            const bool a = host.input(0x0054D108, m48) != 0 && player->m6B1 <= -1;
            const bool b = host.input(0x0054D11C, m48) != 0 && player->m6A5 <= -1;
            if (!a && !b)
                host.call587F74(host.object711F50(), sead::SafeString("SE_S_NG"), 0);
            return;
        }
        if (items())
            return;
    }

    if (host.call2D55E8(this) != 0)
        return;
    if (*m44 != 0)
        m58 = m5C;
    switch (s) {
    case 0: {   // Wait
        m80 = *angle;
        host.call2D5AB0(this);
        // An eighth of a turn: 2^28 (0x4D800000) made an integer at run time by 0x00114608.
        const uint32_t eighth = 0x10000000u;
        chase_integer(reinterpret_cast<uint8_t*>(angle), int32_t(((m5C + eighth) >> 29) << 29), 0.5f);
        if (host.call1DCD60(player, &m80, 0.8f) != 0)
            requestJump();
        else if (host.call2D5A38(this) == 0 && albw_fcmp_gt(m48->m24, 0.0f) && machine->mBC[0xCF - 0xBC] == 0)
            requestState(*this, 1);
        break;
    }
    case 1:     // Move
        m80 = *angle;
        host.call2D5AB0(this);
        if (albw_fcmp_gt(m48->m24, 0.0f)) {
            if (host.call1DCD60(player, &m80, 0.8f) != 0) {
                requestJump();
                break;
            }
            if (host.call2D5A38(this) != 0)
                break;
            const float speed = steer(*this, 1.0f);
            int32_t walk = 1;
            if (machine->mBC[0xC5 - 0xBC] == 0 &&
                (model->m3C.m16 != 0x13 || host.call53EDBC(&model->m3C) != 0) && model->m3C.m14 != 0x13)
                walk = 0;
            host.call2D5350(this, walk, 7, speed);
            break;
        }
        if (host.call1DCD60(player, &m80, 0.8f) != 0) {
            requestJump();
            break;
        }
        if (host.call2D5A38(this) != 0)
            break;
        if ((m50->m328 & 2) != 0 && m50->m33C == 9) {
            const float length = std::sqrt(albw_vfp_mla(albw_vfp_mla(m34[0] * m34[0], m34[1], m34[1]), m34[2], m34[2]));
            if (albw_f32_bits_s(length) >= 0x3D8F5C29) {   // 0.07, as a signed word
                requestState(*this, 0xA);
                break;
            }
        }
        requestState(*this, 0);
        break;
    case 2:     // Jump
        chase_integer(reinterpret_cast<uint8_t*>(angle), int32_t(m80), 0.1f);
        if (*m44 == 0)
            model->mFC = jumpScale(*this);
        if (host.call552FC0(m50) != 0 && machine->frames > 0xF) {
            m50->m52B = 0;
            requestState(*this, 7);
        }
        break;
    case 3: {   // KokkoJump
        if ((host.inputWord(m48->input) & 1) != 0) {
            host.call4EB418(host.object711F50(), 0, 1);
            const float none[3] = {0.0f, 0.0f, 0.0f};
            host.call1DC3C4(player, none, 0);
            requestState(*this, 7);
            m50->m52B = 0;
            break;
        }
        const uint32_t way = host.call54C998(m48, *angle);
        chase_integer(reinterpret_cast<uint8_t*>(angle), int32_t(way), 0.5f);
        const float k = m48->m24 * 0.0005f;
        float x, z;
        angle_table_pair(host.sinCos(), &x, &z, way);
        m50->m528 = 1;
        m50->m510[0] = albw_vfp_mla(k * x, x, 0.002f);
        m50->m510[1] = 0.0f;
        m50->m510[2] = albw_vfp_mla(k * z, z, 0.002f);
        model->mFC = jumpScale(*this);
        const float y = m34[1];
        // The frame count only matters when y is below 0, where the second test is true anyway.
        if ((albw_fcmp_gt(0.0f, y) && machine->frames <= 0x3C) || albw_fcmp_lo(y, 0.0f))
            m34[1] = y + 0.024f;
        if (host.call552FC0(m50) != 0) {
            m50->m52B = 0;
            requestState(*this, 7);
        }
        break;
    }
    case 4:     // HammerJump
    case 5:     // HammerJumpBig
        chase_integer(reinterpret_cast<uint8_t*>(angle), int32_t(m58), 0.1f);
        m5C = *angle;
        if (host.call552FC0(m50) != 0 && machine->frames > 5)
            requestState(*this, machine->current == 5 ? 6 : 7);
        break;
    case 6:     // HammerJumpBigLanding
        host.call2D5AB0(this);
        if (albw_f32_bits(m34[1]) > 0xBE800000u)   // -0.25, as an unsigned word
            m71 = 1;
        if (host.call552FC0(m50) == 0) {
            model->mC8 = 1;
            break;
        }
        if (albw_f32_bits_s(host.call53EE30(&model->m5C)) < 0x40400000) {   // 3.0, as a signed word
            if (m70 == 0)
                host.call4EB5E8(host.object711F50());
        } else if (albw_fcmp_gt(m48->m24, 0.0f)) {
            requestState(*this, 1);
        } else if (host.call53EDBC(&model->m5C) != 0) {
            requestState(*this, 0);
        }
        if (host.call552FC0(m50) != 0)
            m70 = 1;
        break;
    case 7:     // Landing
        host.call2D5AB0(this);
        if (albw_f32_bits(m34[1]) > 0xBE800000u)
            m71 = 1;
        if (host.call552FC0(m50) == 0) {
            model->mC8 = 1;
            host.object70BB18()->mFAA = 1;
            break;
        }
        if (m70 == 0) {
            host.call4EB5E8(host.object711F50());
            if (player->m344 != 0)
                host.call4A1B9C(player->m344, "Land");
        }
        if (albw_f32_bits_s(host.call53EE30(&model->m5C)) >= 0x40400000) {
            if (albw_fcmp_gt(m48->m24, 0.0f))
                requestState(*this, 1);
            else if (host.call53EDBC(&model->m5C) != 0)
                requestState(*this, 0);
        }
        m70 = 1;
        break;
    case 8:     // Flutter
        if (host.call552FC0(m50) != 0) {
            requestState(*this, 0);
            host.call4EB5E8(host.object711F50());
            host.call2DF0B0(host.object711F50(), sead::SafeString("SE_PL_FALL"), 0);
            host.call2DF0B0(host.object711F50(), sead::SafeString("SE_PL_FALL_UNDER"), 0);
            break;
        }
        if (machine->frames < 5) {
            m34[1] = 0.0f;
            m88 = position[1];
        }
        if (machine->frames == 5)
            m34[1] = 0.4f;
        if (albw_fcmp_gt(m88, position[1] + 0.25f)) {
            host.call4EA104(host.object711F50(), sead::SafeString("SE_PL_FALL_UNDER"), 0);
            requestState(*this, 0);
        }
        if (machine->frames == 1) {
            host.playAnim(&model->m3C, 0x42, 1, true, 6);
            host.call4EA104(host.object711F50(), sead::SafeString("SE_PL_FALL"), 0);
        }
        // 0x3F333334: one above 0.7's nearest float.
        model->mFC = 1.0f + albw_f32_from_bits(0x3F333334u) * ((position[1] - m88) - 0.0f) / 5.0f;
        host.call28D7A4(&model->m3C, 1.0f);
        host.call28D7A4(&model->m5C, 6.0f);
        m34[0] = m34[0] * 0.9f;
        m34[2] = m34[2] * 0.9f;
        break;
    case 9:     // DashStagger
        steer(*this, 0.8f);
        if (host.call53EDBC(&model->m3C) != 0)
            requestState(*this, albw_fcmp_gt(m48->m24, 0.0f) ? 1 : 0);
        break;
    case 10:    // IceStagger
        if (albw_fcmp_gt(m48->m24, 0.0f)) {
            requestState(*this, 1);
        } else if ((m50->m328 & 2) == 0 || m50->m33C != 9) {
            requestState(*this, 0);
        } else if (host.call53EDBC(&model->m3C) == 0) {
            host.call4E9BEC(host.object711F50(), sead::SafeString("SE_PL_SLIDE"), 0);
        } else {
            requestState(*this, albw_fcmp_gt(m48->m24, 0.0f) ? 1 : 0);
        }
        break;
    default:
        break;
    }

    if (ok && host.call552FC0(m50) != 0) {   // 0x003408A4 on the Player's +0x604
        m50->m4F8 = host.call54C998(m48, *angle);
        m50->m4F4 = m48->m24;
    }
}

// 0x0034934C to 0x0034A4E8, the frame's items and buttons: true when the frame ends here.
bool WaitAction::items() {
    StateMachineHost& host = machine->host;
    void* const m5F8 = player->m5F8;
    PlayerItem* const it0 = host.item(player, 0);
    PlayerItem* const it2 = host.item(player, 2);
    PlayerItem* const it8 = host.item(player, 8);
    PlayerItem* const it7 = host.item(player, 7);
    PlayerItem* const it9 = host.item(player, 9);
    PlayerItem* const it3 = host.item(player, 3);
    PlayerItem* const it4 = host.item(player, 4);
    PlayerItem* const it6 = host.item(player, 6);
    PlayerItem* const it10 = host.item(player, 10);
    PlayerItem* const it11 = host.item(player, 11);
    PlayerItem* const it12 = host.item(player, 12);
    PlayerItem* const it13 = host.item(player, 13);
    PlayerItem* const it14 = host.item(player, 14);
    PlayerItem* const it16 = host.item(player, 16);
    PlayerItem* const it17 = host.item(player, 17);
    PlayerItem* const it5 = host.item(player, 5);
    PlayerItem* bottle[5];
    bool bottleNG[5];
    for (int i = 0; i < 5; ++i) {
        bottle[i] = host.item(player, 0x12 + i);
        bottleNG[i] = false;
    }
    // Set, the item's button plays the "no" sound (SE_S_NG) instead of using it.
    bool ng2 = false, ng8 = false, ng7 = false, ng9 = false, ng3 = false, ng4 = false, ng5 = false, ng11 = false,
         ng6 = false, ng10 = false, ng16 = false;

    if (*m44 == 0) {
        // The Player's +0x5B0 (a float) is read again for each item and compared with 1.0 as a word.
        auto full = [this] { return player->m5B0 == 0x3F800000u; };
        // An item that needs 0x00552FC0 and a check of the Player's +0x5F8: usable, or "no".
        auto check = [&](PlayerItem* it, uint32_t function, bool& ng) {
            if (it && host.call552FC0(m50) != 0 && full()) {
                if (host.itemCheck(function, m5F8) != 0)
                    it->m7 = 1;
                else
                    ng = true;
            }
        };
        auto checkAlways = [&](PlayerItem* it, uint32_t function, bool& ng) {
            if (it && full()) {
                if (host.itemCheck(function, m5F8) != 0)
                    it->m7 = 1;
                else
                    ng = true;
            }
        };
        if (it0 && full())
            it0->m7 = 1;
        check(it2, 0x005462AC, ng2);
        check(it8, 0x0054634C, ng8);
        check(it7, 0x005463AC, ng7);
        check(it9, 0x0054638C, ng9);
        if (it3 && host.call552FC0(m50) != 0 && full()) {
            if (host.itemCheck(0x005463EC, m5F8) != 0 && host.call1DD3A0(player) == 0)
                it3->m7 = 1;
            else
                ng3 = true;
        }
        checkAlways(it4, 0x0054630C, ng4);
        if (it5) {   // the other way round: "no" when +0x5B0 is 1.0
            if (full())
                ng5 = true;
            else if (host.itemCheck(0x0054640C, m5F8) != 0)
                it5->m7 = 1;
            else
                ng5 = true;
        }
        checkAlways(it11, 0x005463CC, ng11);
        checkAlways(it6, 0x005462CC, ng6);
        checkAlways(it10, 0x0054632C, ng10);
        if (it12 && full())
            it12->m7 = 1;
        if (it13 && full())
            it13->m7 = 1;
        for (int i = 0; i < 5; ++i) {
            if (!bottle[i] || !full())
                continue;
            const int32_t k = host.call537C14(player, 0x12 + i);   // what the bottle holds
            if (k == 0 || k == 0xE) {
                bottleNG[i] = true;
                continue;
            }
            bool gated;
            if (isRoom7Or25()) {
                if (k == 0xB) {
                    bottleNG[i] = true;
                    continue;
                }
                gated = k == 0xD;
            } else {
                gated = k == 0xB || k == 0xD;
            }
            if (gated && host.call552FC0(m50) == 0)
                bottleNG[i] = true;
            else
                bottle[i]->m7 = 1;
        }
        if (it14 && full())
            it14->m7 = 1;
        if (it16 && full()) {
            if (host.call52E2B8(player) != 0)
                it16->m7 = 1;
            else
                ng16 = true;
        }
        if (it17 && full())
            it17->m7 = 1;
    }

    // 0x00348558, a stand-in until it is ported.
    if (!g_standInLog)
        notPorted(0x00348558);
    if (g_standInLog->helper(0x00348558) != 0)
        return true;

    auto no = [&host] { host.call587F74(host.object711F50(), sead::SafeString("SE_S_NG"), 0); };
    auto noAndTell = [&host, &no] {
        no();
        host.call519D38(host.object7142C8());
    };
    auto usable = [](const PlayerItem* it) { return it && it->m7 != 0; };

    if (host.input(0x0054C984, m48) != 0 && player->m5B0 == 0x3F800000u &&   // read through +0x40 (+0x5AC, +4)
        player->m4B4 != 0 && machine->m7C == 0) {
        if (*m44 != 0)
            no();
        else if (requestState(*this, 0x44))
            return true;
    }
    if (usable(it0)) {
        uint32_t way = *angle;
        const uint32_t to = host.call5466E8(this, &way, *angle);
        if (to != 0) {
            if (RequestParams* p = requestState(*this, to)) {
                machine->mBC[0xC9 - 0xBC] = 0;
                p->put32(0x00, way);
                return true;
            }
        }
    }
    if (host.input(0x0054CA0C, m48) != 0 && player->m438 != 0) {
        if (*m44 != 0)
            return host.call587F74(host.object711F50(), sead::SafeString("SE_S_NG"), 0) != 0;
    } else if (host.input(0x0054C9CC, m48) != 0 && host.call53F5E0(machine) != 3 &&
               (host.call54000C(machine) != 0 || host.call53F958(machine) != 0) && host.call552FC0(m50) != 0) {
        machine->mBC[0xC9 - 0xBC] = 0;
        host.call2919DC(machine);
        requestState(*this, 0x31);
        return true;
    }

    // The item buttons, in this order: each asks for its item's state, or plays "no".
    if (host.input(0x0054CD04, m48) != 0) {
        if (ng2)
            no();
        else if (usable(it2) && requestState(*this, 0xA4))
            return true;
    }
    if (host.input(0x0054CD30, m48) != 0) {
        if (ng8)
            noAndTell();
        else if (usable(it8)) {
            requestState(*this, 0x33);
            return true;
        }
    }
    if (host.input(0x0054CC78, m48) != 0) {
        if (ng7) {
            noAndTell();
        } else if (usable(it7)) {
            // The actor at the Player's +0x624, if it is of the type at 0x00725B28 (its vtable +0x00), would ask for
            // 0x55 (SandRodDestroy); the test is of a constant 0 (0x00349D38), so it is never asked for.
            FoundActor* actor = host.actorById(player->m624);
            if (actor && !host.isActorType725B28(actor))
                actor = nullptr;
            constexpr bool kSandRodDestroy = false;
            if (actor && kSandRodDestroy) {
                requestState(*this, 0x55);
                return true;
            }
            requestState(*this, 0x53);
            return true;
        }
    }
    if (host.input(0x0054CC00, m48) != 0) {
        if (ng9)
            noAndTell();
        else if (usable(it9)) {
            requestState(*this, 0x56);
            return true;
        }
    }
    if (host.input(0x0054CE94, m48) != 0) {
        if (ng3)
            noAndTell();
        else if (usable(it3)) {
            requestState(*this, 0x4B);
            return true;
        }
    }
    if (host.input(0x0054CA88, m48) != 0) {
        if (ng4)
            no();
        else if (usable(it4)) {
            requestState(*this, 0x35);
            return true;
        }
    }
    if (host.input(0x0054CF70, m48) != 0) {
        if (ng5)
            no();
        else if (usable(it5)) {
            requestState(*this, 0xAB);
            return true;
        }
    }
    if (host.input(0x0054CB88, m48) != 0) {
        if (ng6)
            noAndTell();
        else if (usable(it6)) {
            requestState(*this, 0x37);
            return true;
        }
    }
    if (host.input(0x0054CCA4, m48) != 0) {
        if (ng10)
            noAndTell();
        else if (usable(it10)) {
            requestState(*this, 0x3B);
            return true;
        }
    }
    if (host.input(0x0054CE38, m48) != 0) {
        if (ng11)
            noAndTell();
        else if (usable(it11)) {
            requestState(*this, 0x4C);
            return true;
        }
    }
    if (host.input(0x0054CFC8, m48) != 0 && usable(it12)) {
        requestState(*this, 0x9C);
        return true;
    }
    if (host.input(0x0054CF9C, m48) != 0 && usable(it13)) {
        requestState(*this, 0x9D);
        return true;
    }
    if (host.input(0x0054D020, m48) != 0) {
        if (int8_t(machine->mBC[0xC0 - 0xBC]) != 0) {
            if (player->m5B0 == 0x3F800000u) {
                machine->mBC[0xC0 - 0xBC] = 0;
                host.call4EA104(host.object711F50(), sead::SafeString("SE_PL_Glasses_OFF"), 0);
            }
        } else if (usable(it14)) {
            requestState(*this, 0xA5);
            return true;
        }
    }
    for (int i = 0; i < 5; ++i) {
        if (host.call54CCD0(m48, i) == 0)
            continue;
        if (bottleNG[i]) {
            no();
            continue;
        }
        if (!usable(bottle[i]))
            continue;
        const uint32_t k = uint32_t(host.call537C14(player, 0x12 + i));
        uint32_t to;
        switch (k) {
        case 0:   // the one that, not asked, goes on to the next bottle
            if (RequestParams* p = requestState(*this, 0x9E)) {
                p->put32(0x00, uint32_t(i));
                return true;
            }
            continue;
        case 1: case 2: case 3: case 4: case 8: case 0xC:
            to = 0x9E;
            break;
        case 5:
            to = 0x9F;
            break;
        case 6: case 7:
            to = 0xA0;
            break;
        case 9: case 0xA:
            to = 0xA8;
            break;
        case 0xB: case 0xD:
            to = isRoom7Or25() ? 0x9E : 0xA9;
            break;
        default:  // 0xE and up
            continue;
        }
        if (RequestParams* p = requestState(*this, to))
            p->put32(0x00, uint32_t(i));
        return true;
    }
    if (host.input(0x0054CB5C, m48) != 0) {
        if (ng16)
            no();
        else if (usable(it16)) {
            requestState(*this, 0xA6);
            return true;
        }
    }
    if (host.input(0x0054CD5C, m48) != 0 && usable(it17)) {
        requestState(*this, 0xA7);
        return true;
    }
    return false;
}

// 0x00349190
void WaitAction::requestJump() {
    StateMachineHost& host = machine->host;
    if (player->m620 != 0) {
        if (FoundActor* actor = host.actorById(player->m620)) {
            const uint32_t kind = host.call588BE4(actor);
            if (kind == 0x71 || kind == 0x72) {   // the words at 0x00693224 and 0x00693228
                requestState(*this, 3);
                return;
            }
        }
    }
    requestState(*this, 2);
}

// 0x002D5ADC
float steer(StateAction& a, float scale) {
    StateMachineHost& host = a.machine->host;
    const bool notOne = a.player->m5B0 != 0x3F800000u;   // the Player's +0x5B0, a float, compared as a word
    const uint32_t way = host.call54C998(a.m48, *a.angle);
    a.m5C = way;
    if (notOne)
        *a.angle = way;
    else
        chase_integer(reinterpret_cast<uint8_t*>(a.angle), int32_t(way),
                      (a.m50->m328 & 2) != 0 && a.m50->m33C == 9 ? 0.09f : 0.25f);
    const float base = host.call2900EC(a.machine, notOne ? 1 : 0);
    float extra = 0.0f;
    if (albw_f32_bits_s(base) <= 0x3DBEAB36) {   // 0.0931, as a signed word
        a.m60 = 0.0f;
    } else {
        extra = a.m60 + 0.0004f;
        a.m60 = extra;
        if (albw_f32_bits_s(extra) > 0x3C978D50)   // 0.0185
            extra = albw_f32_from_bits(0x3C978D50u);
        a.m60 = extra;
    }
    const float speed = (extra + base) * scale;
    if (notOne) {
        if (albw_fcmp_gt(speed, 0.0f)) {
            const float side = a.m48->m28;
            if (albw_fcmp_gt(side, 0.0f)) {
                a.m40[0] = 0;
                a.m38[0] = speed;
            } else if (albw_fcmp_lo(side, 0.0f)) {
                a.m40[0] = 1;
                a.m38[0] = -speed;
            }
        }
    } else {
        float x, z;
        angle_table_pair(host.sinCos(), &x, &z, way);
        a.m38[0] = speed * x;
        a.m38[2] = speed * z;
    }
    return speed;
}

// 0x004EAA98
void jumpSound(StateMachineHost& host, SoundObject711F50* sound) {
    if (!sound->m58)
        return;
    if (sound->m58)
        host.call14E500(sound->m58, sead::SafeString("SE_PL_JUMP_COMMON"), 0);
    SoundArgs688F58 args;
    host.call688F58(&args, sead::SafeString("SE_PL_JUMP"));
    host.call4EBC10(sound, &args);
    if (sound->m58)
        host.call150A84(sound->m58, &args, 0);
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
