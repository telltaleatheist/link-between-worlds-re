// Link's footsteps and the sounds that change with the ground under him (docs/link.md, "As he stands and walks"),
// decompiled by hand.
#ifndef ALBW_GAME_SOUND_LINK_STEPS_H
#define ALBW_GAME_SOUND_LINK_STEPS_H

#include "game/sead/safe_string.h"

namespace albw {
namespace sound {

class Part10A464;
class SoundSystem;

// 0x004EBC10: with Link there, `name` made `name`_<the ground he stands on> when the archive has a sound of that name.
// Whether it was.
bool namedByGround(SoundSystem& sound, sead::FixedSafeString<64>& name);
// 0x004EB78C: a footstep of Link's, one of three versions, never the one before; `rate` is the walking motion's.
void footstep(SoundSystem& sound, float rate);

// One of the three versions of a sound of his, `first` being the first of them, by chance and never `last`: how 0x004EB78C and 0x004EAF8C take one.
int32_t anotherVersion(uint32_t first, int32_t last);

// 0x004EA868 (step_sound.cpp): a step's sound started at Link, or with `shadow` at Shadow Link through its own sound player, and given to `record`. The
// faster the step, the louder, up to a rate of 2, and the higher; each up to a fifth softer and a tenth lower by chance. Whether it started.
bool startStep(SoundSystem& sound, const sead::SafeString& name, Part10A464* record, bool shadow, float rate);

}  // namespace sound
}  // namespace albw

#endif
