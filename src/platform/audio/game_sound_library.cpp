// docs/sound.md, "The library on the PC".
#include "game_sound_library.h"

#include "mixer/effects.h"
#include "mixer/mixer.h"
#include "game/common/not_ported.h"
#include "game/sound/sound_effects.h"
#include "game/sead/heap.h"
#include "game/sound/sound_parts.h"

namespace albw_audio {

// --- the sound heap ---

int32_t GameSoundHeap::saveState() {
    if (used() >= size_)   // no room for the state's record or the section (0x003E6B78, 0x0041D87C)
        return -1;
    sections_.emplace_back();
    return int32_t(sections_.size()) - 1;
}

void GameSoundHeap::loadState(int32_t level) {
    if (level == 0) {   // everything freed, and the first section made again
        sections_.assign(1, Section());
        return;
    }
    while (int32_t(sections_.size()) > level)   // each section above the level drops what was loaded into it
        sections_.pop_back();
    sections_.emplace_back();                    // the state recorded and a section made again (0x0041DC94..)
}

bool GameSoundHeap::load(uint32_t item, uint64_t bytes) {
    if (used() + bytes > size_)
        return false;
    sections_.back().items.push_back(item);
    sections_.back().bytes += bytes;
    return true;
}

uint64_t GameSoundHeap::used() const {
    uint64_t n = 0;
    for (const Section& s : sections_)
        n += s.bytes;
    return n;
}

std::vector<uint32_t> GameSoundHeap::loaded() const {
    std::vector<uint32_t> out;
    for (const Section& s : sections_)
        out.insert(out.end(), s.items.begin(), s.items.end());
    return out;
}

// --- the library ---

GameSoundLibrary::GameSoundLibrary(ReadFile read, mixer::Mixer* mixer, std::function<void()> startDevice)
    : read_(std::move(read)), mixer_(mixer), startDevice_(std::move(startDevice)) {}

GameSoundLibrary::~GameSoundLibrary() = default;

bool GameSoundLibrary::hasArchive(const albw::sound::Part10CAAC&) { return open_; }

uint32_t GameSoundLibrary::itemId(const albw::sound::Part10CAAC&, const char* name) {
    return csar_.find(name ? name : "");
}

// 0x0056AF9C: a sound's entry by its id, none when the type is not a sound's or the index is past the table.
static const CsarSound* soundOf(const Csar& csar, uint32_t id) {
    if (item_type(id) != kItemSound || item_index(id) >= csar.sounds().size())
        return nullptr;
    return &csar.sounds()[item_index(id)];
}

uint32_t GameSoundLibrary::soundPlayerId(const albw::sound::Part10CAAC&, uint32_t id) {
    const CsarSound* s = soundOf(csar_, id);
    return s ? s->player_id : 0xFFFFFFFFu;
}

uint32_t GameSoundLibrary::soundUserParam(const albw::sound::Part10CAAC&, uint32_t id) {
    const CsarSound* s = soundOf(csar_, id);
    if (!s)
        return 0;   // 0x0056CDA0 with no entry
    return s->has_user_param ? s->user_param : 0xFFFFFFFFu;   // 0x0056B904
}

// What an item's data takes of the sound heap: its file inside the archive (a group's CGRP holds its files), 0 when its
// file is outside the archive or not known.
static uint64_t itemBytes(const Csar& csar, uint32_t id) {
    uint32_t file = 0xFFFFFFFFu;
    const uint32_t i = item_index(id);
    switch (item_type(id)) {
    case kItemSound: if (i < csar.sounds().size()) file = csar.sounds()[i].file_id; break;
    case kItemBank: if (i < csar.banks().size()) file = csar.banks()[i].file_id; break;
    case kItemWaveArchive: if (i < csar.wave_archives().size()) file = csar.wave_archives()[i].file_id; break;
    case kItemGroup: if (i < csar.groups().size()) file = csar.groups()[i].file_id; break;
    default: break;
    }
    if (file >= csar.files().size() || csar.files()[file].kind != CsarFile::Internal)
        return 0;
    return csar.files()[file].size;
}

static bool isItem(const Csar& csar, uint32_t id) {
    const uint32_t i = item_index(id);
    switch (item_type(id)) {
    case kItemSound: return i < csar.sounds().size();
    case kItemSoundGroup: return i < csar.sound_groups().size();
    case kItemBank: return i < csar.banks().size();
    case kItemWaveArchive: return i < csar.wave_archives().size();
    case kItemGroup: return i < csar.groups().size();
    default: return false;
    }
}

void GameSoundLibrary::loadData(albw::sound::Part10CAAC&, uint32_t id) {
    if (!open_ || !heap_ || !isItem(csar_, id) || !heap_->load(id, itemBytes(csar_, id)))
        refused_.push_back(id);
}

int32_t GameSoundLibrary::saveHeapState(albw::sound::Part10B64C&) {
    if (!heap_)
        albw::originalFaults(0x0041E1C8, "no sound heap");
    return heap_->saveState();
}

void GameSoundLibrary::loadHeapState(albw::sound::Part10B64C&, int32_t level) {
    if (!heap_)
        albw::originalFaults(0x0041E17C, "no sound heap");
    heap_->loadState(level);
}

// The game's DSP parameters as the mixer takes them: the same fields, the filter sizes read through their pointer
// (null: the SDK's defaults).
static mixer::ReverbParams reverbParams(const albw::sound::DspReverbParameter& p) {
    mixer::ReverbParams r;
    r.early_ms = p.earlyMs;
    r.fused_ms = p.fusedMs;
    r.predelay_ms = p.preDelayMs;
    r.coloration = p.coloration;
    r.damping = p.damping;
    for (int i = 0; i < 3; ++i)
        r.filter_size[i] = p.filterSizes ? p.filterSizes[i] : 0;
    r.early_gain = p.earlyGain;
    r.fused_gain = p.fusedGain;
    r.high_pass = p.highPass != 0;
    return r;
}

static mixer::DelayParams delayParams(const albw::sound::DspDelayParameter& p) {
    mixer::DelayParams d;
    d.delay_ms = p.delayMs;
    d.feedback = p.feedback;
    d.damping = p.damping;
    d.surround = p.surround != 0;
    return d;
}

bool GameSoundLibrary::appendDspReverb(int32_t bus, albw::sound::DspReverb& effect,
                                       const albw::sound::DspReverbParameter* param) {
    const albw::sound::DspReverbParameter* p = param ? param : effect.param;
    if ((bus != 0 && bus != 1) || !p)
        return false;
    const mixer::ReverbParams r = reverbParams(*p);
    if (!mixer::valid(r))
        return false;
    return !mixer_ || mixer_->set_aux_reverb(bus, r);
}

bool GameSoundLibrary::appendDspDelay(int32_t bus, albw::sound::DspDelay& effect,
                                      const albw::sound::DspDelayParameter* param) {
    const albw::sound::DspDelayParameter* p = param ? param : effect.param;
    if ((bus != 0 && bus != 1) || !p)
        return false;
    const mixer::DelayParams d = delayParams(*p);
    if (!mixer::valid(d))
        return false;
    return !mixer_ || mixer_->set_aux_delay(bus, d);
}

void GameSoundLibrary::openArchive(albw::sound::Part10CAAC&, uint8_t kind, const albw::sound::Archive1097A4& holder,
                                   sead::Heap*) {
    if (kind == 2)   // from the game's memory (0x00495B14): the game opens its archive by path
        albw::notPorted(0x00495B14);
    open_ = false;
    csar_.clear();
    const char* path = holder.path.str ? holder.path.str : "";
    if (!read_ || !read_(path, &bytes_)) {
        error_ = std::string("the sound archive is not in the game's files: ") + path;
        return;
    }
    const CsarStatus st = csar_.parse(bytes_.data(), bytes_.size());
    if (st != CsarStatus::Ok) {
        error_ = std::string("the sound archive could not be read: ") + path;
        return;
    }
    error_.clear();
    open_ = true;
}

bool GameSoundLibrary::archiveAvailable(const albw::sound::Part10CAAC&) { return open_; }

uint32_t GameSoundLibrary::systemWorkSize(const albw::sound::SystemParams&) { return kWorkSize; }

void GameSoundLibrary::startSystem(const albw::sound::SystemParams&, void*, uint32_t) {
    systemStarted_ = true;
    if (startDevice_)
        startDevice_();
}

uint32_t GameSoundLibrary::userWorkSize(const albw::sound::SystemParams&) { return kWorkSize; }

void GameSoundLibrary::setUserWork(const albw::sound::SystemParams&, void*, uint32_t) {}

void GameSoundLibrary::startSnd() {}

void GameSoundLibrary::setMasterVolume(float volume) {
    if (mixer_)
        mixer_->set_master_volume(volume);
}

void GameSoundLibrary::snd003DE2D0(int32_t) {}

// nn::snd's output mode: 1, stereo, the console's own default (the player's choice there is in System Settings).
int32_t GameSoundLibrary::sndOutputMode() { return 1; }

void GameSoundLibrary::setOutputMode(int32_t mode) { outputMode_ = mode; }

uint32_t GameSoundLibrary::playerMemSize(albw::sound::Part10B64C&, bool) { return kWorkSize; }

uint32_t GameSoundLibrary::streamBufferSize(albw::sound::Part10B64C&, bool, uint32_t) { return kWorkSize; }

uint32_t GameSoundLibrary::userAreaSize(albw::sound::Part10B64C&, bool, uint32_t) { return kWorkSize; }

// nw::snd's archive player set up: one sound player for each of the archive's players (its +0x1C and +0x20).
void GameSoundLibrary::setUpPlayer(albw::sound::Part10B64C& player, const albw::sound::PlayerSetup& setup) {
    players_.assign(setup.archive && open_ ? csar_.player_count() : 0, albw::sound::SoundPlayer());
    player.playerCount = uint32_t(players_.size());
    player.players = players_.empty() ? nullptr : players_.data();
}

// 0x00495760 and the sound heap's constructor 0x00494510: the heap object (0x30 bytes, aligned to 0x20) and then its
// memory are taken from the game's heap, so that heap is left as on the 3DS. A size of 0, which the game passes (seen
// on the emulator reference at 0x00495760), takes all the heap can give at that alignment less 0x20. With no heap, the
// current one (0x0049454C).
void GameSoundLibrary::makeSoundHeap(albw::sound::Part10B64C& player, uint32_t size, sead::Heap* heap) {
    if (!heap)
        heap = sead::HeapMgr::getCurrentHeap();
    if (heap && !sead::allocFromHeap(0x30, heap, 0x20, 0)) {   // no room for the object: none made (0x00495784)
        heap_.reset();
        player.soundHeap = nullptr;
        return;
    }
    if (heap && size == 0)
        size = heap->getMaxAllocatableSize(0x20) - 0x20;
    if (heap && !sead::allocFromHeap(size, heap, 0x20, 0))
        size = 0;   // the heap made over no memory: no room for anything
    heap_.reset(new GameSoundHeap(size));
    player.soundHeap = heap_.get();
}

// No sound of the game's plays through this library yet (the players' sounds are not ported), so there is none to stop.
void GameSoundLibrary::stopAllSounds(albw::sound::SoundPlayer&, int32_t) {}

// Setting up or starting one of the game's sounds through an actor is not wired to the sound player yet (docs/sound.md, "The library
// on the PC"): the program stops there. With no sound started, the calls that ask about a sound or its handle have none
// to ask about, and an item's label is asked for only once a start has succeeded; they stop the same way.
uint8_t GameSoundLibrary::prepareSound(albw::sound::Part10C428&, albw::sound::SoundHandle&, uint32_t,
                                       const albw::sound::SoundStartInfo*) {
    albw::notPorted(0x004090E0);
}
uint8_t GameSoundLibrary::startSound(albw::sound::Part10C428&, albw::sound::SoundHandle&, uint32_t,
                                     const albw::sound::SoundStartInfo*) {
    albw::notPorted(0x004090A0);
}
uint8_t GameSoundLibrary::holdSound(albw::sound::Part10C428*, albw::sound::SoundHandle&, uint32_t) {
    albw::notPorted(0x00409100);
}
void GameSoundLibrary::startPrepared(albw::sound::LibrarySound&) { albw::notPorted(0x0040D80C); }
void GameSoundLibrary::setSoundD8(albw::sound::LibrarySound&, float) { albw::notPorted(0x0040D5EC); }
void GameSoundLibrary::setSoundDC(albw::sound::LibrarySound&, uint32_t, float) { albw::notPorted(0x0040E1B0); }
void GameSoundLibrary::setAutoStop(albw::sound::LibrarySound&, int32_t) { albw::notPorted(0x0040D9C8); }
void GameSoundLibrary::setSoundD0(albw::sound::LibrarySound&, float) { albw::notPorted(0x0040D5E4); }
float GameSoundLibrary::soundPart30(const albw::sound::LibrarySound&, uint32_t) { albw::notPorted(0x001E007C); }
// The archive's second user parameter is not read from the CSAR yet (docs/sound.md, "The library on the PC").
uint32_t GameSoundLibrary::soundUserWord(const albw::sound::Part10CAAC&, uint32_t) { albw::notPorted(0x005699DC); }
void GameSoundLibrary::soundCommand0B(albw::sound::LibrarySound&, uint8_t) { albw::notPorted(0x0040D864); }
void GameSoundLibrary::setSoundE4(albw::sound::LibrarySound&, float) { albw::notPorted(0x0040D8C0); }
void GameSoundLibrary::pauseSound(albw::sound::LibrarySound&, bool, int32_t) { albw::notPorted(0x0040DA3C); }
bool GameSoundLibrary::readStreamInfo(const albw::sound::StreamSoundHandle&, albw::sound::StreamInfo&) {
    albw::notPorted(0x0056A1A4);
}
const char* GameSoundLibrary::itemLabel(const albw::sound::Part10CAAC&, uint32_t) { albw::notPorted(0x0056CAD4); }
uint32_t GameSoundLibrary::soundId(const albw::sound::LibrarySound&) { albw::notPorted(0x004090E0); }
bool GameSoundLibrary::soundVirtual14(albw::sound::LibrarySound&) { albw::notPorted(0x004090E0); }
void GameSoundLibrary::stopSound(albw::sound::LibrarySound&, int32_t) { albw::notPorted(0x001110BC); }
void GameSoundLibrary::attachStream(albw::sound::StreamSoundHandle&, const albw::sound::SoundHandle&) {
    albw::notPorted(0x00409BC8);
}
void GameSoundLibrary::setTrackVolume(albw::sound::LibrarySound&, uint32_t, float, int32_t) {
    albw::notPorted(0x0040ECC8);
}
void GameSoundLibrary::detachStream(albw::sound::StreamSoundHandle&) { albw::notPorted(0x00409B8C); }
void GameSoundLibrary::streamTrack2C(albw::sound::LibrarySound&, uint32_t, float) { albw::notPorted(0x0040EBA8); }
void GameSoundLibrary::streamTrack2D(albw::sound::LibrarySound&, uint32_t, float) { albw::notPorted(0x0040EE34); }
void GameSoundLibrary::setVolume(albw::sound::LibrarySound&, float, int32_t) { albw::notPorted(0x0040E1BC); }
int32_t GameSoundLibrary::streamPosition(const albw::sound::LibrarySound&) { albw::notPorted(0x0056A1C0); }

uint32_t GameSoundLibrary::sound3DWorkSize(albw::sound::Part10C51C&) { return kWorkSize; }

bool GameSoundLibrary::startSound3D(albw::sound::Part10C51C&, void*, uint32_t) { return open_; }

}  // namespace albw_audio
