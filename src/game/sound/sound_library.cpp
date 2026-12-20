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
    uint32_t soundPlayerId(const Part10CAAC&, uint32_t) override { notPorted(0x00569710); }
    const char* itemLabel(const Part10CAAC&, uint32_t) override { notPorted(0x0056CAD4); }
    uint32_t soundUserParam(const Part10CAAC&, uint32_t) override { notPorted(0x00569884); }
    uint32_t soundUserWord(const Part10CAAC&, uint32_t) override { notPorted(0x005699DC); }
    void loadData(Part10CAAC&, uint32_t) override { notPorted(0x00495BD0); }
    int32_t saveHeapState(Part10B64C&) override { notPorted(0x0041E1C4); }
    bool appendDspReverb(int32_t, DspReverb&, const DspReverbParameter*) override { notPorted(0x004082C8); }
    bool appendDspDelay(int32_t, DspDelay&, const DspDelayParameter*) override { notPorted(0x00408254); }
    void openArchive(Part10CAAC&, uint8_t kind, const Archive1097A4&, sead::Heap*) override {
        notPorted(kind == 1 ? 0x004959A8 : kind == 2 ? 0x00495B14 : 0x00495834);
    }
    bool archiveAvailable(const Part10CAAC&) override { notPorted(0x00569658); }
    uint32_t systemWorkSize(const SystemParams&) override { notPorted(0x00408468); }
    void startSystem(const SystemParams&, void*, uint32_t) override { notPorted(0x00408030); }
    uint32_t userWorkSize(const SystemParams&) override { notPorted(0x0040854C); }
    void setUserWork(const SystemParams&, void*, uint32_t) override { notPorted(0x004084F8); }
    void startSnd() override { notPorted(0x003DE268); }
    void setMasterVolume(float) override { notPorted(0x003DDB5C); }
    void snd003DE2D0(int32_t) override { notPorted(0x003DE2D0); }
    int32_t sndOutputMode() override { notPorted(0x003DE120); }
    void setOutputMode(int32_t) override { notPorted(0x004102BC); }
    uint32_t playerMemSize(Part10B64C&, bool) override { notPorted(0x0056A0D0); }
    uint32_t streamBufferSize(Part10B64C&, bool, uint32_t) override { notPorted(0x00569F3C); }
    uint32_t userAreaSize(Part10B64C&, bool, uint32_t) override { notPorted(0x0056A0A0); }
    void setUpPlayer(Part10B64C&, const PlayerSetup&) override { notPorted(0x00409DE4); }
    void makeSoundHeap(Part10B64C&, uint32_t, sead::Heap*) override { notPorted(0x00495760); }
    void stopAllSounds(SoundPlayer&, int32_t) override { notPorted(0x00407AB8); }
    bool playerAvailable(Part10B64C&) override { notPorted(0x00569F1C); }
    void finishPlayer(Part10B64C&) override { notPorted(0x0040C0CC); }
    void releaseSoundHeap(Part10B64C&) override { notPorted(0x004945B0); }
    void finishSystem() override { notPorted(0x0040855C); }
    void finishSnd() override { notPorted(0x003D2F98); }
    void clearEffect(int32_t, int32_t) override { notPorted(0x00412E98); }
    void setActorPlayerLimit(Part10D3B0&, int32_t) override { notPorted(0x00412868); }
    uint8_t prepareSound(Part10C428&, SoundHandle&, uint32_t, const SoundStartInfo*) override { notPorted(0x004090E0); }
    uint8_t startSound(Part10C428&, SoundHandle&, uint32_t, const SoundStartInfo*) override { notPorted(0x004090A0); }
    uint8_t holdSound(Part10C428*, SoundHandle&, uint32_t) override { notPorted(0x00409100); }
    // With no library no sound is started, so these have none to ask about: they stop at the set-up.
    uint32_t soundId(const LibrarySound&) override { notPorted(0x004090E0); }
    bool soundVirtual14(LibrarySound&) override { notPorted(0x004090E0); }
    void startPrepared(LibrarySound&) override { notPorted(0x0040D80C); }
    void soundCommand0B(LibrarySound&, uint8_t) override { notPorted(0x0040D864); }
    void setSoundE4(LibrarySound&, float) override { notPorted(0x0040D8C0); }
    void setSoundD8(LibrarySound&, float) override { notPorted(0x0040D5EC); }
    void setSoundDC(LibrarySound&, uint32_t, float) override { notPorted(0x0040E1B0); }
    void setAutoStop(LibrarySound&, int32_t) override { notPorted(0x0040D9C8); }
    void setSoundD0(LibrarySound&, float) override { notPorted(0x0040D5E4); }
    float soundPart30(const LibrarySound&, uint32_t) override { notPorted(0x001E007C); }
    void pauseSound(LibrarySound&, bool, int32_t) override { notPorted(0x0040DA3C); }
    bool readStreamInfo(const StreamSoundHandle&, StreamInfo&) override { notPorted(0x0056A1A4); }
    void stopSound(LibrarySound&, int32_t) override { notPorted(0x001110BC); }
    void attachStream(StreamSoundHandle&, const SoundHandle&) override { notPorted(0x00409BC8); }
    void setTrackVolume(LibrarySound&, uint32_t, float, int32_t) override { notPorted(0x0040ECC8); }
    void detachStream(StreamSoundHandle&) override { notPorted(0x00409B8C); }
    void streamTrack2C(LibrarySound&, uint32_t, float) override { notPorted(0x0040EBA8); }
    void streamTrack2D(LibrarySound&, uint32_t, float) override { notPorted(0x0040EE34); }
    void setVolume(LibrarySound&, float, int32_t) override { notPorted(0x0040E1BC); }
    int32_t streamPosition(const LibrarySound&) override { notPorted(0x0056A1C0); }
    uint32_t sound3DWorkSize(Part10C51C&) override { notPorted(0x00408F50); }
    bool startSound3D(Part10C51C&, void*, uint32_t) override { notPorted(0x00408EC4); }
    void finishSound3D(Part10C51C&) override { notPorted(0x00409008); }
};

NoLibrary gNoLibrary;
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
