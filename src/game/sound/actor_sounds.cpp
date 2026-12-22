// What an actor does each frame to the sound objects it has made (actor_sounds.h), decompiled by hand.
#include "game/sound/actor_sounds.h"

#include "game/common/not_ported.h"
#include "game/sound/sound_system.h"

namespace albw {
namespace sound {

// 0x0019A778
void pauseSounds(Entry109994& sounds) {
    if (sounds.m48 != 0)
        return;
    if (hasSounds(sounds))
        for (sead::ListNode* n = sounds.list28.front(); n != sounds.list28.end(); n = n->next) {
            Entry109A64& entry = *Entry109A64::entryOf(n);
            const uint32_t id = entry.soundId();
            if (!SoundSystem::sInstance)   // FIX (A): docs/fixes.md
                originalFaults(0x0058822C, "no sound system: a sound's user parameter read through null");
            if (SoundSystem::sInstance->soundUserParamHas(id, 0x04000000) || entry.m10C != 0)
                continue;
            LibrarySound* const sound = entry.handle->sound;
            if (!sound || !soundLibrary().soundPaused(*sound))
                entry.pause(1);
        }
    sounds.m48 = 1;
}

// 0x0019A9DC
void unpauseSounds(Entry109994& sounds) {
    if (sounds.m48 == 0)
        return;
    if (hasSounds(sounds))
        for (sead::ListNode* n = sounds.list28.front(); n != sounds.list28.end(); n = n->next)
            Entry109A64::entryOf(n)->unpause(5);
    sounds.m48 = 0;
}

}  // namespace sound
}  // namespace albw
