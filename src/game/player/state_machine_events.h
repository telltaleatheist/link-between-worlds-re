// The state machine's host as the game has it for Link's seven events: each of StateMachineHost's makers calls its port
// (player_events.h), over the ones for his buttons.
#ifndef ALBW_GAME_PLAYER_STATE_MACHINE_EVENTS_H
#define ALBW_GAME_PLAYER_STATE_MACHINE_EVENTS_H

#include "game/player/state_machine_buttons.h"

namespace albw::player {

class StateMachineEvents : public StateMachineButtons {
public:
    void* allocate(uint32_t size) override;
    void* makeCameraEvent(void* memory, const sead::SafeString& name) override;
    void* makePart2FCDA0(void* memory) override;
    void* makePart502E5C(void* memory) override;
    void* makePart1B687C(void* memory) override;
    void* makePart2FDFE8(void* memory) override;
    void* makePart230174(void* memory) override;
    void* makePart2FCFC8(void* memory) override;
};

}  // namespace albw::player

#endif
