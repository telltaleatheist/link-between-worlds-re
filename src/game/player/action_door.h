// Kind 18 of Link's state actions (docs/link.md, "Doors"): 0x78 OpenDoorSuccess, 0x79 OpenDoorFailure and 0x7A
// DoorMove. Vtable 0x006DD750; its +0x18, +0x1C and +0x20 are the action base's.
#ifndef ALBW_GAME_PLAYER_ACTION_DOOR_H
#define ALBW_GAME_PLAYER_ACTION_DOOR_H

#include <cstdint>

#include "game/player/state_action.h"

namespace albw {
namespace player {

class DoorAction : public StateAction {
public:
    DoorAction(Player* player_, StateMachine* machine_);   // 0x002DADA4
    ~DoorAction() = default;                               // 0x002DAE04: the base's (0x002D5D3C)
    DoorAction(const DoorAction&) = delete;
    DoorAction& operator=(const DoorAction&) = delete;
    void enter(const StateChange& change);                 // 0x002DA530
    void frame(int16_t state, uint32_t flag);              // 0x002DA848
    void hit() {}

    uint32_t m70 = 0;        // +0x70: the door's actor number (the request's first word)
    uint8_t m74 = 0;         // +0x74: what the door answered (its vtable +0x50); 2 lets Link through
    uint32_t m78;            // +0x78: the way Link faces, the door's own turned half round
    float m7C[3] = {};       // +0x7C: where DoorMove ends, 3.0 past the door
    float m88[3] = {};       // +0x88: where it starts, 0.7 before the door
    uint8_t m94 = 0;         // +0x94: the door has opened (its +0x494)
    int32_t m98 = 0;         // +0x98: DoorMove's frames
};

}  // namespace player
}  // namespace albw

#endif
