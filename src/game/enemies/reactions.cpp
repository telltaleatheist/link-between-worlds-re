// An enemy's reactions to a hit, made (reactions.h), and a blow (enemy.h), decompiled by hand.
#include "game/enemies/reactions.h"

#include "game/enemies/enemy.h"

namespace albw {
namespace enemies {

namespace {

struct Row {
    const char* name;
    StateMgr<Reactions>::Func start, run;
    StateMgr<Reactions>::ExitFunc end;
};
#define ALBW_ROW(name, functions, startAt, runAt, endAt) \
    {"cRT_" #name, &Reactions::start##functions, &Reactions::run##functions, &Reactions::end##functions},
constexpr Row kRows[Reactions::kStates] = {ALBW_REACTIONS(ALBW_ROW)};
#undef ALBW_ROW

}  // namespace

// 0x002B2590
Reactions::Reactions(Enemy& enemy_) : enemy(&enemy_) {
    state.owner = this;
    state.allocTables(kStates, nullptr, nullptr, 0x002B2838, 0x002B287C);   // 0x0010BA78
    state.allocNames(kStates);   // 0x0010CEE0, 0x00100118
    for (int32_t i = 0; i < kStates; ++i) {
        state.setStateName(i, sead::SafeString(kRows[i].name), 0x0010BEE4);   // 0x0010BEC4
        state.enter[i] = kRows[i].start;
        state.execute[i] = kRows[i].run;
        state.exit[i] = kRows[i].end;
    }
    state.changeState(kNone);   // 0x006624F4
}

// 0x002AF604
void Reactions::set2AF604(uint16_t a, int32_t b) {
    m18C = a;
    if (b >= 0)
        m18E = uint8_t(b);
}

// 0x002AFECC
void Reactions::set2AFECC(int32_t a, int32_t b) {
    m2A4 = uint16_t(a < 0 ? 0xB4 : a);
    m2A6 = uint16_t(b < 0 ? 0x3C : b);
}

// 0x002B1448
void Reactions::set2B1448(int32_t a, uint16_t b, uint8_t c) {
    m1F4.m54 = uint8_t(a < 0 ? 4 : a);
    m1F4.m60 |= b;
    m1F4.m56 = c;
}

// 0x002B1FBC
void Reactions::set2B1FBC(int32_t a, uint16_t b) {
    m158 = uint8_t(a < 0 ? 4 : a);
    m160 |= b;
}

// 0x002B1FFC
void Reactions::set2B1FFC(int32_t a) { m159 = uint8_t(a < 0 ? 2 : a); }

// 0x004F5520
Blow::Blow() : m2A(0), number(0) { clear(); }

// 0x004F5494
void Blow::clear() {
    element = list = m27 = m28 = m29 = 0;
    weapon = 0x1F;
    for (float* const v : {place, way, m18, m38})
        v[0] = v[1] = v[2] = 0.0f;
    way[2] = 1.0f;
    m2C = 0.0f;
    m34 = 0;
}

}  // namespace enemies
}  // namespace albw
