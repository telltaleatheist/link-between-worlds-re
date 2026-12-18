// The parts the sound system's start makes (game/sound/sound_parts.h).
#include "game/sound/sound_parts.h"

#include <new>

#include "../../crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/sead/heap.h"
#include "game/sound/audio_mgr.h"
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

// 0x0010C4E4
Angles10C4E4::Angles10C4E4() : a04(0.785398185f), a08(0.523598790f), a0C(2.09439516f), a10(0.0f) {}

Angles10C4E4 gAngles0079D15C;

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

void Pool1078C0Hook::call002974F0(float) {
    notPorted(0x002974F0);
}

void Pool1078C0Hook::call002975CC(float) {
    notPorted(0x002975CC);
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
    node20.next = &node20;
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

void Entry109A64::handle0048BCD8(float) {
    notPorted(0x0048BCD8);
}
void Entry109A64::handle001DFEB4(float) {
    notPorted(0x001DFEB4);
}
void Entry109A64::handle001DF678(float) {
    notPorted(0x001DF678);
}
void Entry109A64::handle001DF968(float) {
    notPorted(0x001DF968);
}
void Entry109A64::handle001DF7F0(float) {
    notPorted(0x001DF7F0);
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

void Part10B6E0::stop() { notPorted(0x0048F20C); }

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

void Part10B64C::destroy() { notPorted(0x0048EEC0); }

void Part10B64C::stop() { notPorted(0x0048ED90); }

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

void Part1095EC::stop() { notPorted(0x0048CEC0); }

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
Part1064F8::Part1064F8() : matrix{}, m5C{} {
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
    const float fill[17] = {0.0f, 0.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
                            0.0f, 1.0f, 0.0f, 0.0f, 20.0f, 0.0f, 25.0f, 25.0f};
    for (int i = 0; i < 17; ++i)
        m5C[i] = fill[i];
    // 0x00109D6C
    if (!part18)
        originalFaults(0x00109D70, "no Part109D78");
    part18->m48 = 1;
    // 0x0010C58C: the first Floats6 into the parameters
    if (!floats1C)
        originalFaults(0x0010C59C, "no first Floats6");
    if (!params)
        originalFaults(0x0010C5A0, "no Params10C5EC");
    params->m48 = floats1C->m00;
    params->m4C = floats1C->m04;
    params->m50 = floats1C->m08;
    params->m54 = floats1C->m0C;
    params->m58 = floats1C->m10;
    params->m5C = floats1C->m14;
    mA0 = 1;
}

// 0x00109D78
Part109D78::Part109D78(Part1064F8* owner_, float* at80_) : owner(owner_), at80(at80_), ramp(1.0f) {}

// 0x0010A464
Part10A464::Part10A464(uint32_t address3ds) : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds) {}

Part10A464::~Part10A464() {
    notPorted(0x0010A4C8);   // its destructor, by its vtable's slot 0 (0x006D68BC): not read
}

// 0x00107D38
const Commands107D38::Command Commands107D38::kCommands[17] = {
    &Commands107D38::command003217B0, &Commands107D38::command00321738, &Commands107D38::command0032181C,
    &Commands107D38::command00321800, &Commands107D38::command0032140C, &Commands107D38::command00321610,
    &Commands107D38::command0032153C, &Commands107D38::command00321690, &Commands107D38::command00321634,
    &Commands107D38::command00321560, &Commands107D38::command00321570, &Commands107D38::command00321650,
    &Commands107D38::command003213FC, &Commands107D38::command003214AC, &Commands107D38::command003214F4,
    &Commands107D38::command00321678, &Commands107D38::command00321660};

Commands107D38::Commands107D38() {
    for (int i = 0; i < 17; ++i) {
        commands[i].object = this;
        commands[i].method = kCommands[i];
    }
}

void Commands107D38::command003217B0() { notPorted(0x003217B0); }
void Commands107D38::command00321738() { notPorted(0x00321738); }
void Commands107D38::command0032181C() { notPorted(0x0032181C); }
void Commands107D38::command00321800() { notPorted(0x00321800); }
void Commands107D38::command0032140C() { notPorted(0x0032140C); }
void Commands107D38::command00321610() { notPorted(0x00321610); }
void Commands107D38::command0032153C() { notPorted(0x0032153C); }
void Commands107D38::command00321690() { notPorted(0x00321690); }
void Commands107D38::command00321634() { notPorted(0x00321634); }
void Commands107D38::command00321560() { notPorted(0x00321560); }
void Commands107D38::command00321570() { notPorted(0x00321570); }
void Commands107D38::command00321650() { notPorted(0x00321650); }
void Commands107D38::command003213FC() { notPorted(0x003213FC); }
void Commands107D38::command003214AC() { notPorted(0x003214AC); }
void Commands107D38::command003214F4() { notPorted(0x003214F4); }
void Commands107D38::command00321678() { notPorted(0x00321678); }
void Commands107D38::command00321660() { notPorted(0x00321660); }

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

void Part1064F8::stop() { notPorted(0x0048C7A0); }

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
