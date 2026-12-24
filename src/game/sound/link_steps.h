// Link's footsteps and the sounds that change with the ground under him (docs/link.md, "As he stands and walks"),
// decompiled by hand.
#ifndef ALBW_GAME_SOUND_LINK_STEPS_H
#define ALBW_GAME_SOUND_LINK_STEPS_H

#include "game/sead/safe_string.h"

namespace albw {
namespace sound {

class SoundSystem;

// 0x004EBC10: with Link there, `name` made `name`_<the ground he stands on> when the archive has a sound of that name.
// Whether it was.
bool namedByGround(SoundSystem& sound, sead::FixedSafeString<64>& name);
// 0x004EB78C: a footstep of Link's, one of three versions, never the one before; `rate` is the walking motion's.
void footstep(SoundSystem& sound, float rate);

// 0x004EA868, which starts the step's sound and is not ported: `name` is the record it is given.
extern void (*g_startStep)(SoundSystem& sound, const sead::FixedSafeString<64>& name, float rate);

}  // namespace sound
}  // namespace albw

#endif
