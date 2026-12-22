// What an actor does each frame to the sound objects it has made (sound_parts.h's Entry109994).
#ifndef ALBW_GAME_SOUND_ACTOR_SOUNDS_H
#define ALBW_GAME_SOUND_ACTOR_SOUNDS_H

#include "game/sound/sound_parts.h"

namespace albw {
namespace sound {

inline bool hasSounds(const Entry109994& sounds) { return sounds.list28.count != 0; }   // 0x0052781C
// 0x0019A778: unless it is paused already (+0x48), each of its sounds paused over a frame, but for one whose user parameter
// has 0x04000000 and one paused already; then it is paused.
void pauseSounds(Entry109994& sounds);
void unpauseSounds(Entry109994& sounds);   // 0x0019A9DC: each let go of its pause over 5 frames, when it is paused

}  // namespace sound
}  // namespace albw

#endif
