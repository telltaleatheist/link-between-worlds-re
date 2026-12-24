// Kind 0 of Link's state actions (action_wait.h; docs/link.md, "Kind 0: standing, walking and jumping").
#include "game/player/action_wait.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "game/common/float_leaves.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/player/hit_receiver.h"
#include "game/player/link_leap.h"
#include "game/player/player_parts.h"
#include "game/player/state_machine.h"
#include "game/sead/controller_mgr.h"

namespace albw {
namespace player {

namespace {

// What was pressed this frame on what his buttons are read from.
uint32_t pressed(const PlayerPart5FC& part) { return static_cast<const sead::ControllerBase*>(part.input)->padTrig; }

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
    LeapProbe probe;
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
        if (model->upper.m14 == 0x4F || model->upper.m14 == 0x50)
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
        Object00706E20* actors = host.actors();
        if (host.call5841A8(0x11, actors->begin) != actors->end) {   // 0x11: the word at 0x006930A4
            length = 0.08f;
            up = 0.3f;
        }
        setLeap(*this, m80, length, up);
        m50->m52B = 1;
        jumpSound(host, &soundThere(host, 0x004EAAA0));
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
            float at = host.call53EDAC(&model->upper);
            host.call28D700(&model->upper, at, 1.0f);
            at = host.call53EDAC(&model->upper);
            host.call28D700(&model->lower, at, 1.0f);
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
        if (machine->m7C != 0 && host.slotOrBit1Pressed(m48) != 0) {
            const bool a = host.slot2Pressed(m48) != 0 && player->m694[2].m05 <= -1;
            const bool b = host.slot1Pressed(m48) != 0 && player->m694[1].m05 <= -1;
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
        chase_integer(*angle, int32_t(((m5C + eighth) >> 29) << 29), 0.5f);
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
                (model->upper.number != 0x13 || host.call53EDBC(&model->upper) != 0) && model->upper.m14 != 0x13)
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
        if ((m50->ground.m04 & 2) != 0 && m50->ground.kind == 9) {
            const float length = std::sqrt(albw_vfp_mla(albw_vfp_mla(m34[0] * m34[0], m34[1], m34[1]), m34[2], m34[2]));
            if (albw_f32_bits_s(length) >= 0x3D8F5C29) {   // 0.07, as a signed word
                requestState(*this, 0xA);
                break;
            }
        }
        requestState(*this, 0);
        break;
    case 2:     // Jump
        chase_integer(*angle, int32_t(m80), 0.1f);
        if (*m44 == 0)
            model->mFC = jumpScale(*this);
        if (host.call552FC0(m50) != 0 && machine->frames > 0xF) {
            m50->m52B = 0;
            requestState(*this, 7);
        }
        break;
    case 3: {   // KokkoJump
        if ((pressed(*m48) & 1) != 0) {
            host.call4EB418(host.object711F50(), nullptr, 1);
            const float none[3] = {0.0f, 0.0f, 0.0f};
            host.call1DC3C4(player, none, 0);
            requestState(*this, 7);
            m50->m52B = 0;
            break;
        }
        const uint32_t way = host.call54C998(m48, *angle);
        chase_integer(*angle, int32_t(way), 0.5f);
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
        chase_integer(*angle, int32_t(m58), 0.1f);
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
        if (albw_f32_bits_s(host.call53EE30(&model->lower)) < 0x40400000) {   // 3.0, as a signed word
            if (m70 == 0)
                host.call4EB5E8(host.object711F50());
        } else if (albw_fcmp_gt(m48->m24, 0.0f)) {
            requestState(*this, 1);
        } else if (host.call53EDBC(&model->lower) != 0) {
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
            if (player->effects.m20)
                host.call4A1B9C(player->effects.m20, "Land");
        }
        if (albw_f32_bits_s(host.call53EE30(&model->lower)) >= 0x40400000) {
            if (albw_fcmp_gt(m48->m24, 0.0f))
                requestState(*this, 1);
            else if (host.call53EDBC(&model->lower) != 0)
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
            host.playAnim(&model->upper, 0x42, 1, true, 6);
            host.call4EA104(host.object711F50(), sead::SafeString("SE_PL_FALL"), 0);
        }
        // 0x3F333334: one above 0.7's nearest float.
        model->mFC = 1.0f + albw_f32_from_bits(0x3F333334u) * ((position[1] - m88) - 0.0f) / 5.0f;
        host.call28D7A4(&model->upper, 1.0f);
        host.call28D7A4(&model->lower, 6.0f);
        m34[0] = m34[0] * 0.9f;
        m34[2] = m34[2] * 0.9f;
        break;
    case 9:     // DashStagger
        steer(*this, 0.8f);
        if (host.call53EDBC(&model->upper) != 0)
            requestState(*this, albw_fcmp_gt(m48->m24, 0.0f) ? 1 : 0);
        break;
    case 10:    // IceStagger
        if (albw_fcmp_gt(m48->m24, 0.0f)) {
            requestState(*this, 1);
        } else if ((m50->ground.m04 & 2) == 0 || m50->ground.kind != 9) {
            requestState(*this, 0);
        } else if (host.call53EDBC(&model->upper) == 0) {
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
    PlayerPart5F8* const m5F8 = player->m5F8;
    ButtonSlot* const it0 = host.item(player, 0);
    ButtonSlot* const it2 = host.item(player, 2);
    ButtonSlot* const it8 = host.item(player, 8);
    ButtonSlot* const it7 = host.item(player, 7);
    ButtonSlot* const it9 = host.item(player, 9);
    ButtonSlot* const it3 = host.item(player, 3);
    ButtonSlot* const it4 = host.item(player, 4);
    ButtonSlot* const it6 = host.item(player, 6);
    ButtonSlot* const it10 = host.item(player, 10);
    ButtonSlot* const it11 = host.item(player, 11);
    ButtonSlot* const it12 = host.item(player, 12);
    ButtonSlot* const it13 = host.item(player, 13);
    ButtonSlot* const it14 = host.item(player, 14);
    ButtonSlot* const it16 = host.item(player, 16);
    ButtonSlot* const it17 = host.item(player, 17);
    ButtonSlot* const it5 = host.item(player, 5);
    ButtonSlot* bottle[5];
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
        auto full = [this] { return !player->m5AC.flat(); };
        // An item that needs 0x00552FC0 and a check of the Player's +0x5F8: usable, or "no".
        using ItemReady = int32_t (StateMachineHost::*)(PlayerPart5F8*);
        auto check = [&](ButtonSlot* it, ItemReady ready, bool& ng) {
            if (it && host.call552FC0(m50) != 0 && full()) {
                if ((host.*ready)(m5F8) != 0)
                    it->m07 = 1;
                else
                    ng = true;
            }
        };
        auto checkAlways = [&](ButtonSlot* it, ItemReady ready, bool& ng) {
            if (it && full()) {
                if ((host.*ready)(m5F8) != 0)
                    it->m07 = 1;
                else
                    ng = true;
            }
        };
        if (it0 && full())
            it0->m07 = 1;
        check(it2, &StateMachineHost::item2Ready, ng2);
        check(it8, &StateMachineHost::item8Ready, ng8);
        check(it7, &StateMachineHost::item7Ready, ng7);
        check(it9, &StateMachineHost::item9Ready, ng9);
        if (it3 && host.call552FC0(m50) != 0 && full()) {
            if (host.item3Ready(m5F8) != 0 && host.call1DD3A0(player) == 0)
                it3->m07 = 1;
            else
                ng3 = true;
        }
        checkAlways(it4, &StateMachineHost::item4Ready, ng4);
        if (it5) {   // the other way round: "no" when +0x5B0 is 1.0
            if (full())
                ng5 = true;
            else if (host.item5Ready(m5F8) != 0)
                it5->m07 = 1;
            else
                ng5 = true;
        }
        checkAlways(it11, &StateMachineHost::item11Ready, ng11);
        checkAlways(it6, &StateMachineHost::item6Ready, ng6);
        checkAlways(it10, &StateMachineHost::item10Ready, ng10);
        if (it12 && full())
            it12->m07 = 1;
        if (it13 && full())
            it13->m07 = 1;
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
                bottle[i]->m07 = 1;
        }
        if (it14 && full())
            it14->m07 = 1;
        if (it16 && full()) {
            if (host.call52E2B8(player) != 0)
                it16->m07 = 1;
            else
                ng16 = true;
        }
        if (it17 && full())
            it17->m07 = 1;
    }

    if (interact())
        return true;

    auto no = [&host] { host.call587F74(host.object711F50(), sead::SafeString("SE_S_NG"), 0); };
    auto noAndTell = [&host, &no] {
        no();
        host.call519D38(host.object7142C8());
    };
    auto usable = [](const ButtonSlot* it) { return it && it->m07 != 0; };

    if (host.dashPressed(m48) != 0 && !player->m5AC.flat() &&   // read through +0x40 (+0x5AC, +4)
        player->part40C.m28[0x20] != 0 && machine->m7C == 0) {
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
    if (host.item1OrBit14Pressed(m48) != 0 && player->part40C.m28[1] != 0) {
        if (*m44 != 0)
            return host.call587F74(host.object711F50(), sead::SafeString("SE_S_NG"), 0) != 0;
    } else if (host.shieldPressed(m48) != 0 && host.call53F5E0(machine) != 3 &&
               (host.call54000C(machine) != 0 || host.call53F958(machine) != 0) && host.call552FC0(m50) != 0) {
        machine->mBC[0xC9 - 0xBC] = 0;
        host.call2919DC(machine);
        requestState(*this, 0x31);
        return true;
    }

    // The item buttons, in this order: each asks for its item's state, or plays "no".
    if (host.item2Pressed(m48) != 0) {
        if (ng2)
            no();
        else if (usable(it2) && requestState(*this, 0xA4))
            return true;
    }
    if (host.item8Pressed(m48) != 0) {
        if (ng8)
            noAndTell();
        else if (usable(it8)) {
            requestState(*this, 0x33);
            return true;
        }
    }
    if (host.item7Pressed(m48) != 0) {
        if (ng7) {
            noAndTell();
        } else if (usable(it7)) {
            // The actor at the Player's +0x624, if it is of the type at 0x00725B28 (its vtable +0x00), would ask for
            // 0x55 (SandRodDestroy); the test is of a constant 0 (0x00349D38), so it is never asked for.
            Actor* actor = host.actorById(player->m624);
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
    if (host.item9Pressed(m48) != 0) {
        if (ng9)
            noAndTell();
        else if (usable(it9)) {
            requestState(*this, 0x56);
            return true;
        }
    }
    if (host.item3Pressed(m48) != 0) {
        if (ng3)
            noAndTell();
        else if (usable(it3)) {
            requestState(*this, 0x4B);
            return true;
        }
    }
    if (host.item4Pressed(m48) != 0) {
        if (ng4)
            no();
        else if (usable(it4)) {
            requestState(*this, 0x35);
            return true;
        }
    }
    if (host.item5Pressed(m48) != 0) {
        if (ng5)
            no();
        else if (usable(it5)) {
            requestState(*this, 0xAB);
            return true;
        }
    }
    if (host.item6Pressed(m48) != 0) {
        if (ng6)
            noAndTell();
        else if (usable(it6)) {
            requestState(*this, 0x37);
            return true;
        }
    }
    if (host.item10Pressed(m48) != 0) {
        if (ng10)
            noAndTell();
        else if (usable(it10)) {
            requestState(*this, 0x3B);
            return true;
        }
    }
    if (host.item11Pressed(m48) != 0) {
        if (ng11)
            noAndTell();
        else if (usable(it11)) {
            requestState(*this, 0x4C);
            return true;
        }
    }
    if (host.item12Pressed(m48) != 0 && usable(it12)) {
        requestState(*this, 0x9C);
        return true;
    }
    if (host.item13Pressed(m48) != 0 && usable(it13)) {
        requestState(*this, 0x9D);
        return true;
    }
    if (host.item14Pressed(m48) != 0) {
        if (int8_t(machine->mBC[0xC0 - 0xBC]) != 0) {
            if (!player->m5AC.flat()) {
                machine->mBC[0xC0 - 0xBC] = 0;
                host.call4EA104(host.object711F50(), sead::SafeString("SE_PL_Glasses_OFF"), 0);
            }
        } else if (usable(it14)) {
            requestState(*this, 0xA5);
            return true;
        }
    }
    for (int i = 0; i < 5; ++i) {
        if (host.bottlePressed(m48, i) == 0)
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
    if (host.item16Pressed(m48) != 0) {
        if (ng16)
            no();
        else if (usable(it16)) {
            requestState(*this, 0xA6);
            return true;
        }
    }
    if (host.item17Pressed(m48) != 0 && usable(it17)) {
        requestState(*this, 0xA7);
        return true;
    }
    return false;
}

// 0x00349190
void WaitAction::requestJump() {
    StateMachineHost& host = machine->host;
    if (player->m620 != 0) {
        if (Actor* actor = host.actorById(player->m620)) {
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
    const bool notOne = a.player->m5AC.flat();   // the Player's +0x5B0, a float, compared as a word
    const uint32_t way = host.call54C998(a.m48, *a.angle);
    a.m5C = way;
    if (notOne)
        *a.angle = way;
    else
        chase_integer(*a.angle, int32_t(way),
                      (a.m50->ground.m04 & 2) != 0 && a.m50->ground.kind == 9 ? 0.09f : 0.25f);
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
                a.m40->m00[0] = 0;
                a.m38[0] = speed;
            } else if (albw_fcmp_lo(side, 0.0f)) {
                a.m40->m00[0] = 1;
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
void jumpSound(StateMachineHost& host, sound::SoundSystem* sound) {
    if (!sound->player)
        return;
    if (sound->player)
        host.call14E500(sound->player, sead::SafeString("SE_PL_JUMP_COMMON"), 0);
    SoundArgs688F58 args;
    host.call688F58(&args, sead::SafeString("SE_PL_JUMP"));
    host.call4EBC10(sound, &args);
    if (sound->player)
        host.call150A84(sound->player, &args, 0);
}

namespace {

// The words at 0x00710E10 + 12 x kind + 8 (28 rows of 12 bytes, the rest of each row zero): what 0x00553720 needs
// for each of the action button's kinds (docs/link.md, "The action button").
constexpr uint32_t kActionFlags[28] = {0, 0, 0, 0, 0, 0, 0, 0x18, 0, 0x1};

// sead's Vector3f::ey (0x007A923C, between ex at 0x007A9230 and ez at 0x007A9248).
constexpr float kEy[3] = {0.0f, 1.0f, 0.0f};

}  // namespace

// 0x00553720
bool canAct(StateAction& a, uint32_t kind) {
    StateMachineHost& host = a.machine->host;
    if (kind == 0)
        return false;
    if (kind == 8)
        return host.call52E620(a.player, 0) != 0;
    if (kind == 9)
        return host.call52E83C(a.player) != 0;
    // FIX (A): a kind past the table reads the words after it on the 3DS; here it reads as 0 (docs/fixes.md).
    const uint32_t flags = kind < 28 ? kActionFlags[kind] : 0;
    const bool notFull = a.player->m5AC.flat();
    if (flags & 1) {
        if (!notFull)
            return false;
    } else if (!(flags & 2) && notFull) {
        return false;
    }
    const uint32_t notOne = uint32_t(host.call552FC0(a.m50)) ^ 1u;
    if (flags & 4) {
        if (notOne == 0)
            return false;
    } else if (!(flags & 8) && notOne != 0) {
        return false;
    }
    const bool carrying = *a.m44 != 0;
    if (flags & 0x10)
        return carrying;
    if (flags & 0x20)
        return true;
    return !carrying;
}

// 0x00361A20
bool findInFront(StateMachineHost& host, HitReceiver& r) {
    for (int32_t i = 0; i < r.m394; ++i) {
        HitNode* n = r.m39C[i];
        n->next = r.m3A0;
        r.m3A0 = n;
    }
    r.m394 = 0;
    CollisionQuery q;
    q.listener = &r.onAhead;
    q.number = r.target.number;
    q.shape = &r.ahead;
    host.call4A8F40(host.object709D28(), q, 0x2000);
    const int32_t found = r.m394;
    if (found > 1)
        host.sortHits(&r);
    return found > 0;
}

// 0x00362104
int32_t check362104(StateMachineHost& host, HitReceiver& r) {
    r.m5D2 = 0;
    CollisionQuery q;
    q.listener = &r.onAround;
    q.number = r.target.number;
    q.shape = &r.around;
    host.call4A8F40(host.object709D28(), q, 0x2000);
    return r.m5D2;
}

// 0x0054A588
bool check54A588(StateMachineHost& host, Actor00726954* actor) {
    if (actor->m4A9 == 0 && host.call588BF0(actor, 0) != 0)
        return true;
    if (actor->m4A9 != 1)
        return false;
    return host.call588BF0(actor, 0) == 0;
}

// 0x005462EC
bool aboveZero(const PlayerPart5F8* part) {
    return part->m10 > 0.0f;
}

// 0x004EBA20
void setSound7C(sound::SoundSystem& sound) {
    sound.m78[4] = 1;
}

// 0x00348558
bool WaitAction::interact() {
    StateMachineHost& host = machine->host;
    StateMachine& m = *machine;
    if (findInFront(host, *m54)) {
        m.m3C = 0;
        HitNode** it = m54->m39C;
        HitNode** const end = it + m54->m394;
        for (; it != end; ++it) {
            Actor00726A64* a = asDeedActor(host, host.actorById((*it)->id));
            if (!a)
                continue;
            m.m3C = int32_t((*it)->m8);
            const uint32_t kind = host.actorAction(a, &m.m28);
            m.m20 = uint8_t(kind);
            if (!canAct(*this, kind)) {
                m.m20 = 0;
                continue;
            }
            const uint8_t k = m.m20;
            // Kinds 1, 4, 5, 0xC and 0x14, and 0xB in room 0x10, need nothing between Link and the actor.
            const bool look = k == 0xB ? Object00709DF8::sInstance->room.kind == 0x10
                                       : k == 1 || k == 4 || k == 5 || k == 0xC || k == 0x14;
            if (look) {
                float half[3], from[3], ahead[3], to[3];
                vec3_scale(half, kEy, 0.5f);
                vec3_add(from, position, half);
                host.call4D80A4(ahead, *angle, 0.5f);
                ahead[1] = 0.0f;
                vec3_add(to, from, ahead);
                LineQuery q;
                q.mask = 0x38;
                q.to = to;
                q.from = from;
                if (host.call4A8030(host.object709D28(), &q, 3) != 0) {
                    m.m20 = 0;
                    continue;
                }
            }
            m.m24 = a->m2CC;
            break;
        }
    }

    if (m.m20 == 0) {
        if (canAct(*this, 7)) {
            m.m20 = 7;
        } else if (canAct(*this, 8)) {
            const int32_t ahead = check362104(host, *m54);
            float d[3];
            host.call4D80A4(d, *angle, 1.0f);
            d[1] = 0.0f;
            const float* v = player->m5F4->m3B64;
            float dot = v[0] * d[0];
            dot = dot + v[1] * 0.0f;
            dot = dot + v[2] * d[2];
            const uint32_t below = wordOf(dot) > 0xBF4CCCCDu ? 1u : 0u;   // -0.8, compared as a word
            if ((uint32_t(ahead) & ~(below & uint32_t(ahead))) == 0)
                m.m20 = 8;
        } else if (canAct(*this, 9)) {
            m.m20 = 9;
        }
    } else if (m.m20 == 0x17) {
        if (canAct(*this, 8))
            m.m20 = 8;
        else if (canAct(*this, 9))
            m.m20 = 9;
    }

    if ((pressed(*m48) & 1) == 0)
        return false;

    auto play = [&host](const char* name) {
        host.call587F74(host.object711F50(), sead::SafeString(name), 0);
    };
    auto grab = [&m](RequestParams* p) {   // the actor's number, +0x3C and +0x30 to +0x38, and a flag
        p->put32(0x00, m.m24);
        p->put32(0x04, uint32_t(m.m3C));
        p->put32(0x08, m.m30);
        p->put32(0x0C, m.m34);
        p->put32(0x10, m.m38);
        p->put8(0x14, 1);
    };
    auto ask = [this](uint32_t state) { return requestState(*this, state); };
    RequestParams* p = nullptr;
    switch (m.m20) {
    case 0:
        if (canAct(*this, 4) && (p = ask(0x6B)) != nullptr) {   // Grab, with nothing
            p->put32(0x00, 0);
            p->put8(0x14, 0);
            return true;
        }
        break;
    case 1:
    case 0x18:
        m74 = 1;
        m7C = m.m24;
        m78 = int32_t(m.m28);
        break;
    case 2: {   // a door
        Actor00726954* a = asSwingDoor(host, host.actorById(m.m24));
        if (a && check54A588(host, a)) {
            if ((p = ask(0x78)) == nullptr)   // OpenDoorSuccess
                break;
            host.call4EA104(host.object711F50(), sead::SafeString("SE_PL_OPEN_DOOR_NG_HOUSE"), 0);
            p->put32(0x00, m.m24);
            return true;
        }
        if ((p = ask(0x78)) == nullptr)
            break;
        p->put32(0x00, m.m24);
        return true;
    }
    case 3:
        if ((p = ask(0x79)) == nullptr)   // OpenDoorFailure
            break;
        p->put32(0x00, m.m24);
        return true;
    case 4:
        if ((p = ask(0x6B)) == nullptr)   // Grab
            break;
        grab(p);
        return true;
    case 5:
        if ((p = ask(0x70)) == nullptr)   // GrabHeavyWait
            break;
        grab(p);
        return true;
    case 6:
        if ((p = ask(0x72)) == nullptr)   // LiftAndThrow
            break;
        grab(p);
        return true;
    case 7:
        if (ask(0x6E))   // Throw
            return true;
        break;
    case 8:
        if (aboveZero(player->m5F8)) {
            if (host.call1DCE44(player, 0, 0) != 0)
                return true;
            break;
        }
        play("SE_S_NG");
        if (canAct(*this, 4) && (p = ask(0x6B)) != nullptr) {
            p->put32(0x00, 0);
            p->put8(0x14, 0);
            return true;
        }
        break;
    case 9:
        if (host.call1DCE44(player, 0, 0) != 0)
            return true;
        break;
    case 0xB:
        if ((p = ask(0x91)) == nullptr)   // Talk
            break;
        play("SE_S_DECIDE_DO_BUTTON");
        p->put32(0x00, m.m24);
        return true;
    case 0xC:
    case 0xD:
    case 0xE:   // Read, Look, Check
        if ((p = ask(m.m20 == 0xC ? 0x92 : m.m20 == 0xD ? 0x93 : 0x94)) == nullptr)
            break;
        setSound7C(soundThere(host, 0x004EBA24));
        play("SE_S_DECIDE_DO_BUTTON");
        p->put32(0x00, m.m24);
        return true;
    case 0xF:
        if ((p = ask(0x73)) == nullptr)   // Grasp
            break;
        p->put32(0x00, m.m24);
        return true;
    case 0x10: {   // Touch
        if ((p = ask(0x95)) == nullptr)
            break;
        Actor* a = host.actorById(m.m24);
        if (a && (host.call588BE4(a) == 0x118 || host.call588BE4(a) == 0x119)) {   // the words at 0x006934C0, C4
            setSound7C(soundThere(host, 0x004EBA24));
            play("SE_S_TOUCH_TELEPHONE");
        }
        p->put32(0x00, m.m24);
        return true;
    }
    case 0x11: {
        Actor00726A64* a = asDeedActor(host, host.actorById(m.m24));
        if (!a)
            break;
        ActorDeed arg;
        if (host.actorCall50(a, &arg) != 0)
            break;
        ask(m48->m24 > 0.0f ? 1 : 0);   // Move when the stick is pushed, else Wait; answered or not
        return true;
    }
    case 0x12:
        if ((p = ask(0x80)) == nullptr)   // Pullup
            break;
        p->put32(0x08, m.m24);
        return true;
    case 0x13:
        if ((p = ask(0x76)) == nullptr)   // GraspPull
            break;
        p->put32(0x00, m.m24);
        return true;
    case 0x14:
        if ((p = ask(0x6F)) == nullptr)   // CantGrab
            break;
        grab(p);
        return true;
    case 0x15:
    case 0x1A:
        if ((p = ask(0x81)) == nullptr)   // TakeAlong
            break;
        p->put32(0x08, m.m24);
        return true;
    case 0x16:
        if ((p = ask(0x82)) == nullptr)   // TakeAlongBandolero
            break;
        p->put32(0x08, m.m24);
        host.call4EAF8C(host.object711F50(), sead::SafeString("SE_PV_CALL"), 0);
        return true;
    case 0x17:
        if ((p = ask(0x81)) == nullptr)
            break;
        p->put32(0x08, m.m24);
        host.call4EAF8C(host.object711F50(), sead::SafeString("SE_PV_WAIT"), 0);
        return true;
    case 0x1B:
        if ((p = ask(0xAA)) == nullptr)   // CheckKinsta
            break;
        p->put32(0x04, m.m24);
        return true;
    default:   // 0xA, 0x19 and from 0x1C
        break;
    }
    if (player->m5AC.flat() && m.m20 == 0)   // read through +0x40 (+0x5AC, +4)
        play("SE_S_NG");
    return false;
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
