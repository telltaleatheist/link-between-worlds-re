// The ground under a walker told to the sound. docs/sound.md, "The ground under his feet".
#ifndef ALBW_GAME_SOUND_GROUND_SOUND_H
#define ALBW_GAME_SOUND_GROUND_SOUND_H

#include <cstdint>

namespace albw {
namespace sound {

// 0x004EAA74: the kind of ground, kept by the sound library for every sequence to read (its shared variable 1). 0 is not told.
void groundSound(int32_t kind);

}  // namespace sound
}  // namespace albw

#endif
