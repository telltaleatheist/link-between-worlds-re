// The sound library's side as the game's code reaches it (game/sound/sound_library.h).
#include "game/sound/sound_library.h"

#include "game/common/not_ported.h"

namespace albw {
namespace sound {

namespace {

// The library when none is set: each call stops the program at the library function it stands for.
class NoLibrary final : public SoundLibrary {
public:
    bool hasArchive(const Part10CAAC&) override { notPorted(0x0057F260); }
    uint32_t itemId(const Part10CAAC&, const char*) override { notPorted(0x0056D3E4); }
    void loadData(Part10CAAC&, uint32_t) override { notPorted(0x00495BD0); }
    int32_t saveHeapState(Part107C90&) override { notPorted(0x0041E1C4); }
    bool appendEffect(EffectBus&, int8_t, EffectHolder&) override { notPorted(0x0048CDCC); }
};

NoLibrary gNoLibrary;
SoundLibrary* gLibrary = &gNoLibrary;

}  // namespace

SoundLibrary& soundLibrary() { return *gLibrary; }

void setSoundLibrary(SoundLibrary* library) { gLibrary = library ? library : &gNoLibrary; }

}  // namespace sound
}  // namespace albw
