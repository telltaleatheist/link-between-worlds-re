// What the game's sound code asks of NintendoWare's sound library (and nn::snd under it): the sound system and the archive
// player started, the sound archive opened, an item's id and label, a group's data loaded, the sound heap made and its
// state saved, an effect handed to an aux bus, the archive's sound players, and sounds started, asked about and stopped
// through their handles. On the 3DS these are the library's own
// objects; here the platform layer answers them (docs/sound.md, "The library's side").
#ifndef ALBW_GAME_SOUND_SOUND_LIBRARY_H
#define ALBW_GAME_SOUND_SOUND_LIBRARY_H

#include <cstdint>

#include "../../crt/arm_arith.h"
#include "game/common/not_ported.h"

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
class Part10C428;
struct Part10D3B0;
struct AmbientInfo;
class Part10CAAC;
struct DspDelayParameter;
struct DspReverbParameter;
struct SystemParams;

// One of the archive's sound players (nw::snd's SoundPlayer, 0x5C bytes on the 3DS): what the game reads and writes of
// it, as its constructor (0x00407FA4) leaves it. Each sound on it takes these at its update (0x0040D65C; docs/sound.md,
// "What a sound player does to its sounds").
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
    // 0x00407B38
    void set44(int32_t kind, float value) {
        m44 = kind;
        m48 = value;
    }
    void set50(uint32_t i, float value) { m50[i] = value; }   // 0x00407EF8
    float volume = 1.0f;   // +0x3C
    float m40 = 0.0f;      // +0x40: added to each sound's one-pole filter value (below 0: duller)
    int32_t m44 = -1;      // +0x44: the kind of a second filter, -1 for the sound's own; 2 takes the low notes away
    float m48 = 0.0f;      // +0x48: how much it takes away
    float m4C = 0.0f;      // +0x4C: added to what each sound sends to the speakers directly
    float m50[2] = {};     // +0x50, +0x54: added to what it sends to effect buses A and B
};

// A sound playing (nw::snd's BasicSound and the kinds made from it): the library's own object. The game reaches it only
// through a handle and the calls below.
class LibrarySound;

// nw::snd's SoundHandle (4 bytes on the 3DS): the sound it is attached to, or none. The library attaches it when a
// start succeeds and detaches it when the sound ends.
struct SoundHandle {
    // 0x0057D86C (nw::snd's SoundHandle::IsAttachedSound): whether it holds a sound.
    bool attached() const { return sound != nullptr; }

    LibrarySound* sound = nullptr;   // +0x00
};

// nw::snd's StreamSoundHandle (4 bytes): attached to a stream sound for as long as the game uses it.
struct StreamSoundHandle {
    LibrarySound* sound = nullptr;   // +0x00
};

// nw::snd's SoundStartable::StartInfo as 0x00258F5C and 0x00258CF4 fill it on their stacks (0x4C and 0x48 bytes kept
// for it). What each member means is nw::snd's and not checked; the members they leave as the stack had them are 0
// here.
struct SoundStartInfo {
    uint32_t m00 = 0;      // +0x00
    uint8_t m04 = 0;       // +0x04
    int32_t m08 = 0;       // +0x08
    // +0x0C the sound player's id (flag 2), +0x10 the priority (flag 4), +0x14 the actor player (flag 8), each in
    // place of the sound info's (0x0040A894)
    uint32_t m0C[3] = {};
    uint32_t m18 = 0;      // +0x18
    uint32_t m1C = 0;      // +0x1C
    int32_t m20 = 0;       // +0x20
    int32_t m24 = 0;       // +0x24
    int32_t m28 = 0;       // +0x28
    int32_t m2C = 0;       // +0x2C
    uint32_t m30 = 0;      // +0x30
    uint32_t m34 = 0;      // +0x34
    uint32_t m38 = 0;      // +0x38
    uint8_t m3C = 0;       // +0x3C
    uint8_t m3D = 0;       // +0x3D
    uint32_t m40 = 0;      // +0x40: not set
    uint32_t m44 = 0;      // +0x44
};

// A sound's 3D information in the archive (its optional value 8, 10 bytes; 0x0056B970 finds it, 0x0056CD54 copies it).
// What the 3D actor's start (0x00408628) does with each: the flags word and the ratio into the 3D parameters' +0x18
// and +0x24, the curve byte as 1 or 2 (any other as 1) into +0x28, the last byte into +0x29. Their meanings are
// nw::snd's and not checked.
struct Sound3DInfo {
    uint32_t flags = 0;     // +0x00
    float ratio = 0.0f;     // +0x04
    uint8_t curve = 0;      // +0x08
    uint8_t m09 = 0;        // +0x09
};

// What nw::snd's archive player is set up with (0x00409DE4's second argument, 0x24 bytes on the 3DS), built by 0x0048EBE8.
// What 0x0056A1A4 reads about a stream (nw::snd's StreamSoundDataInfo, as far as the game reads it: a byte and three
// words). The game takes +0x00 for whether the stream loops and works out a point ten times +0x04 before +0x0C, no
// earlier than +0x08 (0x00257528): so +0x04 the sample rate, +0x08 and +0x0C the loop's start and end. Not checked
// against nw::snd.
struct StreamInfo {
    int8_t loop = 0;       // +0x00
    uint32_t m04 = 0;      // +0x04
    uint32_t m08 = 0;      // +0x08
    uint32_t m0C = 0;      // +0x0C
};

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
    // 0x0056CAD4 (from 0x00588154): the label (name) the archive gives item `id`, null when it has none.
    virtual const char* itemLabel(const Part10CAAC& data, uint32_t id) = 0;
    // 0x005699DC with 1 (from 0x00588194): the archive's word for the sound `id` read there (its second user parameter by
    // its shape: not checked); 0 when it has none.
    virtual uint32_t soundUserWord(const Part10CAAC& data, uint32_t id) = 0;
    // 0x00569884 (from 0x00588174) through 0x0056CDA0: the user parameter of the archive's sound `id` (its optional
    // value 31), 0xFFFFFFFF when the sound has none, 0 when `id` is not one of its sounds.
    virtual uint32_t soundUserParam(const Part10CAAC& data, uint32_t id) = 0;
    // 0x00495BD0 with (-1, 0, 0): the item's data loaded into the sound heap; false when it was not.
    virtual bool loadData(Part10CAAC& data, uint32_t id) = 0;
    // 0x0056BD28 on the data manager's +0x0C with -1: whether all the data of the archive's item with this name is loaded;
    // false when there is no such item.
    virtual bool dataLoaded(Part10CAAC& data, const char* name) = 0;
    // 0x0041E1C4 on the sound heap (the archive player's +0x144): its state saved, and the level it is at now.
    virtual int32_t saveHeapState(Part10B64C& player) = 0;
    // 0x0041E178 on the same heap: back to the state saved at `level`, what was loaded after it freed.
    virtual void loadHeapState(Part10B64C& player, int32_t level) = 0;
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
    // 0x004102BC: one of the 16 variables every sequence shares set to the value's low 16 bits, from the sound's next frame.
    virtual void writeGlobalVariable(int32_t variable, int32_t value) = 0;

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
    // 0x00407AF4 on the sound player: each of its sounds paused, or let go of its pause, over `frames` (0x0040DA3C).
    virtual void pauseAllSounds(SoundPlayer& player, bool pause, int32_t frames) = 0;
    // 0x00569F1C on the archive player (its +0x04): whether nw::snd's archive player holds an archive (its +0x04) that
    // is available (0x00569658).
    virtual bool playerAvailable(Part10B64C& player) = 0;
    // 0x0040C0CC on the archive player (its +0x04): nw::snd's archive player finished: its archive let go (+0x04 0),
    // each sound player's sounds stopped at once (0x00407AB8), and its players' count and array (+0x18, +0x1C) 0.
    virtual void finishPlayer(Part10B64C& player) = 0;
    // The sound heap's slot +0x04 (0x004945B0, its deleting destructor) on the player's +0x144: its memory (+0x24)
    // and then the heap object given back to the heap they were taken from.
    virtual void releaseSoundHeap(Part10B64C& player) = 0;
    // 0x0040855C: nw::snd's sound system finished (nothing when it was not started).
    virtual void finishSystem() = 0;
    // 0x003D2F98 (the framework part's slot +0x40): nn::snd finished.
    virtual void finishSnd() = 0;
    // 0x00412E98: the effects on aux bus `bus` (0 is A, 1 is B) cleared over `frames`.
    virtual void clearEffect(int32_t bus, int32_t frames) = 0;

    // 0x00408458 (nw::snd's SoundSystem::IsInitialized by its shape: not checked): whether the sound system runs.
    virtual bool systemStarted() = 0;
    // 0x0056D50C on nw::snd's sound thread: whether aux bus `bus` (0 is A, 1 is B) has no effect and none fading out.
    virtual bool effectBusFree(int32_t bus) = 0;
    // 0x0040BE08 on the archive player (its +0x04), nw::snd's SoundArchivePlayer::Update: once a frame.
    virtual void updatePlayer(Part10B64C& player) = 0;

    // 0x00412868: the actor player's limit (its +0x0C) set to `limit`; while it holds more sounds than that, the one of
    // lowest priority (the first of them) shuts down.
    virtual void setActorPlayerLimit(Part10D3B0& player, int32_t limit) = 0;
    // 0x004090E0 (the actor's virtual +8): the archive's sound `id` set up on `actor` and attached to `handle`, with
    // `info` or none. 0 when it was; otherwise nw::snd's reason. startSound is the same call followed by
    // startPrepared, so this is taken to be nw::snd's SoundStartable::PrepareSound (the name is not checked).
    virtual uint8_t prepareSound(Part10C428& actor, SoundHandle& handle, uint32_t id, const SoundStartInfo* info) = 0;
    // 0x004090A0 (nw::snd's SoundStartable::StartSound by the same reading): prepareSound, then, when it succeeded and
    // `handle` holds a sound, startPrepared on it. The same answer.
    virtual uint8_t startSound(Part10C428& actor, SoundHandle& handle, uint32_t id, const SoundStartInfo* info) = 0;
    // 0x00409100 (nw::snd's SoundStartable::HoldSound by its shape: not checked), with no start info: when `handle`
    // holds the sound `id`, its auto-stop count set to 1 (0x0040D9C8); otherwise the sound prepared on `actor`
    // (`actor`'s virtual +8, as prepareSound, with its hold flag set) and, when it was, started (0x0040D80C) and its
    // auto-stop count set to 1. 0, or nw::snd's reason. `actor` is read only when the sound has to be prepared.
    virtual uint8_t holdSound(Part10C428* actor, SoundHandle& handle, uint32_t id) = 0;
    // 0x0040D80C: the sound's byte +0x94 set (nw::snd's BasicSound::StartPrepared by the reading above: not checked).
    virtual void startPrepared(LibrarySound& sound) = 0;
    // 0x0040D864: a command of kind 0x0B queued to nw::snd's sound thread for the sound (the sound's virtual +0x20's
    // answer and `value` in it). What it does is not checked.
    virtual void soundCommand0B(LibrarySound& sound, uint8_t value) = 0;
    // 0x0040D5F4: a command of kind 0x0A queued to nw::snd's sound thread for the sound, with `value`. The start sends
    // the sound info's byte after the one 0x00412C0C takes (0x0040B1F0), and the 3D actor's start sends 3 after it;
    // by that place it is the pan curve, which is not checked.
    virtual void soundCommand0A(LibrarySound& sound, uint8_t value) = 0;
    // 0x0040A7EC: nw::snd's set-up of the archive's sound `id` through `actor` (docs/sound.md, "Priority and the
    // limits"), with the ambient information of a 3D start or none, and the hold flag. 0 or nw::snd's reason.
    virtual uint8_t setupSound(Part10C428& actor, SoundHandle& handle, uint32_t id, const AmbientInfo* ambient,
                               bool hold, const SoundStartInfo* info) = 0;
    // 0x005697E0 on the archive the archive player holds (`player`'s +0x04's +0x04): the sound `id`'s 3D information,
    // false when it has none or `id` is not one of its sounds. With the archive's +0x08 object set and enabled, the
    // original then passes the information to that object's slot +0x2C as well; nothing here has one (not checked
    // that the game never sets it).
    virtual bool sound3DInfo(Part10B64C& player, uint32_t id, Sound3DInfo* out) = 0;
    // 0x00569884 on the same archive: soundUserParam's answer for `id`.
    virtual uint32_t soundUserParamOf(Part10B64C& player, uint32_t id) = 0;
    // 0x0040E1B0: the sound's float at +0xDC + 4 * `index` set. What it is is not checked.
    virtual void setSoundDC(LibrarySound& sound, uint32_t index, float value) = 0;
    // 0x0040D9C8: the sound's auto-stop count (+0xA0) set to `frames`, and its byte +0x96 to whether that is above 0
    // (nw::snd's BasicSound::SetAutoStopCounter by its shape: not checked).
    virtual void setAutoStop(LibrarySound& sound, int32_t frames) = 0;
    // 0x0040D5E4: the sound's float +0xD0 set. What it is is not checked.
    virtual void setSoundD0(LibrarySound& sound, float value) = 0;
    // 0x0040D5EC: the sound's float +0xD8 set. What it is is not checked.
    virtual void setSoundD8(LibrarySound& sound, float value) = 0;
    // The float at +0x30 + `offset` of the sound (nw::snd's; 0x00257A68 reads +0x38 and +0x3C). What they are is not
    // checked.
    virtual float soundPart30(const LibrarySound& sound, uint32_t offset) = 0;
    // 0x0056A138 (0x00111EA8 on its +0xB4): the sound's volume now, on its way or there.
    virtual float soundVolume(const LibrarySound& sound) = 0;
    // 0x0040DB44: the sound's float +0xC8, its own pan (0x0040D65C adds it to the pan).
    virtual void setSoundC8(LibrarySound& sound, float value) = 0;
    // 0x0040E1A8 (from 0x0048BD10): the sound's float +0xCC, its own pitch (0x0040D65C multiplies the pitch by it).
    virtual void setSoundCC(LibrarySound& sound, float value) = 0;
    // 0x00410260, between 0x0040C5C0 and 0x0040C58C (nw::snd's SequenceSoundHandle from a SoundHandle by their shape:
    // not checked): when the sound is a sequence, command 0x11 queued for it with `ratio`, which its player keeps at
    // +0x64 and multiplies the tempo by (0x0040FDA8). Nothing for another sound.
    virtual void setSequenceTempo(LibrarySound& sound, float ratio) = 0;
    // 0x0040D8C0: the sound's float +0xE4 set, added to its surround pan (0x0040D65C).
    virtual void setSoundE4(LibrarySound& sound, float value) = 0;
    // 0x0040DA3C (from 0x0048BCBC, nw::snd's SoundHandle::Pause by its shape: not checked): the sound paused when
    // `pause`, over `frames`.
    virtual void pauseSound(LibrarySound& sound, bool pause, int32_t frames) = 0;
    // 0x0056A120: whether the sound is paused, or fading to its pause (its +0x9D is 1 or 2).
    virtual bool soundPaused(const LibrarySound& sound) = 0;
    // 0x0056A10C: the frames left of the sound's fade to its pause, or back from it (0 once done, and with none).
    virtual int32_t pauseFramesLeft(const LibrarySound& sound) = 0;
    // 0x0056A1A4 (nw::snd's StreamSoundHandle::ReadStreamSoundDataInfo by its shape: not checked): what the stream
    // says about itself, once it has read it (its +0x98); false when it has not.
    virtual bool readStreamInfo(const StreamSoundHandle& handle, StreamInfo& info) = 0;
    // The sound's id (nw::snd's BasicSound +0xAC): the archive's item it was started from.
    virtual uint32_t soundId(const LibrarySound& sound) = 0;
    // The sound's virtual at +0x14, which 0x00258F5C asks before it starts another sound on the same handle: the
    // sound is stopped at once when it answers true. What nw::snd answers there is not checked.
    virtual bool soundVirtual14(LibrarySound& sound) = 0;
    // 0x001110BC (nw::snd's BasicSound::Stop, from 0x00110DDC): the sound stopped, faded out over `frames`.
    virtual void stopSound(LibrarySound& sound, int32_t frames) = 0;
    // 0x00409BC8 (nw::snd's StreamSoundHandle from a SoundHandle): `handle` attached to the sound `from` holds when it
    // is a stream sound; otherwise left with none.
    virtual void attachStream(StreamSoundHandle& handle, const SoundHandle& from) = 0;
    // 0x0040ECC8 (nw::snd's StreamSound::SetTrackVolume): the stream's tracks in `mask` moved to `volume` (below 0
    // taken as 0) over `frames`.
    virtual void setTrackVolume(LibrarySound& stream, uint32_t mask, float volume, int32_t frames) = 0;
    // 0x0040EBA8 and 0x0040EE34: the commands 0x2C and 0x2D queued for the stream's tracks in `mask` with `value`
    // (their +0x114, as setTrackVolume's). What they set is not checked.
    virtual void streamTrack2C(LibrarySound& stream, uint32_t mask, float value) = 0;
    virtual void streamTrack2D(LibrarySound& stream, uint32_t mask, float value) = 0;
    // 0x00409B8C (nw::snd's StreamSoundHandle::DetachSound): `handle` left with none.
    virtual void detachStream(StreamSoundHandle& handle) = 0;
    // 0x0040E1BC (from 0x0048BD2C, nw::snd's SoundHandle::SetVolume by its shape: not checked): the sound's volume
    // moved to `volume` (below 0 taken as 0) over `frames`.
    virtual void setVolume(LibrarySound& sound, float volume, int32_t frames) = 0;
    // 0x0056A1C0 (nw::snd's StreamSoundHandle::GetPlaySamplePosition by its shape: not checked): where the stream is
    // playing, in samples; 0 before it has read its info (its +0x98), -1 when it cannot tell.
    virtual int32_t streamPosition(const LibrarySound& stream) = 0;

    // 0x00408F50 on the 3D manager with the archive: its work memory's size.
    virtual uint32_t sound3DWorkSize(Part10C51C& manager) = 0;
    // 0x00408EC4: the 3D manager started in that memory. False when refused.
    virtual bool startSound3D(Part10C51C& manager, void* work, uint32_t size) = 0;
    // 0x00409008: the 3D manager finished.
    virtual void finishSound3D(Part10C51C& manager) = 0;
};

// The library when none is set: each call stops the program (noLibrary) at the library function it stands for.
// Tests derive from it and answer only what they reach.
class NotPortedLibrary : public SoundLibrary {
public:
    bool hasArchive(const Part10CAAC&) override { noLibrary(0x0057F260, "sound library"); }
    bool systemStarted() override { noLibrary(0x00408458, "sound library"); }
    bool effectBusFree(int32_t) override { noLibrary(0x0056D50C, "sound library"); }
    void updatePlayer(Part10B64C&) override { noLibrary(0x0040BE08, "sound library"); }
    uint32_t itemId(const Part10CAAC&, const char*) override { noLibrary(0x0056D3E4, "sound library"); }
    uint32_t soundPlayerId(const Part10CAAC&, uint32_t) override { noLibrary(0x00569710, "sound library"); }
    const char* itemLabel(const Part10CAAC&, uint32_t) override { noLibrary(0x0056CAD4, "sound library"); }
    uint32_t soundUserParam(const Part10CAAC&, uint32_t) override { noLibrary(0x00569884, "sound library"); }
    uint32_t soundUserWord(const Part10CAAC&, uint32_t) override { noLibrary(0x005699DC, "sound library"); }
    bool loadData(Part10CAAC&, uint32_t) override { noLibrary(0x00495BD0, "sound library"); }
    bool dataLoaded(Part10CAAC&, const char*) override { noLibrary(0x0056BD28, "sound library"); }
    int32_t saveHeapState(Part10B64C&) override { noLibrary(0x0041E1C4, "sound library"); }
    void loadHeapState(Part10B64C&, int32_t) override { noLibrary(0x0041E178, "sound library"); }
    bool appendDspReverb(int32_t, DspReverb&, const DspReverbParameter*) override {
        noLibrary(0x004082C8, "sound library");
    }
    bool appendDspDelay(int32_t, DspDelay&, const DspDelayParameter*) override {
        noLibrary(0x00408254, "sound library");
    }
    void openArchive(Part10CAAC&, uint8_t kind, const Archive1097A4&, sead::Heap*) override {
        noLibrary(kind == 1 ? 0x004959A8 : kind == 2 ? 0x00495B14 : 0x00495834, "sound library");
    }
    bool archiveAvailable(const Part10CAAC&) override { noLibrary(0x00569658, "sound library"); }
    uint32_t systemWorkSize(const SystemParams&) override { noLibrary(0x00408468, "sound library"); }
    void startSystem(const SystemParams&, void*, uint32_t) override { noLibrary(0x00408030, "sound library"); }
    uint32_t userWorkSize(const SystemParams&) override { noLibrary(0x0040854C, "sound library"); }
    void setUserWork(const SystemParams&, void*, uint32_t) override { noLibrary(0x004084F8, "sound library"); }
    void startSnd() override { noLibrary(0x003DE268, "sound library"); }
    void setMasterVolume(float) override { noLibrary(0x003DDB5C, "sound library"); }
    void snd003DE2D0(int32_t) override { noLibrary(0x003DE2D0, "sound library"); }
    int32_t sndOutputMode() override { noLibrary(0x003DE120, "sound library"); }
    void setOutputMode(int32_t) override { noLibrary(0x004102BC, "sound library"); }
    void writeGlobalVariable(int32_t, int32_t) override { noLibrary(0x004102BC, "sound library"); }
    uint32_t playerMemSize(Part10B64C&, bool) override { noLibrary(0x0056A0D0, "sound library"); }
    uint32_t streamBufferSize(Part10B64C&, bool, uint32_t) override { noLibrary(0x00569F3C, "sound library"); }
    uint32_t userAreaSize(Part10B64C&, bool, uint32_t) override { noLibrary(0x0056A0A0, "sound library"); }
    void setUpPlayer(Part10B64C&, const PlayerSetup&) override { noLibrary(0x00409DE4, "sound library"); }
    void makeSoundHeap(Part10B64C&, uint32_t, sead::Heap*) override { noLibrary(0x00495760, "sound library"); }
    void stopAllSounds(SoundPlayer&, int32_t) override { noLibrary(0x00407AB8, "sound library"); }
    void pauseAllSounds(SoundPlayer&, bool, int32_t) override { noLibrary(0x00407AF4, "sound library"); }
    bool playerAvailable(Part10B64C&) override { noLibrary(0x00569F1C, "sound library"); }
    void finishPlayer(Part10B64C&) override { noLibrary(0x0040C0CC, "sound library"); }
    void releaseSoundHeap(Part10B64C&) override { noLibrary(0x004945B0, "sound library"); }
    void finishSystem() override { noLibrary(0x0040855C, "sound library"); }
    void finishSnd() override { noLibrary(0x003D2F98, "sound library"); }
    void clearEffect(int32_t, int32_t) override { noLibrary(0x00412E98, "sound library"); }
    void setActorPlayerLimit(Part10D3B0&, int32_t) override { noLibrary(0x00412868, "sound library"); }
    uint8_t prepareSound(Part10C428&, SoundHandle&, uint32_t, const SoundStartInfo*) override {
        noLibrary(0x004090E0, "sound library");
    }
    uint8_t startSound(Part10C428&, SoundHandle&, uint32_t, const SoundStartInfo*) override {
        noLibrary(0x004090A0, "sound library");
    }
    uint8_t holdSound(Part10C428*, SoundHandle&, uint32_t) override { noLibrary(0x00409100, "sound library"); }
    // With no library no sound is started, so these have none to ask about: they stop at the set-up.
    uint32_t soundId(const LibrarySound&) override { noLibrary(0x004090E0, "sound library"); }
    bool soundVirtual14(LibrarySound&) override { noLibrary(0x004090E0, "sound library"); }
    void startPrepared(LibrarySound&) override { noLibrary(0x0040D80C, "sound library"); }
    void soundCommand0B(LibrarySound&, uint8_t) override { noLibrary(0x0040D864, "sound library"); }
    void soundCommand0A(LibrarySound&, uint8_t) override { noLibrary(0x0040D5F4, "sound library"); }
    uint8_t setupSound(Part10C428&, SoundHandle&, uint32_t, const AmbientInfo*, bool, const SoundStartInfo*) override {
        noLibrary(0x0040A7EC, "sound library");
    }
    bool sound3DInfo(Part10B64C&, uint32_t, Sound3DInfo*) override { noLibrary(0x005697E0, "sound library"); }
    uint32_t soundUserParamOf(Part10B64C&, uint32_t) override { noLibrary(0x00569884, "sound library"); }
    float soundVolume(const LibrarySound&) override { noLibrary(0x0056A138, "sound library"); }
    void setSoundC8(LibrarySound&, float) override { noLibrary(0x0040DB44, "sound library"); }
    void setSoundCC(LibrarySound&, float) override { noLibrary(0x0040E1A8, "sound library"); }
    void setSequenceTempo(LibrarySound&, float) override { noLibrary(0x00410260, "sound library"); }
    void setSoundE4(LibrarySound&, float) override { noLibrary(0x0040D8C0, "sound library"); }
    void setSoundD8(LibrarySound&, float) override { noLibrary(0x0040D5EC, "sound library"); }
    void setSoundDC(LibrarySound&, uint32_t, float) override { noLibrary(0x0040E1B0, "sound library"); }
    void setAutoStop(LibrarySound&, int32_t) override { noLibrary(0x0040D9C8, "sound library"); }
    void setSoundD0(LibrarySound&, float) override { noLibrary(0x0040D5E4, "sound library"); }
    float soundPart30(const LibrarySound&, uint32_t) override { noLibrary(0x001E007C, "sound library"); }
    void pauseSound(LibrarySound&, bool, int32_t) override { noLibrary(0x0040DA3C, "sound library"); }
    bool soundPaused(const LibrarySound&) override { noLibrary(0x0056A120, "sound library"); }
    int32_t pauseFramesLeft(const LibrarySound&) override { noLibrary(0x0056A10C, "sound library"); }
    bool readStreamInfo(const StreamSoundHandle&, StreamInfo&) override { noLibrary(0x0056A1A4, "sound library"); }
    void stopSound(LibrarySound&, int32_t) override { noLibrary(0x001110BC, "sound library"); }
    void attachStream(StreamSoundHandle&, const SoundHandle&) override { noLibrary(0x00409BC8, "sound library"); }
    void setTrackVolume(LibrarySound&, uint32_t, float, int32_t) override { noLibrary(0x0040ECC8, "sound library"); }
    void detachStream(StreamSoundHandle&) override { noLibrary(0x00409B8C, "sound library"); }
    void streamTrack2C(LibrarySound&, uint32_t, float) override { noLibrary(0x0040EBA8, "sound library"); }
    void streamTrack2D(LibrarySound&, uint32_t, float) override { noLibrary(0x0040EE34, "sound library"); }
    void setVolume(LibrarySound&, float, int32_t) override { noLibrary(0x0040E1BC, "sound library"); }
    int32_t streamPosition(const LibrarySound&) override { noLibrary(0x0056A1C0, "sound library"); }
    uint32_t sound3DWorkSize(Part10C51C&) override { noLibrary(0x00408F50, "sound library"); }
    bool startSound3D(Part10C51C&, void*, uint32_t) override { noLibrary(0x00408EC4, "sound library"); }
    void finishSound3D(Part10C51C&) override { noLibrary(0x00409008, "sound library"); }
};

// The library the game's code calls, set by the platform layer (or a test). With none set, a call stops the program as
// not ported.
SoundLibrary& soundLibrary();
// 0x0048BD2C (nw::snd's SoundHandle::SetVolume by its shape: not checked): the sound the handle holds given `volume`
// over `frames` (0x0040E1BC); nothing when it holds none.
void setVolumeThrough(SoundHandle& handle, float volume, int32_t frames);
void setSoundLibrary(SoundLibrary* library);

}  // namespace sound
}  // namespace albw

#endif
