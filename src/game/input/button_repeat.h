// Button repeat settings, as upstream names the object (PadRepeat) beside the code that turns the stick into direction
// buttons (0x0048F4E4). Each starts from its address (USA build). The layout is only what this reads: a byte per button
// of the delay at +0xA8 and of the pulse at +0xC8, and the number of buttons at +0xF8.
#ifndef ALBW_GAME_INPUT_BUTTON_REPEAT_H
#define ALBW_GAME_INPUT_BUTTON_REPEAT_H

#include <cstdint>

namespace albw {

// 0x0048F4A4: for every button i below the count whose bit is set in `mask`, sets its delay and pulse. The bit is read
// by a register shift: buttons 32-255 never match, and from 256 the shift's amount wraps (only its low byte counts), so a
// count above 256 writes past the 32-byte tables, as the original does.
void set_button_repeat(uint8_t* self, uint32_t mask, uint8_t delay, uint8_t pulse);

}  // namespace albw

#endif
