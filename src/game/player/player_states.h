// Link's states (docs/link.md, "Link's state machine"): the table of the 178 states the machine at Player +0x614
// runs, each with its kind (which action runs it), a halfword, flags and its name, and the other statics of the same
// start-up initializer (0x005C88D4).
#ifndef ALBW_GAME_PLAYER_PLAYER_STATES_H
#define ALBW_GAME_PLAYER_PLAYER_STATES_H

#include <cstdint>

#include "game/sead/safe_string.h"

namespace albw {
namespace player {

// One row of the state table (0x10 bytes on the 3DS).
struct StateInfo {
    uint8_t kind;           // +0x00: 0 to 24, the action that runs the state (the kinds' table 0x006A33C8)
    uint16_t m2;            // +0x02: 0x002927A0 tests it for zero at the end of a frame; what it is: not checked
    uint32_t flags;         // +0x04: bits 0x100, 0x200, 0x400, 0x800 and 0x1000 tested by 0x002927A0 and 0x002908B8
    sead::SafeString name;  // +0x08: "State_Wait" and so on, made by 0x005C88D4
};

constexpr int32_t kStateCount = 178;

// 0x007111A8: indexed by the state number (the machine's +0x42). The kind, halfword and flags are the original's
// data; the names are made at start-up, as 0x005C88D4 makes them (its destructor, 0x00119E0C, has nothing to do).
extern const StateInfo kStates[kStateCount];

// The initializer's other statics. No word in the binary names them but 0x005C88D4 and, for the arrows, their
// destructor 0x00119DD4. 0x00711198 is the 16 bytes before the state table, so it is read as state -1's row:
// 0x002904F8 reads the previous state's flags, and the previous state is -1 until the first change (state_machine.cpp,
// stateFlags). The rest are never read; preserved.
extern const int32_t kStatics711198[2];          // 0x00711198: -1, -1
extern const int32_t kStatics7111A0[2];          // 0x007111A0: 0, 0
extern const sead::SafeString kArrowPanes[4];    // 0x0079654C: "N_ArrowT_00", "N_ArrowB_00", "N_ArrowL_00", "N_ArrowR_00"

}  // namespace player
}  // namespace albw

#endif
