// Link's seven events for the state machine's host (state_machine_events.h).
#include "game/player/state_machine_events.h"

#include "game/player/player_events.h"

namespace albw::player {

void* StateMachineEvents::allocate(uint32_t size) { return LinkEventsMaker::allocate(size); }
void* StateMachineEvents::makeCameraEvent(void* memory, const sead::SafeString& name) { return LinkEventsMaker::makeCameraEvent(memory, name); }
void* StateMachineEvents::makePart2FCDA0(void* memory) { return LinkEventsMaker::makePart2FCDA0(memory); }
void* StateMachineEvents::makePart502E5C(void* memory) { return LinkEventsMaker::makePart502E5C(memory); }
void* StateMachineEvents::makePart1B687C(void* memory) { return LinkEventsMaker::makePart1B687C(memory); }
void* StateMachineEvents::makePart2FDFE8(void* memory) { return LinkEventsMaker::makePart2FDFE8(memory); }
void* StateMachineEvents::makePart230174(void* memory) { return LinkEventsMaker::makePart230174(memory); }
void* StateMachineEvents::makePart2FCFC8(void* memory) { return LinkEventsMaker::makePart2FCFC8(memory); }

}  // namespace albw::player
