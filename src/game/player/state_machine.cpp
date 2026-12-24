// Link's state machine (state_machine.h; docs/link.md, "Link's state machine").
#include "game/player/state_machine.h"

#include <array>
#include <cstring>
#include <new>
#include <type_traits>
#include <utility>

#include "crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/engine/vec_math.h"
#include "game/player/hit_receiver.h"
#include "game/player/player_events_order.h"
#include "game/player/player_parts.h"
#include "game/player/player_states.h"
#include "game/sead/heap.h"

namespace albw {
namespace player {

namespace {

// Each kind's constructor (the kinds' table 0x006A33C8 builds through it), destructor (vtable +0x08), enter handler
// (+0x10), frame handler (+0x14) and hit handler (+0x20; 0 where the kind keeps the base's, 0x002D5AD8, which does
// nothing), as the original's addresses.
struct KindAddresses {
    uint32_t constructor, destructor, enter, frame, hit;
};
constexpr KindAddresses kKinds[25] = {
    {0x0034AF60, 0x0034AFB4, 0x00347FE8, 0x00349214, 0},
    {0x00365C84, 0x00365D2C, 0x00363A0C, 0x00364A34, 0},
    {0x0032079C, 0x003209BC, 0x0031E54C, 0x0031F000, 0},
    {0x0034B1C0, 0x0034B1D8, 0x0034AFD0, 0x0034AFD4, 0},
    {0x00366118, 0x0036613C, 0x00365E40, 0x00365EE0, 0},
    {0x0028E3D0, 0x002D5D38, 0x0028E084, 0x0028E210, 0},
    {0x00347950, 0x00347B40, 0x00346B24, 0x00346E10, 0},
    {0x00366FC8, 0x00367148, 0x00366694, 0x003668D0, 0},
    {0x002DD468, 0x002DD494, 0x002DCAE4, 0x002DCC3C, 0},
    {0x002D6F2C, 0x002D710C, 0x002D5D40, 0x002D6348, 0},
    {0x0038B648, 0x0038B66C, 0x0038B424, 0x0038B4C0, 0},
    {0x003782D4, 0x00378318, 0x003773F8, 0x003778BC, 0x0037823C},
    {0x003665B4, 0x003665D4, 0x00366158, 0x003662C8, 0},
    {0x00347F08, 0x00347F28, 0x00347B98, 0x00347D08, 0},
    {0x003A9BC8, 0x003A9CAC, 0x003A5EA4, 0x003A7A14, 0},
    {0x0038EFE8, 0x0038F074, 0x0038E13C, 0x0038EA34, 0},
    {0x002DCA80, 0x002DCAE0, 0x002DBC50, 0x002DC598, 0},
    {0x00379068, 0x0037909C, 0x003783F4, 0x003786B8, 0x0037904C},
    {0x002DADA4, 0x002DAE04, 0x002DA530, 0x002DA848, 0},
    {0x0028F108, 0x0028F15C, 0x0028E480, 0x0028ED74, 0},
    {0x002DA3A4, 0x002DA4B8, 0x002D7168, 0x002D8484, 0},
    {0x002DE8E4, 0x002DE970, 0x002DD5B0, 0x002DDEFC, 0},
    {0x002DBAF4, 0x002DBB9C, 0x002DAE08, 0x002DB3E0, 0},
    {0x0038DF24, 0x0038E0EC, 0x0038B670, 0x0038C3F8, 0x0038DE90},
    {0x002567B0, 0x002567E4, 0x00255E6C, 0x00256034, 0},
};

// The float's bits as a signed word (0x002908B8 compares a rate with 0.065 as words).
int32_t floatBits(float f) {
    int32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}

}  // namespace

StandInLog* g_standInLog = nullptr;

// 0x002D5C70
StateAction::StateAction(Player* player_, StateMachine* machine_)
    : player(player_), machine(machine_), position(player_->m3D0), m34(player_->m3DC), m38(player_->m59C),
      angle(&player_->m3E8), m40(&player_->m5AC), m44(&player_->m620), m48(player_->m5FC), model(player_->model),
      m50(player_->m604), m54(player_->m608), m58(player_->m3E8), m5C(player_->m3E8) {}

// 0x002D55D0
RequestParams* requestState(StateAction& action, uint32_t state) {
    if (state >= 0xFFFFFFFEu)
        return nullptr;
    action.request = int16_t(state);
    return &action.params;
}

// 0x002D5320
void clearRequest(StateAction& action) {
    action.request = -2;
    action.params = RequestParams();
}

template <int Kind>
StandInAction<Kind>::StandInAction(Player* player_, StateMachine* machine_) : StateAction(player_, machine_) {
    if (!g_standInLog)
        notPorted(kKinds[Kind].constructor);
    g_standInLog->built(kKinds[Kind].constructor);
}

template <int Kind>
StandInAction<Kind>::~StandInAction() {
    if (!g_standInLog)
        notPorted(kKinds[Kind].destructor);
    g_standInLog->left(kKinds[Kind].destructor);
}

template <int Kind>
void StandInAction<Kind>::enter(const StateChange& change) {
    if (!g_standInLog)
        notPorted(kKinds[Kind].enter);
    g_standInLog->entered(kKinds[Kind].enter, change);
}

template <int Kind>
void StandInAction<Kind>::frame(int16_t state, uint32_t flag) {
    if (!g_standInLog)
        notPorted(kKinds[Kind].frame);
    g_standInLog->framed(kKinds[Kind].frame, state, flag);
}

template <int Kind>
void StandInAction<Kind>::hit() {
    if (kKinds[Kind].hit == 0)
        return;   // the base's (0x002D5AD8)
    if (!g_standInLog)
        notPorted(kKinds[Kind].hit);
    g_standInLog->hit(kKinds[Kind].hit);
}

template class StandInAction<1>;
template class StandInAction<6>;
template class StandInAction<7>;
template class StandInAction<8>;
template class StandInAction<9>;
template class StandInAction<11>;
template class StandInAction<15>;
template class StandInAction<16>;
template class StandInAction<17>;
template class StandInAction<19>;
template class StandInAction<22>;
template class StandInAction<23>;
template class StandInAction<24>;

StateAction& StateMachine::action() {
    if (!slot)   // FIX (A): docs/fixes.md
        originalFaults(0x002908CC, "Link's state machine has no action: used through null");
    return *std::visit(
        [](auto& a) -> StateAction* {
            if constexpr (std::is_same_v<std::decay_t<decltype(a)>, std::monostate>)
                return nullptr;
            else
                return &a;
        },
        *slot);
}

namespace {

template <int Kind>
void build(StateMachine& m) {   // the kinds' table's entry: 0x006541A4 to 0x00654444
    m.slot->emplace<Kind + 1>(m.m4C, m.m50);
}

using Builder = void (*)(StateMachine&);
template <int... K>
constexpr auto builders(std::integer_sequence<int, K...>) {
    return std::array<Builder, sizeof...(K)>{&build<K>...};
}
constexpr auto kBuilders = builders(std::make_integer_sequence<int, 25>());

}  // namespace

// The kinds' table at 0x006A33C8: the old action is destroyed (its vtable +0x08), then the new one built in its place.
void StateMachine::buildAction(uint8_t kind) {
    if (slot)
        kBuilders[kind](*this);
}

namespace {

ActionSlot* roomForAction() {
    void* const block = sead::allocFromCurrentHeap(0x1CC, sizeof(ActionSlot));   // 0x0010CF28
    return block ? new (block) ActionSlot : nullptr;
}

}  // namespace

// 0x002933AC
StateMachine::StateMachine(StateMachineHost& host_, Player* player_, uint32_t address3ds)
    : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds), host(host_), player(player_), m14(player_->m5FC),
      model(player_->model), m1C(player_->m604), slot(roomForAction()), m4C(player_), m50(this), m54(player_), m58(player_), m98(this) {
    makeLinkEvents(host, parts);
    // +0xBC to +0xD0, as the constructor leaves them (it writes +0xBC twice: 0, then 1 last)
    static constexpr uint8_t kBytes[0x15] = {1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 1};
    std::memcpy(mBC, kBytes, sizeof mBC);
    model->upper.owner = this;
    model->lower.owner = this;
    buildAction(kStates[current].kind);
}

// 0x002908B8
int32_t StateMachine::changeState() {
    StateAction* a = &action();
    const int32_t to = a->request;
    if (to == -2)
        return 0;
    if (to < 0 || to >= kStateCount)   // the original reads past its table (FIX (A), docs/fixes.md)
        originalFaults(0x002908EC, "a state outside the state table");
    const StateInfo& row = kStates[to];
    StateChange change;
    change.from = current;
    change.to = int16_t(to);
    change.fromKind = kStates[current].kind;
    change.toKind = row.kind;
    change.params = a->params;
    if (change.fromKind != change.toKind) {
        buildAction(row.kind);
        a = &action();
    }

    uint8_t m84new = 0xFF;   // what +0x84 takes when it is set below
    bool set84 = false;
    if (to == 0x58 || to == 0x59) {
        if (mBC[0xC9 - 0xBC] == 0 && player->part40C.m28[0] != 0)   // +0xC9
            m84 = 0;
        else
            m84 = 0xFF;
    }
    const uint8_t kind = row.kind;
    if (m7C != 0 || (row.flags & 0x200) != 0 || (mBC[0xC9 - 0xBC] != 0 && kind == 0)) {
        set84 = true;
    } else if ((to == 0 || to == 1) && player->m620 == 0 && player->part40C.m28[0] != 0) {
        m84 = 0;
    } else if ((row.flags & 0x400) != 0) {
        switch (kind) {
        case 2: m84 = 0; break;
        case 3: m84 = 1; break;
        case 4: m84 = 8; break;
        case 5: m84new = 4; set84 = true; break;
        case 6: m84new = 6; set84 = true; break;
        case 7: m84new = 0xA; set84 = true; break;
        case 10: m84new = 3; set84 = true; break;
        case 11: m84new = 0xB; set84 = true; break;
        case 12: m84new = 7; set84 = true; break;
        case 13: m84new = 9; set84 = true; break;
        case 23:
            if (to == 0x9C) { m84new = 0xC; set84 = true; }
            else if (to == 0x9D) { m84new = 0xD; set84 = true; }
            else if (to == 0xA1 || to == 0xA2) { m84new = 0xF; set84 = true; }
            else if (to == 0xA4) { m84new = 2; set84 = true; }
            else if (to == 0xA6) { m84new = 0x10; set84 = true; }
            else if (to == 0xA7) { m84new = 0x11; set84 = true; }
            else if ((to == 0x9E || to == 0x9F) && change.params.get32(0x00) < 5) {
                m84new = uint8_t(0x12 + change.params.get32(0x00));
                set84 = true;
            }
            break;
        case 24: m84new = m160; set84 = true; break;
        default: break;
        }
    }
    if (set84)
        m84 = m84new;
    uint8_t& c5 = mBC[0xC5 - 0xBC];
    if (c5 != 0 && to != 0 && to != 1)
        c5 = 0;

    int32_t anim = int16_t(row.m2);
    if (anim == 0) {
        anim = host.machineAnim(this);
        if (anim == 3)
            mBC[0xC4 - 0xBC] = 0;
    } else if (anim == 0x12 && model->upper.number == 0x12) {
        anim = -2;
    }
    if (to == 1) {
        float rate = (player->m5AC.flat() ? 0.0855f : 0.095f) * m14->m24;
        if (*a->m44 != 0) {
            Actor* actor = host.actorById(*a->m44);
            if (actor && host.isRateActor(actor))
                rate = host.actorRate(static_cast<Actor007260D0*>(actor)) * rate;
        }
        anim = floatBits(rate) > 0x3D851EB8 ? 10 : 7;   // 0.065
    }
    float frames_ = 1.0f;
    if (kind == 2 || current == 0x11)
        frames_ = 0.0f;
    else if (current == 0x84 || current == 0x88)
        frames_ = 20.0f;
    else if (to == 5)
        frames_ = 3.0f;
    else if (to == 0x17)
        frames_ = 1.0f;
    else if (to == 0x4B)
        frames_ = 5.0f;
    else if (to != 0x51)
        frames_ = 6.0f;
    const bool blend = frames_ != 0.0f;
    const int32_t frameCount = int32_t(frames_);   // 0, 1, 3, 5, 6 or 20: exact
    if (c5 == 0)
        host.playAnim(&model->upper, anim, 1, blend, frameCount);
    host.playAnim(&model->lower, anim, 1, blend, frameCount);
    if ((row.flags & 8) != 0 && host.call52E920(player, to) != 0)
        host.playAnim(&model->upper, 0x59, 1, blend, 6);
    host.call28C8EC(model, 0);
    std::visit(
        [&](auto& x) {
            if constexpr (!std::is_same_v<std::decay_t<decltype(x)>, std::monostate>)
                x.enter(change);
        },
        *slot);
    previous = current;
    current = int16_t(to);
    frames = 0;
    if (player->effects.m20) {
        row.name.assureTermination();
        host.logState(0.0f, &player->effects, sead::SafeString(row.name.cstr()), 2);
    }
    return 1;
}

namespace {

// Calls f on the action in the slot (one of the kinds; the empty alternative only exists before the constructor).
template <class F>
void onAction(ActionSlot& slot, F f) {
    std::visit(
        [&](auto& x) {
            if constexpr (!std::is_same_v<std::decay_t<decltype(x)>, std::monostate>)
                f(x);
        },
        slot);
}

// A state's row as the frame's code reads it. The row before the table (state -1) is the statics at 0x00711198
// (-1, -1): the previous state is -1 until the first change (the constructor's +0x40), so 0x002904F8 reads every flag
// set there.
uint32_t stateFlags(int32_t state, uint32_t at) {
    if (state == -1)
        return uint32_t(kStatics711198[1]);
    if (state < 0 || state >= kStateCount)   // the original reads past its table (FIX (A), docs/fixes.md)
        originalFaults(at, "a state outside the state table");
    return kStates[state].flags;
}

const StateInfo& stateRow(int32_t state, uint32_t at) {
    if (state < 0 || state >= kStateCount)   // the same
        originalFaults(at, "a state outside the state table");
    return kStates[state];
}

bool isRoom7Or25() {   // [0x00709DF8]'s +0x18 is 7 or 0x25
    if (!Object00709DF8::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x0053FD6C, "no world: its +0x18 is read through null");
    const int8_t kind = Object00709DF8::sInstance->room.kind;
    return kind == 7 || kind == 0x25;
}

}  // namespace

// 0x00362834
void StateMachine::resetM20() {
    m20 = 0;
    m24 = 0;
    m28 = 0;
    m2C = 0;
    m3C = -1;
}

bool StateMachine::stateHas(uint32_t flags, uint32_t at) const { return (stateFlags(current, at) & flags) != 0; }

// 0x0053FD30
bool StateMachine::check53FD30(uint32_t flag) {
    if (stateRow(current, 0x0053FD44).kind == 0x13)
        return false;
    if (uint16_t(action().request) == 0x7B)
        return false;
    bool r = true;
    if (!isRoom7Or25() && !object00709DF8Is8Or26()) {
        Object0070B728Part44* busy = host.object70B728()->m44;
        if (!busy || !host.isActorType7261E8(busy)) {
            busy = host.object70B728()->m44;
            if (busy && host.isActorType725EF8(busy))
                r = false;
            else
                r = (stateFlags(current, 0x0053FE50) & 1) != 0;
        }
    }
    if (flag != 0 && (stateFlags(current, 0x0053FE70) & 0x40000) != 0)
        r = true;
    if ((mD4 == nullptr || (mD4->record.arg1 & 0xFF) != 1) && !r)
        return false;
    return host.call584A38(host.object70B728(), wayIn()) != 0;
}

// 0x002920E0, with 0x002920E8
bool StateMachine::hurt(int32_t quarters) {
    if (host.call52E8A0(player) != 0)
        return false;
    if ((stateFlags(current, 0x00292110) & 0x100) != 0 && current != 0x2F)
        return false;
    if (player->m5AC.flat())
        return false;
    onAction(*slot, [](auto& x) { x.hit(); });   // the action's vtable +0x20
    host.call1DD48C(player, host.call52E7D8(player, quarters), 1);
    requestState(action(), 0xB);
    return true;
}

// 0x0028FA44
int32_t StateMachine::burn() {
    if (m7F != 0 || mB0 != 0)
        return 0;
    const int16_t request = action().request;
    if (m1C->m16B == 0)
        return 0;
    if (stateRow(current, 0x0028FA88).kind == 1 || request == 0x1F || request == 0x20)
        return 0;
    float facing[3];
    host.call4D80A4(facing, player->m3E8, 1.0f);
    facing[1] = 0.0f;
    float d = m1C->m170[0] * facing[0];
    d = d + m1C->m170[1] * facing[1];
    d = d + m1C->m170[2] * facing[2];
    const bool behind = albw_fcmp_gt(d, 0.0f) != 0;
    const uint32_t angle = player->m3E8;
    if (mB0 != 0)
        return 0;
    if (host.call52E8A0(player) != 0)
        return 0;
    if ((stateFlags(current, 0x0028FB3C) & 0x100) != 0)
        return 0;
    onAction(*slot, [](auto& x) { x.hit(); });   // the action's vtable +0x20
    host.call1DD48C(player, host.call52E7D8(player, -2), 1);
    RequestParams* p = requestState(action(), behind ? 0x20 : 0x1F);
    if (p) {
        p->put32(0x00, angle);   // the action's +0x08
        p->putF(0x04, 0.1f);     // +0x0C: the push
    }
    return 1;
}

// 0x002904F8
void StateMachine::updateCE() {
    bool set = false;
    if (!player->m5AC.flat() && host.object70B728()->m44 == nullptr && m7C == 0) {
        const uint8_t kind = stateRow(current, 0x00290538).kind;
        if (kind != 8 && kind != 0x11 && kind != 0x12 && host.call52EE58(player) == 0 &&
            !((m1C->ground.m04 & 0x80) != 0 && m1C->ground.kind == 0xC)) {
            bool on = true;
            if (host.call552FC0(m1C) == 0) {
                if ((stateFlags(previous, 0x00290598) & 2) != 0 && frames <= 2)
                    on = uint16_t(current) != 7;
                else
                    on = current == 0 || current == 1 || current == 0x6B || current == 0x6C;
            }
            if (on && current != 0x1D && current != 0x1E && current != 0x5F && player->m620 == 0)
                set = true;
        }
    }
    mBC[0xCE - 0xBC] = set ? 1 : 0;
}

// 0x002927A0
void StateMachine::update(HitReceiver* hits, uint32_t flag) {
    resetM20();
    if (flag != 0 || host.call52E8A0(player) != 0 || (stateFlags(current, 0x002927EC) & 0x1000) == 0) {
        player->m694[0].m07 = 0;
        player->m694[1].m07 = 0;
        player->m694[2].m07 = 0;
    }
    if (mBC[0xC7 - 0xBC] != 0 && m84 != 0xF && host.call52EE58(player) == 0 && int8_t(m84) != -1 &&
        host.call52E5E4(player, int8_t(m84)) == 0)
        m84 = 0xFF;
    if (flag == 0) {
        if (m80 != 0)
            m80--;
        else if (m7F != 0)
            m7F--;
    }
    mBC[0xCA - 0xBC] = 0;
    burn();
    if (action().request != -2)
        goto change;

    // Dying (state 0x98) when the part at +0x68 is the one [0x0070B728] is busy with.
    if (host.call52E8A0(player) != 0 && current != 0x28 && current != 0x58 && current != 0x5A) {
        if (host.call584A38(host.object70B728(), static_cast<Object0070B728Part44*>(parts[2])) != 0)
            mBC[0xBD - 0xBC] = 1;
        if (player->m6C1 == 0) {
            bool landed = false;
            if (host.call552FC0(m1C) == 0 && (current == 0 || current == 0x3F || current == 0x29) &&
                frames - 3 <= 3 && host.call52E8A0(player) != 0 &&
                (previous == 0x11 || previous == 0x12 || previous == 0x13 || previous == 0x14))
                landed = true;
            if (host.call552FC0(m1C) != 0 || player->m5AC.flat() || host.call5591A0(this) != 0 || landed) {
                Object0070B728Part44* busy = host.object70B728()->m44;
                if (busy != nullptr && busy == parts[2] && (stateFlags(current, 0x002929D8) & 0x800) != 0 &&
                    requestState(action(), 0x98) != nullptr)
                    goto change;
            }
        }
    }

    if (flag == 0 && check53FD30(1)) {
        int32_t found = 0;
        if (host.call53B3E8(host.object70C8E0()->stage, &found, player->m3D0) != 0) {
            m114.b[0] = 1;
            for (float& f : m114.f)
                f = 0.0f;
            m114.m1C = 0;
            m114.m20 = 0;
            m114.m22[0] = int16_t(found);
            m114.m22[1] = -1;
            m114.m22[2] = -1;
            m114.m28 = 0;
            goto change;
        }
    }

    // A fall (state 0x11, DamageFall).
    if (uint16_t(current) != 0x11 && (m1C->m4B8 != 0 || host.call5530A4(m1C) != 0) && host.call52E8A0(player) == 0) {
        Object0070B728Part44* busy = host.object70B728()->m44;
        if (busy == nullptr || busy != parts[5]) {
            const int16_t s = current;
            const bool keep = s == 0x7B || s == 0x7C || s == 0x7D || s == 0xA6 || s == 0xA9 || s == 0x28 ||
                              s == 0x29 || s == 0x5C || s == 0x5D;
            if (!keep && stateRow(s, 0x00292B40).kind != 0x15 && requestState(action(), 0x11) != nullptr)
                goto change;
        }
    }

    // A hit.
    {
        if ((stateFlags(current, 0x00292B8C) & 0x100) != 0)
            goto run;
        if (player->m6C6 != 0 || player->m5AC.flat())
            goto run;
        if (host.call361910(hits) != 0 || mB0 != 0)
            goto run;
        const bool spins = current == 0x3C || current == 0x3B || current == 0x3E || current == 7 || current == 0x46;
        if (host.call3617B0(hits, 1, spins ? 0 : 1) == 0)
            goto run;
        if (player->m598 == 0 || flag != 0)
            goto run;
        HitInfo* info = hits->m350;
        if (info != nullptr && (info->kind == 3 || info->kind == 4) && uint16_t(current) == 0x17)
            goto run;
        if (m7F != 0 || info == nullptr)
            goto run;
        if (info->kind == -1) {   // a push
            if (current == 0x3B || current == 0x3C || current == 0x3E)
                goto run;
            float push[3] = {hits->m354[0], 0.0f, hits->m354[2]};
            vec3_add(player->m3D0, player->m3D0, push);
            goto run;
        }
        float force;
        switch (uint8_t(info->kind)) {
        case 1: force = 0.5f; break;
        case 2: case 5: case 7: force = 0.2f; break;
        case 8: force = 0.6f; break;
        default: force = 0.16f; break;   // 0, 3, 4, 6 and the rest
        }
        uint32_t angle = host.call4D80EC(player->m3D0, hits->m340, player->m3E8);
        if (!(albw_fcmp_eq(hits->m360[0], 0.0f) && albw_fcmp_eq(hits->m360[1], 0.0f) &&
              albw_fcmp_eq(hits->m360[2], 0.0f)))
            angle = host.call68C690(hits->m360) + 0x80000000u;
        int32_t turn = int32_t(angle - player->m3E8);
        const bool behind = host.call58E2B8(&turn) > 0x40B60B60u;
        if (behind)
            angle += 0x80000000u;
        int32_t shield = host.call53F2D4(this, hits->m360, hits->m340, hits->m370);
        if (shield != 0 && (hits->m370 & 8) == 0)
            shield = 0;
        const int32_t damage = host.call52E7D8(player, -int32_t(info->m10));
        uint8_t flag9 = 0;
        uint32_t to = 0xB;
        switch (uint8_t(info->kind)) {
        case 0: to = behind ? 0xC : 0xB; break;   // DamageNormalF, B
        case 1: to = behind ? 0xE : 0xD; break;   // DamageMiddleF, B
        case 2: to = behind ? 0x10 : 0xF; break;  // DamageBigF, B
        case 3:
            if (behind)
                angle += 0x80000000u;
            to = 0x17;   // DamageBoyoyon
            flag9 = 1;
            break;
        case 4:
            if (behind)
                angle += 0x80000000u;
            to = 0x17;
            break;
        case 5:   // DamagePiyori
            if (current == 0x16 || (current == 0x21 && damage == 0))
                goto run;
            to = 0x16;
            break;
        case 6: to = 0x15; break;   // DamageBiriBiri
        case 7: case 8: to = behind ? 0x20 : 0x1F; break;   // DamageFireF, B
        case 9:   // DamageIce
            if (uint16_t(current) == 0x21)
                goto run;
            to = 0x21;
            break;
        default: break;
        }
        if (info->m3 == 1) {
            Actor* a = host.actorById(hits->m34C);
            bool other = a == nullptr;
            if (a != nullptr) {
                if (player->m2CC != a->record.m4C && ((info->m0 == 3 && info->m1 == 3) || info->m1 == 1))
                    to = 0x18;   // DamageFirePillar
                if (isRoom7Or25() && info->m1 == 0) {
                    if (info->m0 == 2)
                        to = 0x18;
                } else {
                    other = true;
                }
            }
            if (other && info->m1 == 0xD)
                to = behind ? 0x20 : 0x1F;
        }
        if (info->m3 == 2) {
            Actor* a = host.actorById(hits->m34C);
            if (a != nullptr && a->record.m4C != 0 && info->m0 == 3 && info->m1 == 3) {
                if (uint16_t(current) == 0x16)
                    goto run;
                to = 0x16;
                goto deepWater;
            }
        }
        switch (int8_t(info->m1)) {
        case 0xC: to = 0x19; break;   // DamageHammer
        case 0xB:                     // DamageTornade
            if (current == 0x3C || current == 0x3E)
                goto run;
            to = 0x1A;
            break;
        case 0xA: to = 0x1C; break;   // DamageBoomerangPull
        case 9:
            if (shield == 0)
                force = 0.0f;
            break;
        default: break;
        }
    deepWater:
        if ((m1C->ground.m04 & 0x80) != 0 && m1C->ground.kind == 0xC) {   // DamageSwimF, B
            force = force * 0.25f;
            to = behind ? 0x1E : 0x1D;
        }
        if (shield != 0) {   // DamageShield
            if (uint16_t(current) == 0x27 && frames <= 8)
                goto run;
            to = 0x27;
        }
        onAction(*slot, [](auto& x) { x.hit(); });   // the action's vtable +0x20
        if (shield == 0 && host.call1DD48C(player, damage, 1) != 0 && host.call52E8A0(player) != 0 && to == 0x16)
            goto change;
        RequestParams* p = requestState(action(), to);
        if (p == nullptr)
            goto run;
        p->put32(0x00, angle);   // the action's +0x08
        if (shield != 0)
            force = info->m14 * force;
        p->putF(0x04, force);                       // +0x0C: the push
        p->put8(0x08, uint8_t(shield));             // +0x10
        p->put8(0x09, flag9);                       // +0x11
        p->put8(0x0A, info->m10 == 0 ? 1 : 0);      // +0x12: no damage
        p->put32(0x0C, hits->m34C);                 // +0x14: the actor's number
        model->mFC = 1.0f;
        goto change;
    }

run:
    frames++;
    onAction(*slot, [&](auto& x) { x.frame(current, flag); });   // the action's vtable +0x14

change:
    if (changeState() == 0 && stateRow(current, 0x002931A0).m2 == 0 && mBC[0xC5 - 0xBC] == 0 &&
        mBC[0xC7 - 0xBC] != 0) {
        LinkModel* m = model;
        const int32_t anim = host.machineAnim(this);
        host.playAnim(&m->upper, anim, 1, true, 6);
        host.playAnim(&m->lower, anim, 1, true, 6);
    }
    if (model->upper.number == 0x87 && host.call53EDBC(&model->upper) != 0)
        mBC[0xC5 - 0xBC] = 0;
    void* part = parts[4];
    if (part != nullptr) {
        Object0070B728Part44* busy = host.object70B728()->m44;
        if (busy != nullptr && busy == part) {
            const uint8_t s = host.part70Byte7C(part);
            if ((s == 2 || s == 4) && (host.call552FC0(m1C) != 0 || m1C->m4B8 != 0 ||
                                       player->m5AC.flat() || uint16_t(current) == 0x11))
                host.call2FD11C(part, 0);
        }
    }
    if (m96 != 0 && m90 != 0) {
        const uint32_t was = m90;
        m90 = was + 1;
        if (was > m95) {
            CameraView* o = host.object708998()->view;
            o->keep &= ~1;
            host.call1E8A70(o);
            m90 = 0;
        }
    }
    host.call28FE68(this);
    host.call377308(this, flag);
    clearRequest(action());
    mBC[0xC2 - 0xBC] = mBC[0xC1 - 0xBC];
    mBC[0xC1 - 0xBC] = 0;
    if (mBC[0xC4 - 0xBC] == 0)
        mBC[0xC4 - 0xBC] = (isRoom7Or25() || player->m6BD != 0) ? 0 : 1;
}

// 0x002914B0
void StateMachine::takeStage() {
    uint8_t& keeps = mBC[0xD0 - 0xBC];
    keeps = 1;
    if (!Object00709DF8::sInstance)
        originalFaults(0x002914C4, "no world: its room read through null");
    const Room& room = Object00709DF8::sInstance->room;
    const auto in = [&room](int8_t kind, int32_t number) { return room.kind == kind && room.number == number; };
    if (in(0, 2) || in(0, 0xF) || in(0, 0x11) || in(0, 0x24) || in(1, 8) || in(1, 0x11) || in(1, 0x1A))
        keeps = 0;
}

}  // namespace player
}  // namespace albw
