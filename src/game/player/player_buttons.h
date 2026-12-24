// Link's button checks (0x0054C970 to 0x0054D12C) and his gauge's checks (0x005462AC to 0x0054640C), on the Player's
// +0x5FC and +0x5F8 parts. docs/link.md, "The button checks".
//
// The +0x5FC part's +0x14 is a sead::ControllerBase (a controller wrapper's +0x10, as sead lays a wrapper out: its
// addon's vtable and list node, then the base): "pressed" is its padTrig (+0x00, pressed this frame) and "held" its
// padHold (+0x10C). An item's button is the bit 0x0054CE64 answers: 0x10 for the item in the Player's first slot
// (+0x6A5), 8 for the second (+0x6B1), none otherwise. Items by number as their kinds use them: 3 the boomerang, 4 the
// bow, 6 the hammer, 7 the Sand Rod, 8 the Fire Rod, 9 the Ice Rod, 10 the Tornado Rod, 11 the hookshot; the rest not
// checked.
#ifndef ALBW_GAME_PLAYER_PLAYER_BUTTONS_H
#define ALBW_GAME_PLAYER_PLAYER_BUTTONS_H

#include <cstdint>

namespace albw::player {

class PlayerPart5F8;
class PlayerPart5FC;
class Player;

// 0x0054CE64: the button of the item `item`: 0x10 when it is in the first slot, else 8 when in the second, else 0.
uint32_t itemButton(const PlayerPart5FC* part, int32_t item);

// The item's button pressed this frame (0x0054CE64's bit in padTrig), one function per item.
int32_t item2Pressed(const PlayerPart5FC* part);    // 0x0054CD04
int32_t item3Pressed(const PlayerPart5FC* part);    // 0x0054CE94
int32_t item4Pressed(const PlayerPart5FC* part);    // 0x0054CA88
int32_t item5Pressed(const PlayerPart5FC* part);    // 0x0054CF70
int32_t item6Pressed(const PlayerPart5FC* part);    // 0x0054CB88
int32_t item7Pressed(const PlayerPart5FC* part);    // 0x0054CC78
int32_t item8Pressed(const PlayerPart5FC* part);    // 0x0054CD30
int32_t item9Pressed(const PlayerPart5FC* part);    // 0x0054CC00
int32_t item10Pressed(const PlayerPart5FC* part);   // 0x0054CCA4
int32_t item11Pressed(const PlayerPart5FC* part);   // 0x0054CE38
int32_t item12Pressed(const PlayerPart5FC* part);   // 0x0054CFC8
int32_t item13Pressed(const PlayerPart5FC* part);   // 0x0054CF9C
int32_t item14Pressed(const PlayerPart5FC* part);   // 0x0054D020
int32_t item16Pressed(const PlayerPart5FC* part);   // 0x0054CB5C
int32_t item17Pressed(const PlayerPart5FC* part);   // 0x0054CD5C
// 0x0054CCD0: the bottle `bottle`'s button (item 0x12 + bottle, cut to a signed byte) pressed this frame.
int32_t bottlePressed(const PlayerPart5FC* part, int32_t bottle);
// 0x0054CA0C: padTrig against item 1's button with 0x4000 added. The add is an `orrs`, so the "no button" test after
// it never holds: bit 0x4000 counts whether item 1 is in a slot or not.
int32_t item1OrBit14Pressed(const PlayerPart5FC* part);

// The item's button let go: it has a bit, the bit is not in padHold, and the engine's +0x23 is clear.
int32_t item4Up(const PlayerPart5FC* part);   // 0x0054CA3C
int32_t item5Up(const PlayerPart5FC* part);   // 0x0054CF24
int32_t item6Up(const PlayerPart5FC* part);   // 0x0054CD88
int32_t item7Up(const PlayerPart5FC* part);   // 0x0054CC2C
int32_t item8Up(const PlayerPart5FC* part);   // 0x0054CAB4
int32_t item9Up(const PlayerPart5FC* part);   // 0x0054CBB4
// The same, and the object at 0x0070B728 busy with nothing (its +0x44 null).
int32_t item10Up(const PlayerPart5FC* part);   // 0x0054CEC0
int32_t item11Up(const PlayerPart5FC* part);   // 0x0054CDD4
// 0x0054CFF4: the hammer's (6) button held.
int32_t item6Held(const PlayerPart5FC* part);

// Fixed bits.
int32_t dashHeld(const PlayerPart5FC* part);            // 0x0054C970: padHold's 0x2000
int32_t dashPressed(const PlayerPart5FC* part);         // 0x0054C984: padTrig's 0x2000
int32_t shieldPressed(const PlayerPart5FC* part);       // 0x0054C9CC: padHold has 0x4000 and not 0x2000
int32_t slotOrBit1Pressed(const PlayerPart5FC* part);   // 0x0054C9F0: padTrig has 0x10, 8 or 2
int32_t slot2Pressed(const PlayerPart5FC* part);        // 0x0054D108: padTrig's 8
int32_t slot1Pressed(const PlayerPart5FC* part);        // 0x0054D11C: padTrig's 0x10

// 0x0054C998: the way the stick is pushed as the camera stands, or `fallback` when it is not pushed.
uint32_t stickWay(const PlayerPart5FC* part, uint32_t fallback);

// 0x0054CB00 (only 0x005466E8 calls it): without padTrig's bit 2, `way` = `fallback` and -1. With it, 0 and `way` =
// `fallback`, or, when the Player's +0x5B0 is 1.0 (as a word) and the part's +0x24 is above 0, the part's +0x2C plus
// the word at 0x00710DBC. The original is given the action's +0x40, the Player's +0x5AC, and reads its +4.
int32_t bit1PressedWay(const PlayerPart5FC* part, uint32_t* way, uint32_t fallback, const Player* player);

// The gauge's checks: twelve functions of the same code but one, each the +0x5F8 part's +0x10 at least 0.0 (a NaN is
// not). 0x005462EC (above 0.0) is aboveZero, in action_wait.
int32_t item2Ready(const PlayerPart5F8* part);    // 0x005462AC
int32_t item6Ready(const PlayerPart5F8* part);    // 0x005462CC
int32_t item4Ready(const PlayerPart5F8* part);    // 0x0054630C
int32_t item10Ready(const PlayerPart5F8* part);   // 0x0054632C
int32_t item8Ready(const PlayerPart5F8* part);    // 0x0054634C
int32_t gaugeReady36C(const PlayerPart5F8* part); // 0x0054636C (only 0x003ABB24 calls it)
int32_t item9Ready(const PlayerPart5F8* part);    // 0x0054638C
int32_t item7Ready(const PlayerPart5F8* part);    // 0x005463AC
int32_t item11Ready(const PlayerPart5F8* part);   // 0x005463CC
int32_t item3Ready(const PlayerPart5F8* part);    // 0x005463EC
int32_t item5Ready(const PlayerPart5F8* part);    // 0x0054640C

}  // namespace albw::player

#endif
