// What the game's sound code asks of NintendoWare's sound library once the sound archive is open: an item's id by its
// name, a group's data loaded, the sound heap's state saved, an effect handed to an aux bus, and the archive's sound
// players. On the 3DS these are the library's own objects; here the platform layer answers them (docs/sound.md, "The
// library's side").
#ifndef ALBW_GAME_SOUND_SOUND_LIBRARY_H
#define ALBW_GAME_SOUND_SOUND_LIBRARY_H

#include <cstdint>

#include "../../crt/arm_arith.h"

namespace albw {
namespace sound {

class EffectBus;
class EffectHolder;
class Part107C90;
class Part10CAAC;

// One of the archive's sound players (nw::snd's SoundPlayer, 0x5C bytes on the 3DS): what the game reads and writes of it.
class SoundPlayer {
public:
    static constexpr uint32_t k3dsSize = 0x5C;
    // 0x00407F88 (src/game/common/float_leaves.cpp's set_nonnegative_3c on the 3DS layout): below 0 becomes 0; a NaN
    // and -0 are kept.
    void setVolume(float v) {
        if (albw_fcmp_lo(v, 0.0f))
            v = 0.0f;
        volume = v;
    }
    float volume = 1.0f;   // +0x3C
};

class SoundLibrary {
public:
    virtual ~SoundLibrary() = default;
    // 0x0057F260: whether the data manager holds an open archive (its +0x220, of one of the three archive kinds).
    virtual bool hasArchive(const Part10CAAC& data) = 0;
    // 0x0056D3E4: the id of the archive's item with this name (its type in the top byte), 0xFFFFFFFF when none.
    virtual uint32_t itemId(const Part10CAAC& data, const char* name) = 0;
    // 0x00495BD0 with (-1, 0, 0): the item's data loaded into the sound heap. Its answer is not used.
    virtual void loadData(Part10CAAC& data, uint32_t id) = 0;
    // 0x0041E1C4 on the sound heap (the archive player's +0x144): its state saved, and the level it is at now.
    virtual int32_t saveHeapState(Part107C90& player) = 0;
    // Slot +0x24 of the object at +0x14 of the bus's +0x04: the effect started on the bus. False when refused.
    virtual bool appendEffect(EffectBus& bus, int8_t busId, EffectHolder& holder) = 0;
};

// The library the game's code calls, set by the platform layer (or a test). With none set, a call stops the program as
// not ported.
SoundLibrary& soundLibrary();
void setSoundLibrary(SoundLibrary* library);

}  // namespace sound
}  // namespace albw

#endif
