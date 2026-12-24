// The game's sound library on the PC: what nw::snd and nn::snd answered on the 3DS (src/game/sound/sound_library.h),
// answered over the player's own sound archive (Jack.bcsar, read with csar.h) and our mixer. docs/sound.md, "The
// library on the PC", has each answer and what it rests on; docs/fixes.md the departures.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "csar.h"
#include "game/sound/sound_library.h"
#include "sound_limits.h"
#include "sound_player.h"

namespace albw_audio {

namespace mixer {
class Mixer;
}

// The sound heap (nw::snd's SoundHeap over a frame heap, kept at the archive player's +0x144), as the game sees it: a
// stack of sections, each holding what was loaded after the state that made it.
class GameSoundHeap {
public:
    explicit GameSoundHeap(uint32_t size) : size_(size), sections_(1) {}
    // 0x0041E1C4 (0x0041DCAC): a new section; the level to come back to, the sections less one, or -1 with no room.
    int32_t saveState();
    // 0x0041E178 (0x0041DBD0): back to `level`: 0 empties the heap; any other drops the sections above it, then makes
    // one again, so the next save answers level + 1.
    void loadState(int32_t level);
    // An item's data loaded into the top section, `bytes` of the heap's room; false when it does not fit.
    bool load(uint32_t item, uint64_t bytes);

    uint32_t size() const { return size_; }
    uint64_t used() const;
    int32_t sections() const { return int32_t(sections_.size()); }
    // The items loaded, oldest first.
    std::vector<uint32_t> loaded() const;

private:
    struct Section {
        std::vector<uint32_t> items;
        uint64_t bytes = 0;
    };
    uint32_t size_;
    std::vector<Section> sections_;
};

class GameSoundLibrary final : public albw::sound::SoundLibrary {
public:
    // Reads a game file by the game's path ("rom:/..."): false when it is not there.
    using ReadFile = std::function<bool(const std::string& path, std::vector<uint8_t>* out)>;
    // `mixer` takes the aux effects and the master volume (null: none, a test); `startDevice` is called by the sound
    // system's start (the program opens its audio output there; may be empty).
    GameSoundLibrary(ReadFile read, mixer::Mixer* mixer, std::function<void()> startDevice);
    ~GameSoundLibrary() override;

    bool hasArchive(const albw::sound::Part10CAAC& data) override;
    uint32_t itemId(const albw::sound::Part10CAAC& data, const char* name) override;
    uint32_t soundPlayerId(const albw::sound::Part10CAAC& data, uint32_t id) override;
    uint32_t soundUserParam(const albw::sound::Part10CAAC& data, uint32_t id) override;
    uint32_t soundUserWord(const albw::sound::Part10CAAC& data, uint32_t id) override;
    const char* itemLabel(const albw::sound::Part10CAAC& data, uint32_t id) override;
    bool loadData(albw::sound::Part10CAAC& data, uint32_t id) override;
    bool dataLoaded(albw::sound::Part10CAAC& data, const char* name) override;
    int32_t saveHeapState(albw::sound::Part10B64C& player) override;
    void loadHeapState(albw::sound::Part10B64C& player, int32_t level) override;
    bool appendDspReverb(int32_t bus, albw::sound::DspReverb& effect,
                         const albw::sound::DspReverbParameter* param) override;
    bool appendDspDelay(int32_t bus, albw::sound::DspDelay& effect, const albw::sound::DspDelayParameter* param) override;
    void openArchive(albw::sound::Part10CAAC& data, uint8_t kind, const albw::sound::Archive1097A4& holder,
                     sead::Heap* heap) override;
    bool archiveAvailable(const albw::sound::Part10CAAC& data) override;
    uint32_t systemWorkSize(const albw::sound::SystemParams& params) override;
    void startSystem(const albw::sound::SystemParams& params, void* work, uint32_t size) override;
    uint32_t userWorkSize(const albw::sound::SystemParams& params) override;
    void setUserWork(const albw::sound::SystemParams& params, void* work, uint32_t size) override;
    void startSnd() override;
    void setMasterVolume(float volume) override;
    void snd003DE2D0(int32_t value) override;
    int32_t sndOutputMode() override;
    void setOutputMode(int32_t mode) override;
    void writeGlobalVariable(int32_t variable, int32_t value) override;
    uint32_t playerMemSize(albw::sound::Part10B64C& player, bool archive) override;
    uint32_t streamBufferSize(albw::sound::Part10B64C& player, bool archive, uint32_t m1C) override;
    uint32_t userAreaSize(albw::sound::Part10B64C& player, bool archive, uint32_t size) override;
    void setUpPlayer(albw::sound::Part10B64C& player, const albw::sound::PlayerSetup& setup) override;
    void makeSoundHeap(albw::sound::Part10B64C& player, uint32_t size, sead::Heap* heap) override;
    void stopAllSounds(albw::sound::SoundPlayer& player, int32_t frames) override;
    void pauseAllSounds(albw::sound::SoundPlayer& player, bool pause, int32_t frames) override;
    bool playerAvailable(albw::sound::Part10B64C& player) override;
    void finishPlayer(albw::sound::Part10B64C& player) override;
    void releaseSoundHeap(albw::sound::Part10B64C& player) override;
    void finishSystem() override {}
    void finishSnd() override {}
    void clearEffect(int32_t bus, int32_t frames) override;
    bool systemStarted() override { return systemStarted_; }
    // An effect cleared here is gone at once, so only one still set keeps a bus.
    bool effectBusFree(int32_t bus) override;
    void updatePlayer(albw::sound::Part10B64C&) override { update(); }
    uint8_t prepareSound(albw::sound::Part10C428& actor, albw::sound::SoundHandle& handle, uint32_t id,
                         const albw::sound::SoundStartInfo* info) override;
    uint8_t startSound(albw::sound::Part10C428& actor, albw::sound::SoundHandle& handle, uint32_t id,
                       const albw::sound::SoundStartInfo* info) override;
    uint8_t holdSound(albw::sound::Part10C428* actor, albw::sound::SoundHandle& handle, uint32_t id) override;
    void setActorPlayerLimit(albw::sound::Part10D3B0& player, int32_t limit) override;
    void startPrepared(albw::sound::LibrarySound& sound) override;
    void soundCommand0B(albw::sound::LibrarySound& sound, uint8_t value) override;
    void soundCommand0A(albw::sound::LibrarySound& sound, uint8_t value) override;
    uint8_t setupSound(albw::sound::Part10C428& actor, albw::sound::SoundHandle& handle, uint32_t id,
                       const albw::sound::AmbientInfo* ambient, bool hold,
                       const albw::sound::SoundStartInfo* info) override;
    bool sound3DInfo(albw::sound::Part10B64C& player, uint32_t id, albw::sound::Sound3DInfo* out) override;
    uint32_t soundUserParamOf(albw::sound::Part10B64C& player, uint32_t id) override;
    // The start's priority (docs/sound.md, "A 3D sound's start priority"): `base` one less for a hold, the ambient
    // information's priority for `id` added (0 with none), held to 0..127. The base after the hold and the ambient
    // priority are handed back as the sound keeps them (+0x99, +0x50).
    static int32_t startPriority(int32_t base, bool hold, const albw::sound::AmbientInfo* ambient, uint32_t id,
                                 int32_t* heldBase, int32_t* ambientOut);
    // The command 0x0A byte the sound was last given (for the tests).
    uint8_t soundCommand0AByte(const albw::sound::LibrarySound& sound) const;
    float soundVolume(const albw::sound::LibrarySound& sound) override;
    void setSoundC8(albw::sound::LibrarySound& sound, float value) override;
    void setSoundCC(albw::sound::LibrarySound& sound, float value) override;
    void setSequenceTempo(albw::sound::LibrarySound& sound, float ratio) override;
    void setSoundE4(albw::sound::LibrarySound& sound, float value) override;
    void setSoundD8(albw::sound::LibrarySound& sound, float value) override;
    void setSoundDC(albw::sound::LibrarySound& sound, uint32_t index, float value) override;
    void setAutoStop(albw::sound::LibrarySound& sound, int32_t frames) override;
    void setSoundD0(albw::sound::LibrarySound& sound, float value) override;
    float soundPart30(const albw::sound::LibrarySound& sound, uint32_t offset) override;
    void pauseSound(albw::sound::LibrarySound& sound, bool pause, int32_t frames) override;
    bool soundPaused(const albw::sound::LibrarySound& sound) override;
    int32_t pauseFramesLeft(const albw::sound::LibrarySound& sound) override;
    bool readStreamInfo(const albw::sound::StreamSoundHandle& handle, albw::sound::StreamInfo& info) override;
    uint32_t soundId(const albw::sound::LibrarySound& sound) override;
    bool soundVirtual14(albw::sound::LibrarySound& sound) override;
    void stopSound(albw::sound::LibrarySound& sound, int32_t frames) override;
    void attachStream(albw::sound::StreamSoundHandle& handle, const albw::sound::SoundHandle& from) override;
    void setTrackVolume(albw::sound::LibrarySound& stream, uint32_t mask, float volume, int32_t frames) override;
    void detachStream(albw::sound::StreamSoundHandle& handle) override;
    void streamTrack2C(albw::sound::LibrarySound& stream, uint32_t mask, float value) override;
    void streamTrack2D(albw::sound::LibrarySound& stream, uint32_t mask, float value) override;
    void setVolume(albw::sound::LibrarySound& sound, float volume, int32_t frames) override;
    int32_t streamPosition(const albw::sound::LibrarySound& stream) override;
    uint32_t sound3DWorkSize(albw::sound::Part10C51C& manager) override;
    bool startSound3D(albw::sound::Part10C51C& manager, void* work, uint32_t size) override;
    void finishSound3D(albw::sound::Part10C51C&) override {}

    // The sound tables the player needs for every sound (sound_player.h): from the player's own code.bin, or given (a test).
    // Until set, a start is refused.
    bool setSequenceTablesFromCode(const uint8_t* code, size_t size);
    void setSequenceTables(const SeqTables& tables);
    // nw::snd's SoundArchivePlayer::Update (0x0040BE08), once per game frame: each held sound's auto-stop count (0x0040DBD8),
    // then the player's update, and the handles of the sounds that ended let go. The game's own frame calls it
    // (0x0048ECF4, updatePlayer).
    void update();
    // One DSP frame (160 stereo samples, left and right) mixed into `lr`: the sequences advance a frame, then the mixer runs.
    // Silence when there is no mixer.
    void mixFrame(int16_t* lr);
    // The player the game's sounds play through (null before the archive is open, or with no mixer): for the tests.
    const SoundPlayer* player() const { return player_.get(); }
    // The player's sound a held sound plays as (0 while only prepared): for the tests.
    SoundRef playerSound(const albw::sound::LibrarySound& sound) const;
    // The sounds the game holds now (started or prepared, not yet ended).
    size_t soundsHeld() const { return sounds_.size(); }
    // Sound player `index`'s limits and sounds (null past the archive's), the pool of a kind of sound, and the sounds on
    // an actor player: for the tests.
    using Slots = PlayerSlots<albw::sound::LibrarySound>;
    using Pool = SoundPool<albw::sound::LibrarySound>;
    Slots* playerSlots(uint32_t index) { return index < slots_.size() ? &slots_[index] : nullptr; }
    const Pool& pool(SoundKind kind) const { return pools_[poolOf(kind)]; }
    // The priority the sound the handle holds is compared by, or -1 when it holds none.
    int32_t heldPriority(const albw::sound::SoundHandle& handle);
    const std::vector<albw::sound::LibrarySound*>& actorSounds(const albw::sound::Part10D3B0& player) {
        return actorSounds_[&player];
    }

    // What the game has made of it, for the tests and the program's report.
    bool open() const { return open_; }
    const std::string& openError() const { return error_; }
    const Csar& archive() const { return csar_; }
    const GameSoundHeap* soundHeap() const { return heap_.get(); }
    bool systemStarted() const { return systemStarted_; }
    int32_t outputMode() const { return outputMode_; }
    // The groups and other items a load asked for that did not fit or are not the archive's, in order.
    const std::vector<uint32_t>& refusedLoads() const { return refused_; }

    // The size each of the library's own memory asks answers (docs/fixes.md): the 3DS's are nw::snd's and not checked.
    static constexpr uint32_t kWorkSize = 0x20;

private:
    ReadFile read_;
    mixer::Mixer* mixer_;
    std::function<void()> startDevice_;
    std::vector<uint8_t> bytes_;
    Csar csar_;
    bool open_ = false;
    std::string error_;
    std::unique_ptr<GameSoundHeap> heap_;
    void* heapObject_ = nullptr;    // the heap object's block in the game's heap (0x30 bytes)
    void* heapMemory_ = nullptr;    // its memory's block (the heap's +0x24)
    bool playerSet_ = false;        // nw::snd's archive player holds the archive (its +0x04)
    std::vector<albw::sound::SoundPlayer> players_;
    std::vector<uint32_t> refused_;
    bool systemStarted_ = false;
    int32_t outputMode_ = 0;
    int16_t globals_[16] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};   // as the player takes them
    std::string soundFolder_;   // the archive's folder in the game's paths, where its streams are
    std::unique_ptr<SoundPlayer> player_;
    SeqTables tables_;
    bool haveTables_ = false;
    std::vector<std::unique_ptr<albw::sound::LibrarySound>> sounds_;
    // nw::snd's sound players' limits (the archive player's +0x1C, 0x5C bytes each), its pools of sequence, wave and
    // stream sounds (+0x20, +0x6C, +0xB8), and the sounds on each actor player (docs/sound.md, "Priority and the limits").
    std::vector<Slots> slots_;
    Pool pools_[3];
    std::map<const albw::sound::Part10D3B0*, std::vector<albw::sound::LibrarySound*>> actorSounds_;
    static int poolOf(SoundKind kind) { return kind == SoundKind::Sequence ? 0 : kind == SoundKind::Wave ? 1 : 2; }
    // The prepare through the actor (its virtual +8, 0x0040793C, then 0x004078FC into nw::snd's set-up 0x0040A7EC);
    // `hold` for a hold (0x00409100), whose priority is one less.
    uint8_t prepare(albw::sound::Part10C428& actor, albw::sound::SoundHandle& handle, uint32_t id,
                    const albw::sound::SoundStartInfo* info, bool hold);
    albw::sound::LibrarySound* find(albw::sound::LibrarySound& sound);
    std::vector<albw::sound::LibrarySound*> soundsOn(const albw::sound::SoundPlayer& player) const;
    const albw::sound::LibrarySound* find(const albw::sound::LibrarySound& sound) const;
    void pushParams(albw::sound::LibrarySound& sound);
    void release(albw::sound::LibrarySound* sound);
    static bool giveStream(void* user, const std::string& path, std::vector<uint8_t>* out);
};

}  // namespace albw_audio
