// The state machine's host as the game has it for Link's buttons and gauge: each of StateMachineHost's button and
// gauge methods calls its port (player_buttons.h). The game's host derives from it; a test host derives from
// StateMachineHost and answers in their place.
#ifndef ALBW_GAME_PLAYER_STATE_MACHINE_BUTTONS_H
#define ALBW_GAME_PLAYER_STATE_MACHINE_BUTTONS_H

#include <cstdint>

#include "game/player/state_machine.h"

namespace albw::player {

class StateMachineButtons : public StateMachineHost {
public:
    int32_t dashPressed(PlayerPart5FC* part) override;
    int32_t item10Pressed(PlayerPart5FC* part) override;
    int32_t item11Pressed(PlayerPart5FC* part) override;
    int32_t item12Pressed(PlayerPart5FC* part) override;
    int32_t item13Pressed(PlayerPart5FC* part) override;
    int32_t item14Pressed(PlayerPart5FC* part) override;
    int32_t item16Pressed(PlayerPart5FC* part) override;
    int32_t item17Pressed(PlayerPart5FC* part) override;
    int32_t item1OrBit14Pressed(PlayerPart5FC* part) override;
    int32_t item2Pressed(PlayerPart5FC* part) override;
    int32_t item3Pressed(PlayerPart5FC* part) override;
    int32_t item4Pressed(PlayerPart5FC* part) override;
    int32_t item5Pressed(PlayerPart5FC* part) override;
    int32_t item6Pressed(PlayerPart5FC* part) override;
    int32_t item7Pressed(PlayerPart5FC* part) override;
    int32_t item8Pressed(PlayerPart5FC* part) override;
    int32_t item9Pressed(PlayerPart5FC* part) override;
    int32_t shieldPressed(PlayerPart5FC* part) override;
    int32_t slot1Pressed(PlayerPart5FC* part) override;
    int32_t slot2Pressed(PlayerPart5FC* part) override;
    int32_t slotOrBit1Pressed(PlayerPart5FC* part) override;
    int32_t item4Up(PlayerPart5FC* part) override;
    int32_t item7Up(PlayerPart5FC* part) override;
    int32_t item8Up(PlayerPart5FC* part) override;
    int32_t item9Up(PlayerPart5FC* part) override;
    int32_t bottlePressed(PlayerPart5FC* part, int32_t bottle) override;
    int32_t item2Ready(PlayerPart5F8* m5F8) override;
    int32_t item3Ready(PlayerPart5F8* m5F8) override;
    int32_t item4Ready(PlayerPart5F8* m5F8) override;
    int32_t item5Ready(PlayerPart5F8* m5F8) override;
    int32_t item6Ready(PlayerPart5F8* m5F8) override;
    int32_t item7Ready(PlayerPart5F8* m5F8) override;
    int32_t item8Ready(PlayerPart5F8* m5F8) override;
    int32_t item9Ready(PlayerPart5F8* m5F8) override;
    int32_t item10Ready(PlayerPart5F8* m5F8) override;
    int32_t item11Ready(PlayerPart5F8* m5F8) override;
};

}  // namespace albw::player

#endif
