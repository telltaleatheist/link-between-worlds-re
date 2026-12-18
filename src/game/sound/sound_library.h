// What the game's sound code asks of NintendoWare's sound library (and nn::snd under it): the sound system and the archive
// player started, the sound archive opened, an item's id by its name, a group's data loaded, the sound heap made and its
// state saved, an effect handed to an aux bus, and the archive's sound players. On the 3DS these are the library's own
// objects; here the platform layer answers them (docs/sound.md, "The library's side").
#ifndef ALBW_GAME_SOUND_SOUND_LIBRARY_H
#define ALBW_GAME_SOUND_SOUND_LIBRARY_H

#include <cstdint>

#include "../../crt/arm_arith.h"

namespace sead {
class Heap;
}

namespace albw {
namespace sound {

class Archive1097A4;
class DspDelay;
class DspReverb;
class Part10B64C;
class Part10C51C;
class Part10CAAC;
struct DspDelayParameter;
struct DspReverbParameter;
struct SystemParams;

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

// What nw::snd's archive player is set up with (0x00409DE4's second argument, 0x24 bytes on the 3DS), built by 0x0048EBE8.
struct PlayerSetup {
    bool archive;          // +0x00: the open archive (0x0057F260's answer), or none
    Part10CAAC* data;      // +0x04: the archive player's data manager
    void* streamBuffer;    // +0x08
    uint32_t streamSize;   // +0x0C
    void* playerBuffer;    // +0x10
    uint32_t playerSize;   // +0x14
    void* userBuffer;      // +0x18
    uint32_t userSize;     // +0x1C
    uint32_t m1C;          // +0x20: the archive holder's +0x1C
};

// Everything here is NintendoWare's (nw::snd) or the SDK's (nn::snd) on the 3DS. The archive, the archive player's
// library side, the sound heap and the sound system are the library's objects; "the archive" below is the one open in
// the data manager (0x0057F260's answer), which the original passes along and the library here keeps itself.
class SoundLibrary {
public:
    virtual ~SoundLibrary() = default;
    // 0x0057F260: whether the data manager holds an open archive (its +0x220, of one of the three archive kinds).
    virtual bool hasArchive(const Part10CAAC& data) = 0;
    // 0x0056D3E4: the id of the archive's item with this name (its type in the top byte), 0xFFFFFFFF when none.
    virtual uint32_t itemId(const Part10CAAC& data, const char* name) = 0;
    // 0x00569710 (from 0x005883B0) through 0x0056CC94: the player id of the archive's sound `id` (the word at +4 of its
    // info), 0xFFFFFFFF when `id` is not one of its sounds.
    virtual uint32_t soundPlayerId(const Part10CAAC& data, uint32_t id) = 0;
    // 0x00569884 (from 0x00588174) through 0x0056CDA0: the user parameter of the archive's sound `id` (its optional
    // value 31), 0xFFFFFFFF when the sound has none, 0 when `id` is not one of its sounds.
    virtual uint32_t soundUserParam(const Part10CAAC& data, uint32_t id) = 0;
    // 0x00495BD0 with (-1, 0, 0): the item's data loaded into the sound heap. Its answer is not used.
    virtual void loadData(Part10CAAC& data, uint32_t id) = 0;
    // 0x0041E1C4 on the sound heap (the archive player's +0x144): its state saved, and the level it is at now.
    virtual int32_t saveHeapState(Part10B64C& player) = 0;
    // nw::snd's SoundSystem::AppendEffect for the DSP reverb (0x004082C8) and delay (0x00408254), on aux bus A (0) or
    // B (1). False when refused.
    virtual bool appendDspReverb(int32_t bus, DspReverb& effect, const DspReverbParameter* param) = 0;
    virtual bool appendDspDelay(int32_t bus, DspDelay& effect, const DspDelayParameter* param) = 0;

    // The sound archive opened in the data manager from the holder (its answer is not used): kind 1 (0x004959A8) and
    // kind 3 (0x00495834) by its path (+0x20), kind 2 (0x00495B14) from its memory (+0x28). Memory from `heap`.
    virtual void openArchive(Part10CAAC& data, uint8_t kind, const Archive1097A4& holder, sead::Heap* heap) = 0;
    // 0x00569658 on the open archive: whether it is available (its +0x04 set).
    virtual bool archiveAvailable(const Part10CAAC& data) = 0;

    // 0x00408468: the work memory nw::snd's sound system needs for these parameters.
    virtual uint32_t systemWorkSize(const SystemParams& params) = 0;
    // 0x00408030: nw::snd's sound system started in that memory.
    virtual void startSystem(const SystemParams& params, void* work, uint32_t size) = 0;
    // 0x0040854C: the user work memory for these parameters.
    virtual uint32_t userWorkSize(const SystemParams& params) = 0;
    // 0x004084F8: that memory handed over.
    virtual void setUserWork(const SystemParams& params, void* work, uint32_t size) = 0;
    // 0x003DE268 (the framework part's slot +0x3C): nn::snd started.
    virtual void startSnd() = 0;
    // 0x003DDB5C: nn::snd's master volume.
    virtual void setMasterVolume(float volume) = 0;
    // 0x003DE2D0 with its one argument (0 from the game). What it sets is not checked.
    virtual void snd003DE2D0(int32_t value) = 0;
    // 0x003DE120: nn::snd's output mode (0, 1 or 2 are the ones the game passes on).
    virtual int32_t sndOutputMode() = 0;
    // 0x004102BC with (0, mode): nw::snd's output mode.
    virtual void setOutputMode(int32_t mode) = 0;

    // 0x0056A0D0 on the archive player (its +0x04) with the archive: the memory nw::snd's archive player needs.
    virtual uint32_t playerMemSize(Part10B64C& player, bool archive) = 0;
    // 0x00569F3C with the archive and the holder's +0x1C: the stream buffer's size.
    virtual uint32_t streamBufferSize(Part10B64C& player, bool archive, uint32_t m1C) = 0;
    // 0x0056A0A0 with the archive and `size` (the holder's +0x18 rounded up to 0x20): the user area's size.
    virtual uint32_t userAreaSize(Part10B64C& player, bool archive, uint32_t size) = 0;
    // 0x00409DE4: nw::snd's archive player set up. Its answer is not used.
    virtual void setUpPlayer(Part10B64C& player, const PlayerSetup& setup) = 0;
    // 0x00495760: the sound heap of `size` bytes made in `heap` and kept at the player's +0x144.
    virtual void makeSoundHeap(Part10B64C& player, uint32_t size, sead::Heap* heap) = 0;
    // 0x00407AB8 on the sound player: its sounds stopped with `frames` of fade.
    virtual void stopAllSounds(SoundPlayer& player, int32_t frames) = 0;

    // 0x00408F50 on the 3D manager with the archive: its work memory's size.
    virtual uint32_t sound3DWorkSize(Part10C51C& manager) = 0;
    // 0x00408EC4: the 3D manager started in that memory. False when refused.
    virtual bool startSound3D(Part10C51C& manager, void* work, uint32_t size) = 0;
};

// The library the game's code calls, set by the platform layer (or a test). With none set, a call stops the program as
// not ported.
SoundLibrary& soundLibrary();
void setSoundLibrary(SoundLibrary* library);

}  // namespace sound
}  // namespace albw

#endif
