// Kind 8 of Link's state actions (docs/link.md, "Swimming"): states 0x3F to 0x43: SwimWait, in the water, still or going as the stick says;
// SwimAccel, a stroke; SwimLand, out of it over a low edge; SwimDive, under it; SwimFlowing, taken by a current. Its vtable is 0x006DD7E0.
#ifndef ALBW_GAME_PLAYER_ACTION_SWIM_H
#define ALBW_GAME_PLAYER_ACTION_SWIM_H

#include <cstdint>

#include "game/player/state_action.h"

namespace albw {
namespace player {

class LeapProbe;

class SwimAction : public StateAction {
public:
    SwimAction(Player* player_, StateMachine* machine_);   // 0x002DD468
    ~SwimAction();                                         // 0x002DD494 (vtable +0x08)
    SwimAction(const SwimAction&) = delete;
    SwimAction& operator=(const SwimAction&) = delete;

    void enter(const StateChange& change);      // 0x002DCAE4 (vtable +0x10)
    void frame(int16_t state, uint32_t flag);   // 0x002DCC3C (vtable +0x14); the flag is not looked at
    void hit() {}                               // vtable +0x20: the base's (0x002D5AD8), which does nothing

    int32_t m70 = -1;   // +0x70: the steps he has pushed against an edge he can leave the water by; -1 for none
    int32_t m74 = 0;    // +0x74: the steps left a stroke pushes him for
    uint8_t m78 = 0;    // +0x78: the stroke follows a dash: it pushes harder, and he can't turn in it

private:
    bool inDeepWater() const;
    void standOrMove();                 // the state 1 asked for while the stick is pushed, else 0
    float steer();                      // turned toward the stick's way, and pushed that way; how hard
    bool meetsEdge(LeapProbe& probe);   // something ahead of him, or just under that
    void leaveOver(const LeapProbe& edge);

    void frameWait();
    void frameStroke();
    void frameLand();
    void frameDive();
    void frameFlow();
};

}  // namespace player
}  // namespace albw

#endif
