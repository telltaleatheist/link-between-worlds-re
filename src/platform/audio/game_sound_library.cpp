// docs/sound.md, "The library on the PC".
#include "game_sound_library.h"

#include <algorithm>
#include <cstring>

#include "mixer/effects.h"
#include "mixer/mixer.h"
#include "game/common/not_ported.h"
#include "game/sound/sound_effects.h"
#include "game/sead/heap.h"
#include "game/sound/sound_parts.h"
#include "sound_ambient.h"

namespace albw {
namespace sound {

// nw::snd's BasicSound as the library on the PC keeps it: the item it was started from, the player's sound, and the handles
// that hold it (docs/sound.md, "The library on the PC").
class LibrarySound {
public:
    uint32_t id = 0;                         // +0xAC: the archive's item
    albw_audio::SoundRef ref = 0;            // the player's sound once started; 0 while only prepared
    SoundHandle* handle = nullptr;           // the handle the start attached
    StreamSoundHandle* stream_handle = nullptr;   // the one stream handle attached to it (0x00409BC8)
    bool stream = false;
    bool autoStop = false;                   // +0x96
    int32_t autoStopCount = 0;               // +0xA0
    albw_audio::StartParams params;
    // +0xB4 while only prepared: the volume's move, whose steps begin with the sound (0x0040DC44).
    albw_audio::Ramp waitingVolume;
    albw_audio::SoundParams own;             // +0xC8 to +0xE4 and command 0x0B's byte, kept from the prepare on
    // +0x1C to +0x60: the 3D part (sound_parts.h), its AmbientParam at +0x30 to +0x54 as 0x0040D440 sets it until a 3D
    // update fills it (docs/sound.md, "A 3D sound each frame").
    SoundAmbient3D a3d;
    // +0x14: the actor it was started through (0x0040B230), whose +0x48 to +0x50 each update takes.
    const Part10C428* actor = nullptr;
    // Its priority (0x0040D650): the start's, stored as a byte (+0x99), and the ambient one (+0x50: a3d.param.priority,
    // which the 3D updates change); and where it is counted (sound_limits.h): its sound player (+0x10), its actor player
    // (+0x18) and its pool.
    uint8_t basePriority = 0;
    // Command 0x0A's byte (0x0040D5F4: the pan curve by its place in the start, not checked). Kept; the player does not
    // use it (docs/sound.md, "A 3D sound's start priority").
    uint8_t command0A = 0;
    albw_audio::PlayerSlots<LibrarySound>* player = nullptr;
    uint32_t playerIndex = 0xFFFFFFFFu;   // the number of the sound player it is on: its entry's, or the start info's
    Part10D3B0* actorPlayer = nullptr;
    int pool = -1;
    // The library's updates since the prepare, for the stream's header (kStreamHeaderUpdates).
    uint32_t updates = 0;
};

// The ambient priority sound_limits.h reads (found by argument-dependent lookup).
inline int32_t ambientPriorityOf(const LibrarySound& s) { return s.a3d.param.priority; }

}  // namespace sound
}  // namespace albw

namespace albw_audio {

// nw::snd's start answers, as its setup (0x0040A7EC) returns them: 0 is a start; 1 when the sound player or the actor
// player has no room for it (0x0040A9E4); 3 when the archive has no sound info for the id (0x0040B1A4, after 0x00569710
// fails); 0xB with no archive, or one not available (0x0040A9CC), which is how the library on the PC answers when it has
// no player to play through; 0xD when its pool has none to give (0x0040AE74); 0xE for an actor player past the four
// (0x0040A9D8); 0x10 through an actor not set up (0x004078FC); 0xFF when the sound player or actor player would not
// take it after all (0x0040B278).
// How many of the library's updates after its prepare a stream's details wait (docs/sound.md, "When a stream's details
// are there"). On the 3DS, 0x0056A1A4 answers once the driver has written the sound's +0x98 (the prepare's command from
// 0x0040D5A8) and the loading thread has read the header (the stream player's +0x51, 0x0056D5C4); the emulator saw both
// in at the sixth update after the prepare, on two streams in two runs, and not at the fifth.
constexpr uint32_t kStreamHeaderUpdates = 6;
constexpr uint8_t kStartNoRoom = 1;
constexpr uint8_t kStartInvalidSoundId = 3;
constexpr uint8_t kStartNotAvailable = 0xB;
constexpr uint8_t kStartPoolFull = 0xD;
constexpr uint8_t kStartBadActorPlayer = 0xE;
constexpr uint8_t kStartNotTaken = 0xFF;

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

bool GameSoundLibrary::loadData(albw::sound::Part10CAAC&, uint32_t id) {
    if (open_ && heap_ && isItem(csar_, id) && heap_->load(id, itemBytes(csar_, id)))
        return true;
    refused_.push_back(id);
    return false;
}

bool GameSoundLibrary::dataLoaded(albw::sound::Part10CAAC& data, const char* name) {
    if (!heap_)
        return false;
    const uint32_t id = itemId(data, name);
    const std::vector<uint32_t> items = heap_->loaded();
    return id != 0xFFFFFFFFu && std::find(items.begin(), items.end(), id) != items.end();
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
    const std::string p(path);
    const std::string::size_type slash = p.rfind('/');
    soundFolder_ = slash == std::string::npos ? std::string() : p.substr(0, slash + 1);
    sounds_.clear();
    player_.reset();
    if (!mixer_)
        return;   // no mixer (a test of the game's side only): nothing plays, a start is refused
    player_.reset(new SoundPlayer(mixer_, false));
    if (player_->load_archive(bytes_.data(), bytes_.size()) != CsarStatus::Ok) {
        player_.reset();
        return;
    }
    player_->set_external_files(&GameSoundLibrary::giveStream, this);
    for (int i = 0; i < 16; ++i)
        player_->set_global_variable(i, globals_[i]);
    if (haveTables_)
        player_->set_sequence_tables(tables_);
}

// A stream's file: the archive's path for it is under the archive's own folder.
bool GameSoundLibrary::giveStream(void* user, const std::string& path, std::vector<uint8_t>* out) {
    GameSoundLibrary* self = static_cast<GameSoundLibrary*>(user);
    return self->read_ && self->read_(self->soundFolder_ + path, out);
}

bool GameSoundLibrary::setSequenceTablesFromCode(const uint8_t* code, size_t size) {
    SeqTables t;
    if (!code || !SeqTables::from_game_code(code, size, &t))
        return false;
    setSequenceTables(t);
    return true;
}

void GameSoundLibrary::setSequenceTables(const SeqTables& tables) {
    tables_ = tables;
    haveTables_ = true;
    if (player_)
        player_->set_sequence_tables(tables_);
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

void GameSoundLibrary::setOutputMode(int32_t mode) {
    outputMode_ = mode;
    writeGlobalVariable(0, mode);   // nw::snd's mode is the sequences' shared variable 0
}

void GameSoundLibrary::writeGlobalVariable(int32_t variable, int32_t value) {
    if (variable < 0 || variable >= 16)   // FIX (A): 0x0041BAEC writes whatever number it is given
        return;
    globals_[variable] = int16_t(value);
    if (player_)
        player_->set_global_variable(variable, int16_t(value));
}

uint32_t GameSoundLibrary::playerMemSize(albw::sound::Part10B64C&, bool) { return kWorkSize; }

uint32_t GameSoundLibrary::streamBufferSize(albw::sound::Part10B64C&, bool, uint32_t) { return kWorkSize; }

uint32_t GameSoundLibrary::userAreaSize(albw::sound::Part10B64C&, bool, uint32_t) { return kWorkSize; }

// nw::snd's archive player set up: one sound player for each of the archive's players (its +0x1C and +0x20).
void GameSoundLibrary::setUpPlayer(albw::sound::Part10B64C& player, const albw::sound::PlayerSetup& setup) {
    players_.assign(setup.archive && open_ ? csar_.player_count() : 0, albw::sound::SoundPlayer());
    playerSet_ = setup.archive;
    player.playerCount = uint32_t(players_.size());
    player.players = players_.empty() ? nullptr : players_.data();
    // 0x0040A180: each sound player made (0x00407FA4) and given its entry's playable count (0x00407C6C). A player heap
    // is not ported (the dump's players have none).
    slots_.assign(players_.size(), Slots());
    for (size_t i = 0; i < slots_.size(); ++i) {
        const CsarPlayer& entry = csar_.players()[i];
        setPlayable(slots_[i], int32_t(entry.playable), [this](albw::sound::LibrarySound* s) { release(s); });
        if (entry.heap_size != 0)
            albw::notPorted(0x0040A248);
    }
    // 0x0040C38C: the pools, as many sounds of each kind as the archive player info says.
    for (Pool& p : pools_)
        p = Pool();
    if (!players_.empty()) {
        const CsarPlayerInfo* info = csar_.player_info();
        if (!info)
            albw::notPorted(0x0040C4FC);
        pools_[poolOf(SoundKind::Sequence)].size = info->sequence_sounds();
        pools_[poolOf(SoundKind::Wave)].size = info->wave_sounds();
        pools_[poolOf(SoundKind::Stream)].size = info->stream_sounds();
    }
}

// 0x00495760 and the sound heap's constructor 0x00494510: the heap object (0x30 bytes, aligned to 0x20) and then its
// memory are taken from the game's heap, so that heap is left as on the 3DS. A size of 0, which the game passes (seen
// on the emulator reference at 0x00495760), takes all the heap can give at that alignment less 0x20. With no heap, the
// current one (0x0049454C).
void GameSoundLibrary::makeSoundHeap(albw::sound::Part10B64C& player, uint32_t size, sead::Heap* heap) {
    if (!heap)
        heap = sead::HeapMgr::getCurrentHeap();
    heapObject_ = heapMemory_ = nullptr;
    if (heap && !(heapObject_ = sead::allocFromHeap(0x30, heap, 0x20, 0))) {   // no room for the object: none made (0x00495784)
        heap_.reset();
        player.soundHeap = nullptr;
        return;
    }
    if (heap && size == 0)
        size = heap->getMaxAllocatableSize(0x20) - 0x20;
    if (heap && !(heapMemory_ = sead::allocFromHeap(size, heap, 0x20, 0)))
        size = 0;   // the heap made over no memory: no room for anything
    heap_.reset(new GameSoundHeap(size));
    player.soundHeap = heap_.get();
}

// 0x00569F1C: the archive set on nw::snd's archive player, and open.
bool GameSoundLibrary::playerAvailable(albw::sound::Part10B64C&) { return playerSet_ && open_; }

// 0x0040C0CC: the archive let go, each player's sounds stopped at once, and the players gone. A second call finds none.
void GameSoundLibrary::finishPlayer(albw::sound::Part10B64C& player) {
    playerSet_ = false;
    for (albw::sound::SoundPlayer& p : players_)
        stopAllSounds(p, 0);
    players_.clear();
    slots_.clear();
    for (Pool& p : pools_)
        p = Pool();
    player.playerCount = 0;
    player.players = nullptr;
}

// 0x004945B0: the heap's memory, then the heap object, given back to the game's heap (nothing for either not taken).
void GameSoundLibrary::releaseSoundHeap(albw::sound::Part10B64C& player) {
    sead::freeBlock(heapMemory_);
    sead::freeBlock(heapObject_);
    heapMemory_ = heapObject_ = nullptr;
    if (player.soundHeap == heap_.get())
        heap_.reset();
}

// 0x00412E98: the bus's effect taken off the mixer at once. nw::snd fades it out over `frames`; the game's one call
// (0x0048CEC0, through 0x0048F094) passes 0.
void GameSoundLibrary::clearEffect(int32_t bus, int32_t) {
    if (mixer_ && (bus == 0 || bus == 1))
        mixer_->clear_aux_effect(bus);
}

bool GameSoundLibrary::effectBusFree(int32_t bus) { return !mixer_ || !mixer_->aux_active(bus); }

// The sounds on a sound player.
std::vector<albw::sound::LibrarySound*> GameSoundLibrary::soundsOn(const albw::sound::SoundPlayer& player) const {
    std::vector<albw::sound::LibrarySound*> on;
    if (players_.empty() || &player < players_.data() || &player >= players_.data() + players_.size())
        return on;
    const uint32_t index = uint32_t(&player - players_.data());
    for (const auto& s : sounds_)
        if (s->playerIndex == index)
            on.push_back(s.get());
    return on;
}

// 0x00407AB8: each sound on that player stopped (0x001110BC) with `frames` of fade.
void GameSoundLibrary::stopAllSounds(albw::sound::SoundPlayer& player, int32_t frames) {
    for (albw::sound::LibrarySound* s : soundsOn(player))
        stopSound(*s, frames);
}

// 0x00407AF4: each sound on that player paused, or let go of its pause (0x0040DA3C).
void GameSoundLibrary::pauseAllSounds(albw::sound::SoundPlayer& player, bool pause, int32_t frames) {
    for (albw::sound::LibrarySound* s : soundsOn(player))
        pauseSound(*s, pause, frames);
}

const albw::sound::LibrarySound* GameSoundLibrary::find(const albw::sound::LibrarySound& sound) const {
    for (const auto& s : sounds_)
        if (s.get() == &sound)
            return s.get();
    return nullptr;
}

albw::sound::LibrarySound* GameSoundLibrary::find(albw::sound::LibrarySound& sound) {
    for (const auto& s : sounds_)
        if (s.get() == &sound)
            return s.get();
    return nullptr;
}

// The sound gone: off its sound player, actor player and pool (sound_limits.h), its handles let go of it (nw::snd
// detaches them when a sound shuts down), then it is freed.
void GameSoundLibrary::release(albw::sound::LibrarySound* sound) {
    auto drop = [sound](std::vector<albw::sound::LibrarySound*>& v) {
        for (size_t i = 0; i < v.size(); ++i)
            if (v[i] == sound) {
                v.erase(v.begin() + long(i));
                return;
            }
    };
    if (sound->player) {
        drop(sound->player->sounds);
        drop(sound->player->byPriority);
    }
    if (sound->actorPlayer) {
        std::vector<albw::sound::LibrarySound*>& list = actorSounds_[sound->actorPlayer];
        drop(list);
        sound->actorPlayer->m00 = uint32_t(list.size());
    }
    if (sound->pool >= 0)
        drop(pools_[sound->pool].byPriority);
    if (sound->handle && sound->handle->sound == sound)
        sound->handle->sound = nullptr;
    if (sound->stream_handle && sound->stream_handle->sound == sound)
        sound->stream_handle->sound = nullptr;
    if (player_ && sound->ref)
        player_->stop(sound->ref, 0);
    for (size_t i = 0; i < sounds_.size(); i++)
        if (sounds_[i].get() == sound) {
            sounds_.erase(sounds_.begin() + long(i));
            return;
        }
}

// 0x004090E0 through the actor (nw::snd's SoundStartable::PrepareSound by its shape): the handle lets go of any sound it
// held first (0x0040A818, 0x00407A24), then holds the new one, prepared but silent until startPrepared. A start offset in samples (the start
// info's flag bit 0 with type 2, as 0x00258F5C fills it) is kept for the start; any other kind of offset is not ported.
uint8_t GameSoundLibrary::prepareSound(albw::sound::Part10C428& actor, albw::sound::SoundHandle& handle, uint32_t id,
                                       const albw::sound::SoundStartInfo* info) {
    return prepare(actor, handle, id, info, false);
}

// 0x0040A8D4 to 0x0040A908, in 0x0040A7EC
int32_t GameSoundLibrary::startPriority(int32_t base, bool hold, const albw::sound::AmbientInfo* ambientInfo,
                                        uint32_t id, int32_t* heldBase, int32_t* ambient) {
    if (hold)
        base = addPriorities(base, -1);
    *heldBase = base;
    *ambient = ambientInfo ? ambientInfo->requiredPriority(id) : 0;   // 0x0040D9A0
    return clampPriority(addPriorities(base, *ambient));
}

// The actor's slot +0x08 (0x0040793C): its own start, slot +0x10 (a plain actor's 0x004078FC, a 3D actor's 0x00408628),
// which comes back to setupSound.
uint8_t GameSoundLibrary::prepare(albw::sound::Part10C428& actor, albw::sound::SoundHandle& handle, uint32_t id,
                                  const albw::sound::SoundStartInfo* info, bool hold) {
    return actor.setupSound(*this, handle, id, info, hold);
}

// nw::snd's set-up (0x0040A7EC) as far as the limits go (docs/sound.md, "Priority and the limits"): the priority, then
// the sound player's room, the actor player's, the pool's, and the sound added to the sound player and actor player. The
// ambient priority is the ambient information's (0x0040A8E8 to 0x0040A8FC, 0x0040D9A0), 0 with none (a plain actor).
// The ambient information is kept for the sound's 3D updates (0x0040D818).
uint8_t GameSoundLibrary::setupSound(albw::sound::Part10C428& actor, albw::sound::SoundHandle& handle, uint32_t id,
                                     const albw::sound::AmbientInfo* ambientInfo, bool hold,
                                     const albw::sound::SoundStartInfo* info) {
    if (!actor.archive)
        albw::originalFaults(0x0040A7FC, "a start through an actor set up with no archive player");
    if (handle.sound) {
        if (albw::sound::LibrarySound* old = find(*handle.sound))
            old->handle = nullptr;
        handle.sound = nullptr;
    }
    if (!player_)
        return kStartNotAvailable;
    if (item_type(id) != kItemSound || item_index(id) >= csar_.sounds().size())
        return kStartInvalidSoundId;
    const CsarSound& entry = csar_.sounds()[item_index(id)];

    // 0x0040A844 to 0x0040A908: the sound's player, actor player and priority, or the start info's (flags 2, 8, 4).
    uint32_t playerId = entry.player_id;
    uint32_t actorPlayer = entry.actor_player;
    int32_t base = entry.player_priority;
    if (info) {
        if (info->m00 & 2)
            playerId = info->m0C[0];
        if (info->m00 & 4)
            base = int32_t(info->m0C[1]);
        if (info->m00 & 8)
            actorPlayer = info->m0C[2];
    }
    int32_t ambient = 0;
    const int32_t priority = startPriority(base, hold, ambientInfo, id, &base, &ambient);
    if (actorPlayer >= 4)
        return kStartBadActorPlayer;
    albw::sound::Part10D3B0& onActor = actor.parts[actorPlayer];
    std::vector<albw::sound::LibrarySound*>& actorList = actorSounds_[&onActor];
    const uint32_t playerIndex = playerId & 0x00FFFFFFu;
    if (playerIndex >= slots_.size())   // FIX (A): the original reads a sound player past the archive's
        albw::originalFaults(0x00407C04, "a sound player past the archive's");
    Slots& slots = slots_[playerIndex];
    auto shut = [this](albw::sound::LibrarySound* s) { release(s); };
    if (!playerCanPlay(slots, priority) || !actorCanPlay(onActor, actorList, priority))
        return kStartNoRoom;

    // 0x0040A9EC on: a sound of its kind from the pool, its priority set (0x0040D650), then on the sound player.
    Pool& pool = pools_[poolOf(entry.kind)];
    if (!poolMakeRoom(pool, priority, [this](albw::sound::LibrarySound* s) { stopSound(*s, 0); }))
        return kStartPoolFull;
    std::unique_ptr<albw::sound::LibrarySound> made(new albw::sound::LibrarySound());
    albw::sound::LibrarySound* s = made.get();
    sounds_.push_back(std::move(made));
    s->id = id;
    s->stream = entry.kind == SoundKind::Stream;
    s->basePriority = uint8_t(base);
    s->a3d.param.priority = ambient;
    s->pool = poolOf(entry.kind);
    poolInsert(pool, s, priority);
    if (ambientInfo)   // 0x0040AAD4, 0x0040AC20, 0x0040AD74
        s->a3d.setInfo(*ambientInfo);
    s->playerIndex = playerIndex;
    if (!playerAdd(slots, s, shut)) {   // 0x0040AD8C
        release(s);
        return kStartNotTaken;
    }
    if (info && (info->m00 & 1)) {
        if (info->m04 != 2)
            albw::notPorted(0x004090E0);
        s->params.start_sample = uint32_t(info->m08);
    }
    if (!actorAdd(onActor, actorList, s, shut)) {   // 0x0040B20C
        release(s);
        return kStartNotTaken;
    }
    s->actor = &actor;   // 0x0040B230
    s->handle = &handle;   // 0x00407A60
    handle.sound = s;
    return 0;
}

// 0x004090A0: prepared, then started when the handle holds it.
uint8_t GameSoundLibrary::startSound(albw::sound::Part10C428& actor, albw::sound::SoundHandle& handle, uint32_t id,
                                     const albw::sound::SoundStartInfo* info) {
    const uint8_t r = prepareSound(actor, handle, id, info);
    if (r == 0 && handle.sound)
        startPrepared(*handle.sound);
    return r;
}

// 0x00409100: the handle's own sound when it is `id`, its auto-stop count back to 1; otherwise prepared through the
// actor as a hold, started and counted the same way.
uint8_t GameSoundLibrary::holdSound(albw::sound::Part10C428* actor, albw::sound::SoundHandle& handle, uint32_t id) {
    if (handle.sound && find(*handle.sound) && handle.sound->id == id) {
        setAutoStop(*handle.sound, 1);
        return 0;
    }
    if (!actor)
        albw::originalFaults(0x00409170, "a hold through no actor");   // the actor's virtual read through null
    const uint8_t r = prepare(*actor, handle, id, nullptr, true);
    if (r == 0 && handle.sound) {
        startPrepared(*handle.sound);
        setAutoStop(*handle.sound, 1);
    }
    return r;
}

int32_t GameSoundLibrary::heldPriority(const albw::sound::SoundHandle& handle) {
    albw::sound::LibrarySound* s = handle.sound ? find(*handle.sound) : nullptr;
    return s ? soundPriority(*s) : -1;
}

// 0x00412868 on the actor player.
void GameSoundLibrary::setActorPlayerLimit(albw::sound::Part10D3B0& player, int32_t limit) {
    actorSetLimit(player, actorSounds_[&player], limit, [this](albw::sound::LibrarySound* s) { release(s); });
}

// 0x0040D80C: the prepared sound starts playing. When the player cannot start it (a file missing, no voice left), it ends
// at the next update, and its handles let go then.
void GameSoundLibrary::startPrepared(albw::sound::LibrarySound& sound) {
    albw::sound::LibrarySound* s = find(sound);
    if (!s || s->ref || !player_)
        return;
    SoundRef ref = 0;
    if (player_->start_item(s->id, s->params, &ref) == PlayStatus::Ok) {
        s->ref = ref;
        player_->set_params(ref, s->own);
        player_->set_volume(ref, s->waitingVolume.origin, 0);
        player_->set_volume(ref, s->waitingVolume.target, s->waitingVolume.frames);
    } else
        s->autoStop = true, s->autoStopCount = 0;
}

// The sound's own parameters (0x0040DB44, 0x0040E1A8, 0x0040D5E4, 0x0040D5EC, 0x0040E1B0, 0x0040D8C0): each kept and handed
// to the player's sound, whose voices take them at its next update, as nw::snd's update sends them in its command 8 (0x0040D65C).
void GameSoundLibrary::pushParams(albw::sound::LibrarySound& s) {
    if (s.ref && player_)
        player_->set_params(s.ref, s.own);
}

// 0x0040DB44
void GameSoundLibrary::setSoundC8(albw::sound::LibrarySound& sound, float value) {
    if (albw::sound::LibrarySound* s = find(sound)) {
        s->own.pan = value;
        pushParams(*s);
    }
}

// 0x0040E1A8
void GameSoundLibrary::setSoundCC(albw::sound::LibrarySound& sound, float value) {
    if (albw::sound::LibrarySound* s = find(sound)) {
        s->own.pitch = value;
        pushParams(*s);
    }
}

// 0x00410260. The game asks for it only right after a start; one not started has no sequence to give it to.
void GameSoundLibrary::setSequenceTempo(albw::sound::LibrarySound& sound, float ratio) {
    albw::sound::LibrarySound* s = find(sound);
    if (s && s->ref && player_)
        player_->set_tempo_ratio(s->ref, ratio);
}

// 0x0056A138
float GameSoundLibrary::soundVolume(const albw::sound::LibrarySound& sound) {
    const albw::sound::LibrarySound* s = find(sound);
    if (!s)
        return 1.0f;
    return s->ref && player_ ? player_->volume(s->ref) : s->waitingVolume.value();
}

// 0x0040D5EC
void GameSoundLibrary::setSoundD8(albw::sound::LibrarySound& sound, float value) {
    if (albw::sound::LibrarySound* s = find(sound)) {
        s->own.main_send = value;
        pushParams(*s);
    }
}

// 0x0040E1B0: index 0 or 1, as the game calls it (the original writes +0xDC + 4 * index whatever it is).
void GameSoundLibrary::setSoundDC(albw::sound::LibrarySound& sound, uint32_t index, float value) {
    albw::sound::LibrarySound* s = find(sound);
    if (!s)
        return;
    if (index > 1)
        albw::originalFaults(0x0040E1B0, "an effect send past the two");
    s->own.fx_send[index] = value;
    pushParams(*s);
}

// 0x0040D9C8: the count, and whether it is on.
void GameSoundLibrary::setAutoStop(albw::sound::LibrarySound& sound, int32_t frames) {
    if (albw::sound::LibrarySound* s = find(sound)) {
        s->autoStopCount = frames;
        s->autoStop = frames > 0;
    }
}

// 0x0040D5E4
void GameSoundLibrary::setSoundD0(albw::sound::LibrarySound& sound, float value) {
    if (albw::sound::LibrarySound* s = find(sound)) {
        s->own.lowpass = value;
        pushParams(*s);
    }
}

// 0x001E007C hands the game the sound's +0x30, which it reads at +`offset` (0x00257A68: +0x38 and +0x3C).
float GameSoundLibrary::soundPart30(const albw::sound::LibrarySound& sound, uint32_t offset) {
    const albw::sound::LibrarySound* s = find(sound);
    if (!s)
        albw::originalFaults(0x001E0080, "no sound");
    if (offset % 4 != 0 || offset / 4 >= 10)
        albw::originalFaults(0x001E007C, "a read past the ambient parameters");
    static_assert(sizeof(albw::sound::AmbientParam) == 0x28, "the AmbientParam is the sound's +0x30 to +0x54");
    float f;
    std::memcpy(&f, reinterpret_cast<const uint8_t*>(&s->a3d.param) + offset, 4);
    return f;
}

// 0x005699DC with 1: the sound's optional value 30 (0x0056B94C), 0 when it has none or the id is not a sound's.
uint32_t GameSoundLibrary::soundUserWord(const albw::sound::Part10CAAC&, uint32_t id) {
    const CsarSound* s = soundOf(csar_, id);
    return s ? s->user_word : 0;
}

// 0x0040D864: the byte the sound player keeps (+0x2E) and a sequence's tracks take as they are opened.
// 0x0040D5F4
void GameSoundLibrary::soundCommand0A(albw::sound::LibrarySound& sound, uint8_t value) {
    if (albw::sound::LibrarySound* s = find(sound))
        s->command0A = value;
}

uint8_t GameSoundLibrary::soundCommand0AByte(const albw::sound::LibrarySound& sound) const {
    const albw::sound::LibrarySound* s = find(sound);
    return s ? s->command0A : 0;
}

// 0x005697E0
bool GameSoundLibrary::sound3DInfo(albw::sound::Part10B64C&, uint32_t id, albw::sound::Sound3DInfo* out) {
    const CsarSound* s = soundOf(csar_, id);
    if (!s || !s->has_3d)
        return false;
    out->flags = s->d3_flags;
    out->ratio = s->d3_ratio;
    out->curve = s->d3_curve;
    out->m09 = s->d3_m09;
    return true;
}

// 0x00569884 on the archive player's archive
uint32_t GameSoundLibrary::soundUserParamOf(albw::sound::Part10B64C&, uint32_t id) {
    const CsarSound* s = soundOf(csar_, id);
    if (!s)
        return 0;
    return s->has_user_param ? s->user_param : 0xFFFFFFFFu;
}

void GameSoundLibrary::soundCommand0B(albw::sound::LibrarySound& sound, uint8_t value) {
    if (albw::sound::LibrarySound* s = find(sound)) {
        s->own.track_byte = value;
        pushParams(*s);
    }
}

// 0x0040D8C0
void GameSoundLibrary::setSoundE4(albw::sound::LibrarySound& sound, float value) {
    if (albw::sound::LibrarySound* s = find(sound)) {
        s->own.surround_pan = value;
        pushParams(*s);
    }
}

// 0x0040DA3C on the player's sound. A sound only prepared has nothing playing to pause on the PC (not checked what
// nw::snd's pause of a prepared sound does once it starts).
void GameSoundLibrary::pauseSound(albw::sound::LibrarySound& sound, bool pause, int32_t frames) {
    albw::sound::LibrarySound* s = find(sound);
    if (s && s->ref && player_)
        player_->pause(s->ref, pause, frames);
}

// 0x0056A120
bool GameSoundLibrary::soundPaused(const albw::sound::LibrarySound& sound) {
    const albw::sound::LibrarySound* s = find(sound);
    const uint8_t state = s && s->ref && player_ ? player_->pause_state(s->ref) : 0;
    return state == 1 || state == 2;
}

// 0x0056A10C
int32_t GameSoundLibrary::pauseFramesLeft(const albw::sound::LibrarySound& sound) {
    const albw::sound::LibrarySound* s = find(sound);
    return s && s->ref && player_ ? player_->pause_frames_left(s->ref) : 0;
}

// 0x0056A1A4: false with no stream held, and until the sound has been through kStreamHeaderUpdates updates. FIX (A):
// the wait is counted in updates, as the emulator measured it, where nw::snd's comes from its sound and loading threads
// (docs/fixes.md).
bool GameSoundLibrary::readStreamInfo(const albw::sound::StreamSoundHandle& handle, albw::sound::StreamInfo& info) {
    albw::sound::LibrarySound* s = handle.sound ? find(*handle.sound) : nullptr;
    albw_audio::StreamDetail d;
    if (!s || s->updates < kStreamHeaderUpdates)
        return false;
    if (!s->ref || !player_ || !player_->stream_detail(s->ref, &d))
        return false;
    info.loop = int8_t(d.loop ? 1 : 0);
    info.m04 = d.sample_rate;
    info.m08 = d.loop_start;
    info.m0C = d.loop_end;
    return true;
}

// 0x0056CAD4
const char* GameSoundLibrary::itemLabel(const albw::sound::Part10CAAC&, uint32_t id) { return csar_.label(id); }
uint32_t GameSoundLibrary::soundId(const albw::sound::LibrarySound& sound) { return sound.id; }

// The sound's virtual +0x14, which BasicSound::Update asks first and skips the sound while it answers false (0x0040DBC0):
// taken as whether its data is ready to play, which here it is from the prepare on (not checked against nw::snd).
bool GameSoundLibrary::soundVirtual14(albw::sound::LibrarySound&) { return true; }

// 0x001110BC: a stop with no fade, or of a paused sound (0x001110CC) or one not yet started (0x001110D8), shuts it down
// at once. Otherwise the player fades it out, to end on the update that finishes the fade; until then it has priority 0
// of its own (sound_limits.h) and is no longer a held sound that ends by itself (+0x96).
void GameSoundLibrary::stopSound(albw::sound::LibrarySound& sound, int32_t frames) {
    albw::sound::LibrarySound* s = find(sound);
    if (!s)
        return;
    if (!s->ref || frames == 0 || !player_ || player_->pause_state(s->ref) == 2) {
        release(s);
        return;
    }
    player_->stop(s->ref, frames);
    sinkPriority(s, s->player, s->pool >= 0 ? &pools_[s->pool] : nullptr);
    s->autoStop = false;
}

// 0x00409BC8: the stream handle lets go of what it held, then holds the sound `from` holds when that is a stream sound;
// a stream handle the sound held before lets go of it (a sound has one).
void GameSoundLibrary::attachStream(albw::sound::StreamSoundHandle& handle, const albw::sound::SoundHandle& from) {
    detachStream(handle);
    albw::sound::LibrarySound* s = from.sound ? find(*from.sound) : nullptr;
    if (!s || !s->stream)
        return;
    if (s->stream_handle && s->stream_handle != &handle)
        s->stream_handle->sound = nullptr;
    handle.sound = s;
    s->stream_handle = &handle;
}

// 0x0040ECC8 on the player's stream.
void GameSoundLibrary::setTrackVolume(albw::sound::LibrarySound& stream, uint32_t mask, float volume, int32_t frames) {
    albw::sound::LibrarySound* s = find(stream);
    if (s && s->ref && player_)
        player_->set_track_volume(s->ref, mask, volume, frames);
}

// 0x00409B8C.
void GameSoundLibrary::detachStream(albw::sound::StreamSoundHandle& handle) {
    if (handle.sound)
        if (albw::sound::LibrarySound* s = find(*handle.sound))
            if (s->stream_handle == &handle)
                s->stream_handle = nullptr;
    handle.sound = nullptr;
}
// 0x0040EBA8 and 0x0040EE34 on the player's stream.
void GameSoundLibrary::streamTrack2C(albw::sound::LibrarySound& stream, uint32_t mask, float value) {
    albw::sound::LibrarySound* s = find(stream);
    if (s && s->ref && player_)
        player_->set_track_pan(s->ref, mask, value);
}
void GameSoundLibrary::streamTrack2D(albw::sound::LibrarySound& stream, uint32_t mask, float value) {
    albw::sound::LibrarySound* s = find(stream);
    if (s && s->ref && player_)
        player_->set_track_span(s->ref, mask, value);
}
// 0x0040E1BC on the player's sound.
void GameSoundLibrary::setVolume(albw::sound::LibrarySound& sound, float volume, int32_t frames) {
    albw::sound::LibrarySound* s = find(sound);
    if (!s)
        return;
    if (s->ref && player_)
        player_->set_volume(s->ref, volume, frames);
    else
        s->waitingVolume.move(volume < 0.0f ? 0.0f : volume, frames);   // 0x0040E1C8; a NaN is kept
}
// 0x0056A1C0: -1 with nothing playing.
int32_t GameSoundLibrary::streamPosition(const albw::sound::LibrarySound& stream) {
    const albw::sound::LibrarySound* s = find(stream);
    if (!s || !s->ref || !player_)
        return -1;
    return player_->stream_position(s->ref);
}

uint32_t GameSoundLibrary::sound3DWorkSize(albw::sound::Part10C51C&) { return kWorkSize; }

bool GameSoundLibrary::startSound3D(albw::sound::Part10C51C&, void*, uint32_t) { return open_; }

void GameSoundLibrary::update() {
    if (!player_)
        return;
    for (const auto& s : sounds_)
        s->updates++;
    // 0x0040DBD8: a held sound's count runs down one a frame; at 0 the sound shuts down at once (0x0040DC2C), but not while
    // it is fading to a pause or paused (0x0040DC1C: only in the pause states 0 and 3), when the count stays at 0.
    std::vector<albw::sound::LibrarySound*> down;
    for (const auto& s : sounds_) {
        if (!s->autoStop)
            continue;
        if (s->autoStopCount != 0) {
            s->autoStopCount--;
            continue;
        }
        const uint8_t ps = s->ref ? player_->pause_state(s->ref) : 0;
        if (ps == 0 || ps == 3)
            down.push_back(s.get());
    }
    for (albw::sound::LibrarySound* s : down)
        release(s);
    for (const auto& s : sounds_) {
        if (!s->ref)
            continue;
        // 0x0040D65C reads its sound player (+0x10) as it is at this update.
        PlayerSettings on;
        if (s->playerIndex < players_.size()) {
            const albw::sound::SoundPlayer& p = players_[s->playerIndex];
            on.volume = p.volume;
            on.lowpass = p.m40;
            on.biquad_kind = p.m44;
            on.biquad_value = p.m48;
            on.main_send = p.m4C;
            on.fx_send[0] = p.m50[0];
            on.fx_send[1] = p.m50[1];
        }
        player_->set_player_settings(s->ref, on);
        // 0x0040DD34 to 0x0040DE7C: the 3D part's update, which command 8 (0x0040D65C) carries to the voices.
        s->a3d.update(s->id, s->actor);
        s->own.ambient = ambient_of(s->a3d);
        player_->set_params(s->ref, s->own);
    }
    player_->update();
    for (SoundRef r : player_->take_ended())
        for (const auto& s : sounds_)
            if (s->ref == r) {
                s->ref = 0;   // already gone from the player
                release(s.get());
                break;
            }
    // 0x00407DD8 for each sound player, then 0x0040BE4C to 0x0040C094 for the pools.
    for (Slots& p : slots_)
        sortByPriority(p.byPriority);
    for (Pool& p : pools_)
        sortByPriority(p.byPriority);
}

SoundRef GameSoundLibrary::playerSound(const albw::sound::LibrarySound& sound) const { return sound.ref; }

void GameSoundLibrary::mixFrame(int16_t* lr) {
    if (!mixer_) {
        std::memset(lr, 0, sizeof(int16_t) * 2 * kFrameSamples);
        return;
    }
    if (player_)
        player_->run_frame();
    mixer_->mix_frame(lr);
}

}  // namespace albw_audio
