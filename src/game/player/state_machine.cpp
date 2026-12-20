// Link's state machine (state_machine.h; docs/link.md, "Link's state machine").
#include "game/player/state_machine.h"

#include <array>
#include <cstring>
#include <type_traits>
#include <utility>

#include "game/common/not_ported.h"
#include "game/player/player_parts.h"
#include "game/player/player_states.h"

namespace albw {
namespace player {

namespace {

// Each kind's constructor (the kinds' table 0x006A33C8 builds through it), destructor (vtable +0x08) and enter
// handler (vtable +0x10), as the original's addresses.
struct KindAddresses {
    uint32_t constructor, destructor, enter;
};
constexpr KindAddresses kKinds[25] = {
    {0x0034AF60, 0x0034AFB4, 0x00347FE8}, {0x00365C84, 0x00365D2C, 0x00363A0C}, {0x0032079C, 0x003209BC, 0x0031E54C},
    {0x0034B1C0, 0x0034B1D8, 0x0034AFD0}, {0x00366118, 0x0036613C, 0x00365E40}, {0x0028E3D0, 0x002D5D38, 0x0028E084},
    {0x00347950, 0x00347B40, 0x00346B24}, {0x00366FC8, 0x00367148, 0x00366694}, {0x002DD468, 0x002DD494, 0x002DCAE4},
    {0x002D6F2C, 0x002D710C, 0x002D5D40}, {0x0038B648, 0x0038B66C, 0x0038B424}, {0x003782D4, 0x00378318, 0x003773F8},
    {0x003665B4, 0x003665D4, 0x00366158}, {0x00347F08, 0x00347F28, 0x00347B98}, {0x003A9BC8, 0x003A9CAC, 0x003A5EA4},
    {0x0038EFE8, 0x0038F074, 0x0038E13C}, {0x002DCA80, 0x002DCAE0, 0x002DBC50}, {0x00379068, 0x0037909C, 0x003783F4},
    {0x002DADA4, 0x002DAE04, 0x002DA530}, {0x0028F108, 0x0028F15C, 0x0028E480}, {0x002DA3A4, 0x002DA4B8, 0x002D7168},
    {0x002DE8E4, 0x002DE970, 0x002DD5B0}, {0x002DBAF4, 0x002DBB9C, 0x002DAE08}, {0x0038DF24, 0x0038E0EC, 0x0038B670},
    {0x002567B0, 0x002567E4, 0x00255E6C},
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
    : player(player_), machine(machine_), position(&player_->m3D0), m34(player_->m3DC), m38(player_->m59C),
      angle(&player_->m3E8), m40(player_->m5AC), m44(&player_->m620), m48(player_->m5FC), model(player_->model),
      m50(player_->m604), m54(player_->m608), m58(player_->m3E8), m5C(player_->m3E8) {}

// 0x002D55D0
uint32_t* requestState(StateAction& action, uint32_t state) {
    if (state >= 0xFFFFFFFEu)
        return nullptr;
    action.request = int16_t(state);
    return action.params;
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

template class StandInAction<0>;
template class StandInAction<1>;
template class StandInAction<2>;
template class StandInAction<3>;
template class StandInAction<4>;
template class StandInAction<5>;
template class StandInAction<6>;
template class StandInAction<7>;
template class StandInAction<8>;
template class StandInAction<9>;
template class StandInAction<10>;
template class StandInAction<11>;
template class StandInAction<12>;
template class StandInAction<13>;
template class StandInAction<14>;
template class StandInAction<15>;
template class StandInAction<16>;
template class StandInAction<17>;
template class StandInAction<18>;
template class StandInAction<19>;
template class StandInAction<20>;
template class StandInAction<21>;
template class StandInAction<22>;
template class StandInAction<23>;
template class StandInAction<24>;

StateAction& StateMachine::action() {
    return *std::visit(
        [](auto& a) -> StateAction* {
            if constexpr (std::is_same_v<std::decay_t<decltype(a)>, std::monostate>)
                return nullptr;
            else
                return &a;
        },
        slot);
}

namespace {

template <int Kind>
void build(StateMachine& m) {   // the kinds' table's entry: 0x006541A4 to 0x00654444
    m.slot.emplace<Kind + 1>(m.m4C, m.m50);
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
    kBuilders[kind](*this);
}

// 0x002933AC
StateMachine::StateMachine(StateMachineHost& host_, Player* player_, uint32_t address3ds)
    : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds), host(host_), player(player_), m14(player_->m5FC),
      model(player_->model), m1C(player_->m604), m4C(player_), m50(this), m54(player_), m58(player_), m98(this) {
    // The 0x1CC-byte action buffer (0x0010CF28 from the current heap) is the variant (FIX (A), docs/fixes.md).
    parts[0] = host.allocate(0x108);
    if (parts[0])
        parts[0] = host.makeCameraEvent(parts[0], sead::SafeString("\x83\x4A\x83\x81\x83\x89\x83\x43\x83\x78\x83\x93\x83\x67"));
    parts[1] = host.allocate(0xB0);
    if (parts[1])
        parts[1] = host.makePart2FCDA0(parts[1]);
    parts[2] = host.allocate(0x334);
    if (parts[2])
        parts[2] = host.makePart502E5C(parts[2]);
    parts[3] = host.allocate(0x10C);
    if (parts[3])
        parts[3] = host.makePart1B687C(parts[3]);
    parts[4] = host.allocate(0x84);
    if (parts[4])
        parts[4] = host.makePart2FDFE8(parts[4]);
    parts[5] = host.allocate(0x28C);
    if (parts[5])
        parts[5] = host.makePart230174(parts[5]);
    parts[6] = host.allocate(0x2F8);
    if (parts[6])
        parts[6] = host.makePart2FCFC8(parts[6]);
    // +0xBC to +0xD0, as the constructor leaves them (it writes +0xBC twice: 0, then 1 last)
    static constexpr uint8_t kBytes[0x15] = {1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 1};
    std::memcpy(mBC, kBytes, sizeof mBC);
    model->m3C.owner = this;
    model->m5C.owner = this;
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
    std::memcpy(change.params, a->params, sizeof change.params);
    if (change.fromKind != change.toKind) {
        buildAction(row.kind);
        a = &action();
    }

    uint8_t m84new = 0xFF;   // what +0x84 takes when it is set below
    bool set84 = false;
    if (to == 0x58 || to == 0x59) {
        if (mBC[0xC9 - 0xBC] == 0 && player->m434 != 0)   // +0xC9
            m84 = 0;
        else
            m84 = 0xFF;
    }
    const uint8_t kind = row.kind;
    if (m7C != 0 || (row.flags & 0x200) != 0 || (mBC[0xC9 - 0xBC] != 0 && kind == 0)) {
        set84 = true;
    } else if ((to == 0 || to == 1) && player->m620 == 0 && player->m434 != 0) {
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
            else if ((to == 0x9E || to == 0x9F) && change.params[0] < 5) {
                m84new = uint8_t(0x12 + change.params[0]);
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
    } else if (anim == 0x12 && model->m3C.m16 == 0x12) {
        anim = -2;
    }
    if (to == 1) {
        float rate = (player->m5B0 != 0x3F800000u ? 0.0855f : 0.095f) * m14->m24;
        if (*a->m44 != 0) {
            void* actor = host.actor3DBBC();
            if (actor && !host.isRateActor(actor))
                actor = nullptr;
            if (actor)
                rate = host.actorRate(actor) * rate;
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
        host.playAnim(&model->m3C, anim, 1, blend, frameCount);
    host.playAnim(&model->m5C, anim, 1, blend, frameCount);
    if ((row.flags & 8) != 0 && host.call52E920(player, to) != 0)
        host.playAnim(&model->m3C, 0x59, 1, blend, 6);
    host.call28C8EC(model, 0);
    std::visit(
        [&](auto& x) {
            if constexpr (!std::is_same_v<std::decay_t<decltype(x)>, std::monostate>)
                x.enter(change);
        },
        slot);
    previous = current;
    current = int16_t(to);
    frames = 0;
    if (player->m344 != 0) {
        row.name.assureTermination();
        host.logState(0.0f, player->m324, sead::SafeString(row.name.cstr()), 2);
    }
    return 1;
}

}  // namespace player
}  // namespace albw
