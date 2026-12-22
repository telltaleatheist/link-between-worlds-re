// What the frame asks of the GPU's memory manager between one picture and the next (docs/native-objects.md, "The end of a
// frame"): the last frame's records waited for, its block emptied, its pictures given to the screens, and the screens'
// refresh waited for.
#ifndef ALBW_GAME_GRAPHICS_GPU_FRAME_H
#define ALBW_GAME_GRAPHICS_GPU_FRAME_H

#include <cstdint>

namespace albw {
namespace gpu {

// 0x006017F0: until the list block's records are processed (+0x11 clear). With a time limit (+0x178, in ticks) it ends
// once that has passed, calling the function at +0x170 when there is one.
void waitForList();
// 0x00601600: the list block's records no longer sent as they come (+0x12 clear); while they are being processed, the
// record before the next marked and +0x18 set.
void stopList();
// 0x005FF760: the current block emptied: its records cleared, its commands started over.
void resetBlock();
// 0x00601658: the active buffers given to their screens as the next pictures, 0x400 the top's, 0x401 the bottom's, 0x402
// both; in display mode 0x702 the top's with the right eye's.
void showPictures(uint32_t code);
// 0x0060188C: until a screen's vblank has been counted since the call: 0x400 the top's, 0x401 the bottom's, 0x402 both.
void waitForVBlank(uint32_t code);

}  // namespace gpu
}  // namespace albw

#endif
