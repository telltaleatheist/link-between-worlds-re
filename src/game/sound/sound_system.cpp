// The game's sound system's start (game/sound/sound_system.h).
#include "game/sound/sound_system.h"

#include <new>

#include "game/common/not_ported.h"
#include "game/sead/heap.h"
#include "game/sead/task.h"

namespace albw {
namespace sound {

SoundSystem* SoundSystem::sInstance = nullptr;
sead::SingletonDisposer<SoundSystem>* SoundSystem::sSingletonDisposer_ = nullptr;
uint32_t g00714CB8 = 0;
const char kSoundArchivePath[] = "rom:/World/Sound/Jack.bcsar";

namespace {

// `new T` from the current heap for a class that needs its own 3DS address (a disposer among its members).
template <class T>
T* newAt() {
    void* block = sead::allocFromCurrentHeap(T::k3dsSize, sizeof(T));
    return block ? new (block) T(sead::Heap::address3ds(block)) : nullptr;
}

}  // namespace

// 0x00103230
SoundSystem* SoundSystem::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(SoundSystem));
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        // The disposer is made and kept before the rest of the start runs, as in the original.
        SoundSystem* s = new (block) SoundSystem(heap, sead::Heap::address3ds(block));
        sInstance = s;
    }
    return sInstance;
}

void SoundSystem::deleteSingleton_() {
    notPorted(0x00103294);   // the disposer's destructor (its vtable 0x006F80D8): not read
}

// 0x0014A0E8, 0x0014A0F4
void SoundSystem::setPlayer(SoundSystem* self, player::Player* player) {
    if (!self)
        originalFaults(0x0014A0E8, "no sound system given Link");
    self->player = player;
    if (!self->part34)
        originalFaults(0x0014A0F4, "Link given to a sound system with no 3D engine's part");
    self->part34->player = player;
}

// 0x00105DBC
SoundSystem::SoundSystem(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds) {
    sSingletonDisposer_ = &singletonDisposer;
    part20 = newAt<Part107CFC>();
    part24 = newAt<Part107C90>();
    links = game_new<Links109758>();
    archive = game_new<Archive1097A4>();
    part30 = game_new<Part1095EC>();
    part34 = game_new<Part1064F8>();
    pool38 = game_new<Pool1078C0>();
    pool3C = game_new<Pool107AF8>();
    ring40 = game_new<Ring106FC4>();
    list44 = game_new<List107AE0>();
    pool48 = game_new<Pool107E6C>();
    machine2 = game_new<MusicMachine2>();
    machine1 = newAt<MusicMachine1>();
    commands = game_new<Commands107D38>();
    if (!links)
        originalFaults(0x00105F88, "no Links109758");
    links->framework = part20;
    links->player = part24;
    if (!archive)
        originalFaults(0x00109798, "no Archive1097A4");   // in 0x00109790
    archive->setPath(sead::SafeString(kSoundArchivePath));
    if (!part30)
        originalFaults(0x0010F1E4, "no Part1095EC");      // its node (at 0 + 4) linked by 0x0010F1DC
    links->append(&part30->node);
    links->holder = archive;
    // 0x001064D0: the first part of Part1064F8 points at its Part109D78 instead of the static angles
    if (!part34)
        originalFaults(0x001064D4, "no Part1064F8");
    if (!part34->part0C)
        originalFaults(0x001064E0, "no Part10C51C");
    part34->part0C->angles = part34->part18;
    part34->part0C->m24 = 5.66666651f;   // 0x0010B40C: the word 0x40B55555
    links->append(&part34->node);
    g00714CB8 = 14;
}

// 0x00407880. The original has no call to the init: its last instruction runs on into 0x0040789C, so a search for
// the init's callers misses this way in. The call here stands for that.
void SoundSystem::setUpActor(Part10C428& actor) const {
    actor.initialize(part24);
}

// 0x00409F74
SoundPlayer* Part10B64C::playerById(uint32_t id) const { return players + (id & 0x00FFFFFFu); }

// 0x00588A64, which goes on to 0x00409F74 with the type 4 added (cleared again there).
SoundPlayer* SoundSystem::playerAt(uint32_t index) {
    Part107C90* player = sInstance->part24;
    if (!player)
        originalFaults(0x00588A68, "no archive player");
    if (index >= player->playerCount)
        return nullptr;
    return player->playerById(index + 0x04000000u);
}

// 0x00409F64, which runs on into 0x00409F74
SoundPlayer* SoundSystem::firstPlayer() {
    if (!part24)
        originalFaults(0x00409F74, "no archive player: the original reads its +0x20 at 0x20");
    return part24->playerById(0x04000000u);
}

// 0x00588258, which goes on to 0x00409F74
SoundPlayer* SoundSystem::secondPlayer() {
    if (!part24)
        originalFaults(0x00409F74, "no archive player: the original reads its +0x20 at 0x20");
    return part24->playerById(0x04000001u);
}

// 0x00588078
void SoundSystem::setUp3D(SoundSystem* system, Part109994* part) {
    if (!part)
        originalFaults(0x00588080, "no part: the original reads its table through null");
    if (!system)
        originalFaults(0x00588088, "no sound system");
    part->setUp3D(system->part34);
}

// 0x00296ACC, which runs on into 0x00296AF0
void SoundSystem::setUpActors() {
    if (!pool38)
        originalFaults(0x00297754, "no pool: the original reads its +0x08 through null");
    pool38->setUp3D();   // 0x00297750
    if (!ring40)
        originalFaults(0x004078A4, "no ring: the original reads its +0x54 through null");
    ring40->setUp();     // 0x0025BC5C
    if (!machine2)
        originalFaults(0x004078A4, "no second machine: the original reads its actor's +0x54 at 0xB8");
    machine2->setUp();   // 0x00296AF0, run on into
}

// 0x00588054
void SoundSystem::presetTaskArg(sead::TaskCreateArg& arg) const {
    if (uint32_t(arg.heapIndex) >= 4u)
        originalFaults(0x00588068, "an index past the argument's four entries: the original writes past +0x58");
    arg.entries[arg.heapIndex].size = 0x600000;
    arg.parameter = links;
}

// 0x0048CD04
bool SoundSystem::appendEffect(int32_t bus, EffectHolder* holder, sead::Heap* heap) {
    if (!part30)
        originalFaults(0x0048CD20, "no effect part");
    return part30->appendEffect(bus, holder, heap);
}

// 0x004EC564
void SoundSystem::prepare() {
    if (m78[0])
        return;
    if (!part24)
        originalFaults(0x00320FAC, "no archive player");
    part24->buildPlayerVolumes();
    if (!machine1)
        originalFaults(0x0025B32C, "no first music machine");
    machine1->setUpEffects();
    const char* group = "GROUP_STATIC";   // the text at 0x004EC618, through a SafeString's cstr
    Part10CAAC* data = part24->part140;
    if (!data)
        originalFaults(0x0057F264, "no sound data manager");
    SoundLibrary& library = soundLibrary();
    if (!library.hasArchive(*data))
        originalFaults(0x0056D3E4, "no open sound archive");
    const uint32_t id = library.itemId(*data, group);
    if (id != 0xFFFFFFFFu)
        library.loadData(*part24->part140, id);
    m10[0] = library.saveHeapState(*part24);
    m10[1] = -1;
    m10[2] = -1;
    m10[3] = -1;
    m78[0] = 1;
}

}  // namespace sound
}  // namespace albw
