// The parts the sound system's start makes (game/sound/sound_parts.h).
#include "game/sound/sound_parts.h"

#include <new>

#include "../../crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/sead/heap.h"
#include "game/sound/audio_mgr.h"
#include "game/sound/sound_library.h"
#include "game/sound/sound_system.h"

namespace albw {
namespace sound {

// 0x0010C7F8
void Ramp::set(float to, uint32_t frameCount) {
    if (value == to) {
        frames = 0;
        return;
    }
    target = to;
    frames = frameCount;
    if (frameCount != 0) {
        step = (value - to) / static_cast<float>(frameCount);
        return;
    }
    value = to;
    step = 0.0f;
    if (onDone)
        onDone->invoke(to);
}

// 0x00489AD8
void Ramp::step1() {
    if (frames == 0)
        return;
    if (--frames != 0) {
        value = value - step;
    } else {
        value = target;
        step = 0.0f;
    }
    if (onDone)
        onDone->invoke(value);
}

// 0x00489A8C
void Ramp::setBySteps(float to, float by) {
    if (albw_fcmp_eq(value, to)) {
        frames = 0;
        return;
    }
    target = to;
    const float gap = albw_f32_canon(value - to);
    step = albw_fcmp_lo(gap, 0.0f) ? albw_f32_from_bits(albw_f32_bits(by) ^ 0x80000000u) : by;
    frames = albw_f32_to_u32(gap / step) + 1u;
}

// 0x0010C4E4
Angles10C4E4::Angles10C4E4() : a04(0.785398185f), a08(0.523598790f), a0C(2.09439516f), a10(0.0f) {}

Angles10C4E4 gAngles0079D15C;

// 0x00408BD8
int32_t Angles10C4E4::ambientPriority(const Part10C51C& manager, const Sound3DParam& arg, uint32_t id) {
    AmbientParam out;
    uint32_t flags = 0x1000000u;
    if (arg.flags & 2)
        flags |= flags >> 23;
    updateAmbientParam(manager, arg, id, flags, out);   // slot +0x10
    return out.priority;
}

// 0x00408F94
int32_t Part10C51C::ambientPriority(const Sound3DParam& arg, uint32_t id) const {
    if (!angles)
        return 0;
    return angles->ambientPriority(*this, arg, id);   // the engine's slot +0x0C
}

// 0x0040D9A0
int32_t AmbientInfo::requiredPriority(uint32_t id) const {
    if (!manager)
        return 0;
    return manager->ambientPriority(*arg, id);   // the manager's slot +0x0C
}

// The 3x4 identity the static initializer 0x005A8630 stores at 0x007A96F0 (0x005A8708 to 0x005A8738: 1.0f and 0.0f).
const float kIdentity007A96F0[12] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};

// 0x00109994
Entry109994::Entry109994(uint32_t address3ds)
    : disposer(nullptr, sead::IDisposer::HeapNullOption::CurrentHeap, address3ds + 4) {
    part = game_new<Part109994>();
}

Entry109994::~Entry109994() {
    notPorted(0x00109A5C);   // its destructor, by its vtable's slot 0 (0x006CE070): not read
}

// 0x001078C0
Pool1078C0::Pool1078C0()
    : hook34(this),
      delegate38(&hook34, &Pool1078C0Hook::call002974F0),
      hook48(this),
      delegate4C(&hook48, &Pool1078C0Hook::call002975CC),
      ramp5C(1.0f),
      ramp74(1.0f) {
    entries.allocBuffer(0x60);
    entries.constructAllAt(0x60);
    list14.offset = 0x18;
    list24.offset = 0x18;
    for (int32_t i = 0; i < entries.size(); ++i)
        list14.pushBack(&entries.at(i)->node);
    ramp74.onDone = &delegate4C;
}

// 0x00109A64
Entry109A64::Entry109A64()
    : delegates{{this, &Entry109A64::handle0048BCD8},
                {this, &Entry109A64::handle001DFEB4},
                {this, &Entry109A64::handle001DF678},
                {this, &Entry109A64::handle001DF968},
                {this, &Entry109A64::handle001DF7F0}} {
    ramps.allocBuffer(5);
    ramps.constructAll(5, 1.0f);
    for (int32_t i = 0; i < 5; ++i) {
        Ramp* r = i < ramps.size() ? ramps.at(i) : nullptr;
        if (!r)
            originalFaults(0x0010C7F8, "a ramp the entry had no slot for");   // its value read through null
        r->set(0.0f, 0);
    }
    for (int32_t i = 0; i < 5; ++i)   // all five are there: the loop above faults without them
        ramps.at(i)->onDone = &delegates[i];
}

// 0x0048BCD8 (falling into 0x0048BCE0): the first ramp's: its sound's float +0xC8 (0x0040DB44) given the value, when its
// handle holds one.
void Entry109A64::handle0048BCD8(float value) {
    if (!handle)
        originalFaults(0x0048BCE0, "an entry with no handle");
    if (handle->sound)
        soundLibrary().setSoundC8(*handle->sound, value);   // 0x0040DB44
}
// 0x001DFEB4: the second ramp's: its sound's float +0xE4 (0x0040D8C0) given the value, when its handle holds one.
void Entry109A64::handle001DFEB4(float value) {
    if (!handle)
        originalFaults(0x001DFEB8, "an entry with no handle");
    if (handle->sound)
        soundLibrary().setSoundE4(*handle->sound, value);
}
// 0x001DF678: the third ramp's: its sound's float +0xD0 (0x0040D5E4) given the value, when its handle holds one.
void Entry109A64::handle001DF678(float value) {
    if (!handle)
        originalFaults(0x001DF67C, "an entry with no handle");
    if (handle->sound)
        soundLibrary().setSoundD0(*handle->sound, value);
}
// 0x001DF968: the fourth ramp's: its sound's float +0xDC (0x0040E1B0 with 0) given the value, when its handle holds
// one.
void Entry109A64::handle001DF968(float value) {
    if (!handle)
        originalFaults(0x001DF970, "an entry with no handle");
    if (handle->sound)
        soundLibrary().setSoundDC(*handle->sound, 0, value);
}
// 0x001DF7F0: the fifth ramp's: its sound's float +0xE0 (0x0040E1B0 with 1) given the value, when its handle holds
// one.
void Entry109A64::handle001DF7F0(float value) {
    if (!handle)
        originalFaults(0x001DF7F8, "an entry with no handle");
    if (handle->sound)
        soundLibrary().setSoundDC(*handle->sound, 1, value);   // 0x0040E1B0
}

// 0x00107AF8
Pool107AF8::Pool107AF8() {
    entries.allocBuffer(0x80);
    entries.constructAll(0x80);
    list14.offset = 8;
    list24.offset = 8;
    for (int32_t i = 0; i < entries.size(); ++i)
        list14.pushBack(&entries.at(i)->node);
}

// 0x0010A4CC
Entry10A4CC::Entry10A4CC() : ramps{Ramp(1.0f), Ramp(0.0f), Ramp(0.0f), Ramp(0.0f), Ramp(0.0f)} {
    list08.offset = 0x10;
}

// 0x00107E6C
Pool107E6C::Pool107E6C() {
    list34 = game_new<List10B368>();
    entries.allocBuffer(0x20);
    entries.constructAll(0x20);
    list14.offset = 0;
    list24.offset = 0;
    for (int32_t i = 0; i < entries.size(); ++i)
        list14.pushBack(&entries.at(i)->node);
}

// 0x0010B6E0
Part10B6E0::Part10B6E0(uint32_t address3ds) : cs(address3ds + 0x70) {
    list60.offset = 4;
}

// 0x0048F260
void Part10B6E0::destroy() {
    this->~Part10B6E0();
    sead::freeBlock(this);
}

// 0x0048EF78
void Part10B6E0::start() {
    params.m00 = m08;
    params.m08 = m10;
    params.m10 = m0C;
    params.m14 = m14;
    params.m04 = m24;
    params.m1C = m25;
    params.m1D = m26;
    params.m20 = m28;
    params.m1E = m2C;
    paramsSet = 1;
    SoundLibrary& library = soundLibrary();
    if (!userWorkOnly) {
        library.startSnd();   // slot +0x3C, 0x003DE268 in both vtables
        workSize = library.systemWorkSize(params);
        work = sead::allocFromHeap(workSize, workHeap, 0x20, workSize);
        library.startSystem(params, work, workSize);
        started = 1;
        return;
    }
    const uint32_t userSize = library.userWorkSize(params);
    userWork = sead::allocFromHeap(userSize, workHeap, 0x20, userSize);
    library.setUserWork(params, userWork, userSize);
    SystemParams sized = params;   // sized with +0x0C and +0x18 cleared
    sized.m0C = 0;
    sized.m18 = 0;
    workSize = library.systemWorkSize(sized);
    work = sead::allocFromHeap(workSize, workHeap, 0x20, workSize);
}

// 0x0048F20C
void Part10B6E0::stop() {
    SoundLibrary& library = soundLibrary();
    library.finishSystem();   // 0x0040855C
    library.finishSnd();      // slot +0x40
    sead::freeBlock(work);    // 0x0058FA08, nothing for none
    work = nullptr;
    sead::freeBlock(userWork);
    userWork = nullptr;
    paramsSet = 0;
    started = 0;
}

// 0x0048F1EC
bool Part10B6E0::busFree(int8_t busId) const { return soundLibrary().effectBusFree(busId == 1 ? 1 : 0); }

// 0x0048F094
void Part10B6E0::clearEffect(int8_t busId, int32_t frames) { soundLibrary().clearEffect(busId == 1 ? 1 : 0, frames); }

// 0x0048F0B0
bool Part10B6E0::appendEffect(int8_t busId, EffectHolder* holder) {
    const int32_t bus = busId == 1 ? 1 : 0;
    if (!holder)   // the holder's type test (its slot +0x04) is passed by every holder; null's kind is read
        originalFaults(0x0048F130, "an effect handed to a bus with no holder");
    const uint8_t kind = holder->kind;
    if (!holder->wrapper)
        originalFaults(0x0048F138, "an effect handed to a bus with no wrapper");
    void* effect = holder->wrapper->effectObject();
    SoundLibrary& library = soundLibrary();
    switch (kind) {
    case 5:
        return library.appendDspReverb(bus, *static_cast<DspReverb*>(effect),
                                       static_cast<const DspReverbParameter*>(holder->wrapper->param()));
    case 6:
        return library.appendDspDelay(bus, *static_cast<DspDelay*>(effect),
                                      static_cast<const DspDelayParameter*>(holder->wrapper->param()));
    // Only kinds 5 and 6 get a wrapper (makeEffect), so nw::snd's processor-side and plain AppendEffect are never
    // reached.
    case 3:
        notPorted(0x004083B0);
    case 4:
        notPorted(0x00408368);
    default:
        notPorted(0x004083F8);
    }
}

// 0x00107CFC over 0x0010B6E0 (and 0x0010B6D4 with 4 and 3, the base's values again)
Part107CFC::Part107CFC(uint32_t address3ds) : Part10B6E0(address3ds) {
    m24 = 1;
}

// 0x00321368
void Part107CFC::start() {
    Part10B6E0::start();
    SoundLibrary& library = soundLibrary();
    library.setMasterVolume(1.0f);
    library.snd003DE2D0(0);
    const int32_t mode = library.sndOutputMode();
    if (mode == 0 || mode == 1 || mode == 2)
        library.setOutputMode(mode);
}

// 0x0010B64C (and 0x0010C67C for its +0x04)
Part10B64C::Part10B64C(uint32_t address3ds) : self10(this), cs(address3ds + 0x14C) {
    void* block = sead::allocFromCurrentHeap(Part10CAAC::k3dsSize, sizeof(Part10CAAC));
    part140 = block ? new (block) Part10CAAC() : nullptr;
}

// 0x0048EEB0 over 0x0048EEC0. The vtable words it sets back (+0x00, +0x04, +0x11C, and 0x0040C55C's in nw::snd's
// archive player) have no counterpart in the native object.
void Part10B64C::destroy() {
    sead::freeBlock(streamBuffer);
    streamBuffer = nullptr;
    sead::freeBlock(playerBuffer);
    playerBuffer = nullptr;
    sead::freeBlock(userBuffer);
    userBuffer = nullptr;
    if (soundHeap) {
        soundLibrary().releaseSoundHeap(*this);
        soundHeap = nullptr;
    }
    if (part140) {
        part140->destroy();
        part140 = nullptr;
    }
    this->~Part10B64C();   // the lock (0x0049116C)
    sead::freeBlock(this);
}

// 0x0048ED90
void Part10B64C::stop() {
    SoundLibrary& library = soundLibrary();
    if (!library.playerAvailable(*this))
        return;
    stopAllSounds(0);   // 0x0048ED44's loop, inlined
    if (!part140)
        originalFaults(0x004957AC, "the archive player stopped with no sound data manager");
    part140->m228 = 0;   // 0x004957A8 with 0: stored, nothing more
    if (soundHeap) {
        library.releaseSoundHeap(*this);
        soundHeap = nullptr;
    }
    library.finishPlayer(*this);   // 0x0040C0CC, twice
    library.finishPlayer(*this);
    sead::freeBlock(playerBuffer);
    playerBuffer = nullptr;
    sead::freeBlock(streamBuffer);
    streamBuffer = nullptr;
    part140->finish();
}

// 0x0048ECF4
void Part10B64C::calc() {
    SoundLibrary& library = soundLibrary();
    if (!library.systemStarted())
        return;
    if (m168) {
        cs.lock();
        library.updatePlayer(*this);
        cs.unlock();
    } else {
        library.updatePlayer(*this);
    }
}

// 0x00320F20
void Part107C90::calc() {
    if (!soundLibrary().systemStarted())
        return;
    for (int32_t i = 0; i < volumes.size(); ++i)
        volumes.at(i)->step1();
    if (!SoundSystem::sInstance)
        originalFaults(0x004E9A10, "no sound system");
    SoundSystem::sInstance->startFrame();   // 0x004E9A08
    Part10B64C::calc();   // 0x0048ECF4
    SoundSystem::sInstance->endFrame();   // 0x0025BF64
}

// 0x004957DC. +0x220, +0x224 and +0x22C are set only by nw::snd's archive opens (0x004959A8, 0x00495834, 0x00495B14),
// which the library answers without them (docs/sound.md, "The audio manager"): they stay 0 here.
void Part10CAAC::finish() {
    if (m22C)
        notPorted(0x0040959C);
    if (m220)
        notPorted(0x00495814);
    if (m224)
        notPorted(0x00495828);
}

// 0x00495C2C
void Part10CAAC::destroy() {
    finish();
    this->~Part10CAAC();
    sead::freeBlock(this);
}

namespace {

bool openArchive(Part10B64C& player) {
    if (!player.part140)
        originalFaults(0x0057F264, "no sound data manager");
    return soundLibrary().hasArchive(*player.part140);
}

}  // namespace

// 0x0048EB14
void Part10B64C::setUp(float scale, uint32_t userArg, uint32_t streamArg, sead::Heap* heap) {
    const bool archive = openArchive(*this);
    const uint32_t need = soundLibrary().playerMemSize(*this, archive);
    playerNeed = need;
    const uint32_t size = need ? albw_f32_to_u32(float(need) * scale) : 0;
    allocate(archive, size, userArg, streamArg, heap);
}

// 0x0048EB80
void Part10B64C::setUpWith(uint32_t extra, uint32_t userArg, uint32_t streamArg, sead::Heap* heap) {
    const bool archive = openArchive(*this);
    const uint32_t need = soundLibrary().playerMemSize(*this, archive);
    playerNeed = need;
    allocate(archive, need ? need + extra : 0, userArg, streamArg, heap);
}

// 0x0048EBE8
void Part10B64C::allocate(bool archive, uint32_t size, uint32_t userArg, uint32_t streamArg, sead::Heap* heap) {
    SoundLibrary& library = soundLibrary();
    const uint32_t stream = library.streamBufferSize(*this, archive, streamArg);
    streamBuffer = sead::allocFromHeap(stream, heap, 0x20, stream);
    if (size == 0) {
        playerBuffer = nullptr;
    } else {
        playerBuffer = sead::allocFromHeap(size, heap, 0x20, size);
        if (userArg) {
            userSize = library.userAreaSize(*this, archive, (userArg + 0x1F) & ~0x1Fu);
            userBuffer = sead::allocFromHeap(userSize, heap, 0x20, userSize);
        }
    }
    const PlayerSetup setup{archive,    part140,  streamBuffer, stream,   playerBuffer,
                            size,       userBuffer, userSize,   streamArg};
    library.setUpPlayer(*this, setup);
    streamSize = stream;
    playerSize = size;
}

// 0x0048ED44, each sound player through 0x00409F74 (the index's low 24 bits)
void Part10B64C::stopAllSounds(int32_t frames) {
    for (uint32_t i = 0; i < playerCount; ++i)
        soundLibrary().stopAllSounds(players[(i + 0x04000000u) & 0x00FFFFFFu], frames);
}

// 0x004991E4 into 0x004991F0
void Archive1097A4::open(AudioMgr* mgr_) {
    mgr = mgr_;
    if (!mgr)
        originalFaults(0x00499200, "the archive opened with no audio manager");
    Part10B64C* player = mgr->player;   // its type test (0x0057E4A4) passes every archive player
    sead::Heap* h = heap ? heap : sead::HeapMgr::getCurrentHeap();
    if (kind != 1 && kind != 2 && kind != 3)
        return;
    if (!player)
        originalFaults(kind == 2 ? 0x004992C8 : kind == 1 ? 0x004992AC : 0x00499294,
                       "the archive opened with no archive player");
    if (!player->part140)   // the opens build the archive and hand it to the data manager (not ported, nw::snd's)
        notPorted(kind == 1 ? 0x004959A8 : kind == 2 ? 0x00495B14 : 0x00495834);
    soundLibrary().openArchive(*player->part140, kind, *this, h);
}

// 0x004992EC into 0x004992F4
void Archive1097A4::setUp() {
    if (!mgr)
        originalFaults(0x00499308, "the archive player set up with no audio manager");
    Part10B64C* player = mgr->player;
    sead::Heap* h = heap ? heap : sead::HeapMgr::getCurrentHeap();
    if (!player)
        originalFaults(extra ? 0x0048EB98 : 0x0048EB1C, "the archive player set up with none");
    if (extra)
        player->setUpWith(extra, m18, m1C, h);
    else
        player->setUp(scale, m18, m1C, h);
    soundLibrary().makeSoundHeap(*player, soundHeapSize, h);
}

// 0x0048CB18
void Part1095EC::start(AudioMgr* mgr_, sead::Heap* heap) {
    if (started)
        return;
    mgr = mgr_;
    const uint32_t size = uint32_t(busCount) << 2;
    buses = static_cast<EffectBus**>(sead::allocFromHeap(size, heap, 4, std::size_t(size) * 2));
    for (int32_t i = 0; i < busCount; ++i) {
        EffectBus* bus = game_new_in<EffectBus>(heap, 4, mgr_, int8_t(i));
        if (!buses)
            originalFaults(0x0048CBD8, "no room for the aux buses' array");
        buses[i] = bus;
    }
    started = 1;
}

// 0x0048CEC0
void Part1095EC::stop() {
    if (!started)
        return;
    for (int32_t i = 0; i < busCount; ++i) {
        EffectBus* bus = buses[i];
        if (bus->running.size() != 0) {
            if (!bus->owner->framework)
                originalFaults(0x0048CF04, "a bus's effects cleared with no framework part");
            bus->owner->framework->clearEffect(bus->busId, 0);
        }
        bus->waiting.clear();
        bus->running.clear();
        bus->leaving.clear();
    }
    started = 0;
}

namespace {

// The inlined ObjArray buffer of 0x00320F90: `n` slots and pointers from the current heap, nothing for none.
template <class T>
void allocSlots(sead::ObjArray<T>& a, int32_t n) {
    if (n > 0)
        a.allocBuffer(n);
}

// The inlined ObjArray insert of 0x00320F90: room checked (0x0010B3C0), the pointers from `idx` moved up one, the
// object made in the next free slot (a null pointer when none is left), the count raised.
template <class T, class... Args>
void insertAt(sead::ObjArray<T>& a, int32_t idx, const Args&... args) {
    if (!a.checkInsert(idx, 1))
        return;
    for (int32_t i = a.ptrNum; i > idx; --i)
        a.ptrs[i] = a.ptrs[i - 1];
    T* made = nullptr;
    if (typename sead::ObjArray<T>::FreeSlot* slot = a.freeHead) {
        a.freeHead = slot->next;
        made = new (static_cast<void*>(slot)) T(args...);
    }
    a.ptrs[idx] = made;
    a.ptrNum += 1;
}

template <class T>
T* atOrNull(const sead::ObjArray<T>& a, uint32_t i) {
    return uint32_t(a.ptrNum) > i ? a.at(int32_t(i)) : nullptr;
}

}  // namespace

// 0x00320F90
void Part107C90::buildPlayerVolumes() {
    const int32_t n = int32_t(playerCount);
    allocSlots(volumes, n);
    volumes.constructAll(n, 1.0f);   // the inlined fill at index 0 (no pointers to move: the array is new)
    allocSlots(playerVolumes, n);
    for (uint32_t i = 0; i < uint32_t(n); ++i)
        insertAt(playerVolumes, int32_t(i), SoundSystem::playerAt(i));
    allocSlots(setters, n);
    for (uint32_t i = 0; i < uint32_t(n); ++i) {
        insertAt(setters, int32_t(i), atOrNull(playerVolumes, i), &PlayerVolume::set);
        Ramp* ramp = atOrNull(volumes, i);
        if (!ramp)
            originalFaults(0x00321338, "a sound player with no volume ramp");
        ramp->onDone = atOrNull(setters, i);
    }
}

// 0x00320E80
void Part107C90::setPlayerVolume(uint32_t id, uint32_t frames, float value) {
    if (id < 0x04000000u || uint32_t(playerCount + 0x04000000u) <= id)
        return;
    Ramp* ramp = atOrNull(volumes, id - 0x04000000u);
    if (!ramp)
        originalFaults(0x0010C7F8, "a sound player with no volume ramp");
    ramp->set(value, frames);
}

namespace {

EffectHolder* holderOf(sead::ListNode* node) {
    return reinterpret_cast<EffectHolder*>(reinterpret_cast<char*>(node) - offsetof(EffectHolder, node));
}

}  // namespace

// 0x0048CBFC
void Part1095EC::calc() {
    if (!buses)
        return;
    for (int32_t i = 0; i < busCount; ++i) {
        EffectBus* bus = buses[i];
        if (!bus)
            originalFaults(0x0048CC28, "an aux bus there was no room for");
        if (bus->leaving.count == 0)
            continue;
        if (!bus->owner->framework)
            originalFaults(0x0048CC40, "an audio manager with no framework part");
        if (!bus->owner->framework->busFree(bus->busId))
            continue;
        for (sead::ListNode* n = bus->leaving.front(); n != bus->leaving.end(); n = n->next)
            holderOf(n)->releaseBuffer();
        bus->leaving.clear();
    }
    for (int32_t i = 0; i < busCount; ++i) {
        EffectBus* bus = buses[i];
        if (bus->leaving.count != 0)
            continue;
        if (!bus->owner->framework)
            originalFaults(0x0048CCD0, "an audio manager with no framework part");
        if (bus->owner->framework->busFree(bus->busId) && !bus->m3C)
            bus->startWaiting();
    }
}

// 0x0048CA2C
void EffectBus::startWaiting() {
    if (waiting.count == 0)
        return;
    for (sead::ListNode* n = waiting.front(); n != waiting.end();) {
        sead::ListNode* const next = n->next;
        EffectHolder* holder = holderOf(n);
        n->erase_();
        waiting.count -= 1;
        holder->releaseBuffer();
        if (holder->attachBuffer()) {
            if (owner->framework->appendEffect(busId, holder))
                running.pushBack(n);
            else
                holder->releaseBuffer();
        }
        n = next;
    }
    waiting.clear();
}

// 0x0048C990
void EffectBus::moveHolders(sead::OffsetList& to, sead::OffsetList& from, bool release) {
    if (from.count == 0)
        return;
    for (sead::ListNode* n = from.front(); n != from.end();) {
        sead::ListNode* const next = n->next;
        from.erase(n);
        if (release)
            holderOf(n)->releaseBuffer();
        to.pushBack(n);
        n = next;
    }
    from.clear();
}

// 0x0048CE44
void Part1095EC::holdEffects(int32_t frames) {
    for (int32_t i = 0; i < busCount; ++i) {
        if (!buses)
            originalFaults(0x0048CE6C, "no aux buses yet");
        EffectBus* bus = buses[i];
        if (!bus)
            originalFaults(0x0048CE70, "an aux bus there was no room for");
        if (bus->running.count != 0) {
            if (!bus->owner)
                originalFaults(0x0048CE84, "an aux bus with no audio manager");
            if (!bus->owner->framework)
                originalFaults(0x0048CE88, "an audio manager with no framework part");
            bus->owner->framework->clearEffect(bus->busId, frames);
            EffectBus::moveHolders(bus->waiting, bus->running, false);
        }
        bus->m3C = 1;
    }
}

// 0x0048CE10
void Part1095EC::releaseEffects() {
    for (int32_t i = 0; i < busCount; ++i) {
        if (!buses)
            originalFaults(0x0048CE28, "no aux buses yet");
        if (!buses[i])
            originalFaults(0x0048CE30, "an aux bus there was no room for");
        buses[i]->m3C = 0;
    }
}

// 0x0048CD0C
bool Part1095EC::appendEffect(int32_t bus, EffectHolder* holder, sead::Heap* heap) {
    if (!holder->heap)
        holder->heap = heap;
    if (!buses)
        originalFaults(0x0048CD24, "no aux buses yet");
    EffectBus* b = buses[bus];
    if (b->leaving.count != 0 || b->m3C != 0) {
        sead::ListNode& node = holder->node;
        if (node.next || node.prev) {
            node.erase_();
            b->leaving.count -= 1;
        }
        b->waiting.pushBack(&holder->node);
        return true;
    }
    if (!holder->attachBuffer())
        return false;
    if (!b->owner)
        originalFaults(0x0048CDBC, "an aux bus with no audio manager");
    if (!b->owner->framework)
        originalFaults(0x0048CDC0, "an audio manager with no framework part");
    if (b->owner->framework->appendEffect(b->busId, holder)) {
        b->running.pushBack(&holder->node);
        return true;
    }
    holder->releaseBuffer();
    return false;
}

// 0x001064F8 over 0x0010B418
Part1064F8::Part1064F8() : matrix{}, m5C{}, m90{} {
    part0C = game_new<Part10C51C>();
    params = game_new<Params10C5EC>();
    part18 = game_new<Part109D78>(this, &m5C[9]);
    if (void* b = sead::allocFromCurrentHeap(Floats6::k3dsSize, sizeof(Floats6)))
        floats1C = new (b) Floats6{6.0f, 0.0f, 3.0f, 0, 0.25f, 0.5f};
    if (void* b = sead::allocFromCurrentHeap(Floats6::k3dsSize, sizeof(Floats6)))
        floats20 = new (b) Floats6{6.0f, 4.0f, 3.0f, 0, 0.25f, 0.5f};
    if (void* b = sead::allocFromCurrentHeap(Floats6::k3dsSize, sizeof(Floats6)))
        floats24 = new (b) Floats6{50.0f, 25.0f, 25.0f, 0, 0.25f, 0.5f};
    for (int i = 0; i < 12; ++i)
        matrix[i] = kIdentity007A96F0[i];   // 0x001119F4
    const float fill[12] = {0.0f, 0.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f};
    for (int i = 0; i < 12; ++i)
        m5C[i] = fill[i];
    m90[0] = 20.0f;
    m90[1] = 0.0f;
    m90[2] = m90[3] = 25.0f;
    useFirstFloats();   // 0x0014A0FC's body, inlined
}

void Part1064F8::giveFloats(const Floats6* f) {
    if (!params)
        originalFaults(0x0010C5A0, "no Params10C5EC");
    params->m48 = f->m00;
    params->m4C = f->m04;
    params->m50 = f->m08;
    params->m54 = f->m0C;
    params->m58 = f->m10;
    params->m5C = f->m14;
}

void Part1064F8::useFirstFloats() {
    if (!part18)
        originalFaults(0x00109D70, "no Part109D78");
    part18->m48 = 1;   // 0x00109D6C
    if (!floats1C)
        originalFaults(0x0010C59C, "no first Floats6");
    giveFloats(floats1C);
    mA0 = 1;
}

void Part1064F8::useSecondFloats() {
    if (!part18)
        originalFaults(0x002569E4, "no Part109D78");
    part18->m48 = 0;   // 0x002569E0
    if (!floats20)
        originalFaults(0x0010C59C, "no second Floats6");
    giveFloats(floats20);
    mA0 = 0;
}

void Part1064F8::useThirdFloats() {
    if (!part18)
        originalFaults(0x002569E4, "no Part109D78");
    part18->m48 = 0;   // 0x002569E0
    if (!floats24)
        originalFaults(0x0010C59C, "no third Floats6");
    giveFloats(floats24);
    mA0 = 0;
}

// 0x00109D78
Part109D78::Part109D78(Part1064F8* owner_, float* at80_) : owner(owner_), at80(at80_), ramp(1.0f) {}

// 0x0010A464
Part10A464::Part10A464(uint32_t address3ds) : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds) {}

// 0x0048C6A0
void Part1064F8::start(AudioMgr* mgr, sead::Heap* heap) {
    if (!mgr)
        originalFaults(0x0048C6B0, "the 3D manager started with no audio manager");
    Part10B64C* player = mgr->player;   // its type test (0x0057E4A4) passes every archive player
    if (!player)
        originalFaults(0x0048C70C, "the 3D manager started with no archive player");
    if (!player->part140)
        originalFaults(0x0057F264, "no sound data manager");
    SoundLibrary& library = soundLibrary();
    if (!library.hasArchive(*player->part140))
        originalFaults(0x00569658, "no open sound archive");
    if (!library.archiveAvailable(*player->part140))
        return;
    // part0C is never null here: the sound system's start stops without it (0x001064E0)
    const uint32_t size = library.sound3DWorkSize(*part0C);
    work = sead::allocFromHeap(size, heap, 0x20, size);
    if (!library.startSound3D(*part0C, work, size))
        return;
    if (!params)
        originalFaults(0x00112368, "the 3D manager's listener with no parameters");
    part0C->listeners.insertAfter(&params->link, part0C->listenerCount);   // 0x00112364
}

// 0x0048C7A0. part0C is never null: the sound system's start stops without it (0x001064E0).
void Part1064F8::stop() {
    soundLibrary().finishSound3D(*part0C);
    sead::freeBlock(work);
    work = nullptr;
}

Fade007A3AAC gFade007A3AAC;

// 0x00493D8C
void Part493EAC::update() {
    const Fade007A3AAC& f = gFade007A3AAC;
    float value = f.to;
    if (f.frame < f.frames)
        value = (f.to - f.from) * float(f.frame) / float(f.frames) + f.from;
    if (state == 1) {
        if (value == 0.0f) {
            state = 2;
            return;
        }
    } else if (state == 2) {
        return;
    }
    if (m08 != 1 || !(value == 0.0f))
        return;
    if (!mgr)
        originalFaults(0x00493E08, "the third part updated with no audio manager");
    Part10B64C* player = mgr->player;   // its type test (0x0057E4A4) passes every archive player
    if (!player)
        originalFaults(0x0048ED50, "every sound stopped with no archive player");
    player->stopAllSounds(0);
    m08 = 2;
}

// 0x0057EE84
bool Part493EAC::slot14() const {
    if (m08)
        return true;
    if (!mgr)
        originalFaults(0x0057E05C, "the third part asked with no audio manager");
    return mgr->anyMemberSlot2C();
}

}  // namespace sound
}  // namespace albw
