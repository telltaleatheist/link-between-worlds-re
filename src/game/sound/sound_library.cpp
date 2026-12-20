// The sound library's side as the game's code reaches it (game/sound/sound_library.h).
#include "game/sound/sound_library.h"

#include "game/common/not_ported.h"

namespace albw {
namespace sound {

namespace {


NotPortedLibrary gNoLibrary;
SoundLibrary* gLibrary = &gNoLibrary;

}  // namespace

SoundLibrary& soundLibrary() { return *gLibrary; }

void setVolumeThrough(SoundHandle& handle, float volume, int32_t frames) {
    if (handle.sound)
        gLibrary->setVolume(*handle.sound, volume, frames);
}

void setSoundLibrary(SoundLibrary* library) { gLibrary = library ? library : &gNoLibrary; }

}  // namespace sound
}  // namespace albw
