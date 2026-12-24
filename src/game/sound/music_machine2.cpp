// The second music machine's states, its four calls and the sound system's calls into it (docs/sound.md, "The second
// machine's handlers").
#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/world_objects.h"
#include "game/engine/mtx_math.h"
#include "game/sead/safe_string.h"
#include "game/sound/music_machines.h"
#include "game/sound/sound_library.h"
#include "game/sound/sound_parts.h"
#include "game/sound/sound_system.h"

namespace albw {
namespace sound {

namespace {

SoundSystem& system(uint32_t at) {
    if (!SoundSystem::sInstance)
        originalFaults(at, "no sound system");
    return *SoundSystem::sInstance;
}

MusicMachine3* machineOf(sead::ListNode* node) { return reinterpret_cast<MusicMachine3*>(node); }

sead::SafeString name2(uint32_t index) { return sead::SafeString(gameTables().machine2Names[index]); }

// The first machine of the first list that plays `name`, or null.
MusicMachine3* firstPlaying(sead::OffsetList& list, const sead::SafeString& name) {
    if (list.count == 0)
        return nullptr;
    for (sead::ListNode* n = list.startEnd.next; n != &list.startEnd; n = n->next)
        if (machineOf(n)->playsName(name))
            return machineOf(n);
    return nullptr;
}

// Whether a machine of `list` not held (+0x6A) waits to start.
bool anyWaiting(sead::OffsetList& list) {
    if (list.count == 0)
        return false;
    for (sead::ListNode* n = list.startEnd.next; n != &list.startEnd; n = n->next)
        if (machineOf(n)->m64[6] == 0 && machineOf(n)->waiting())
            return true;
    return false;
}

// The sound players whose volumes 0x004EB970 and 0x004EBFFC set.
constexpr uint32_t kPlayers[4] = {0x04000004u, 0x04000008u, 0x04000009u, 0x0400000Au};

}  // namespace

// 0x00295ABC
void MusicMachine2::execute00295ABC() {
    if (m1A5 == 0)
        return;
    if (system(0x00587938).soundPlays(sead::SafeString(gameTables().machine2Text)))
        return;
    play(name2(8), 30, 0, 0);
    state.changeState(0);
    m1A5 = 0;
}

// 0x00296434
void MusicMachine2::execute00296434() {
    const Object0070FB60* link = Object0070FB60::sInstance;
    if (!link)
        originalFaults(0x005568B0, "no Link object");
    if (link->part10Byte598() == 0)
        return;
    Ramp* ramp = uint32_t(ramps.ptrNum) > 1 ? ramps.at(1) : nullptr;
    if (!ramp)
        originalFaults(0x0010C7F8, "no second ramp");
    ramp->set(1.0f, 60);
    state.changeState(0);
    system(0x004EB988).raisePlayerVolumes(60.0f);
}

// 0x0048BD24
void MusicMachine3::setVolume(float volume, int32_t frames) {
    if (handle.sound)
        soundLibrary().setVolume(*handle.sound, volume, frames);   // 0x0040E1BC
}

// 0x002590C4
void MusicMachine3::setPitch(float pitch) {
    if (!arm_fcmp(pitch, 0.0f).hi())
        return;
    SoundLibrary& library = soundLibrary();
    StreamSoundHandle stream;
    library.attachStream(stream, handle);
    if (stream.sound)
        library.setSoundCC(*stream.sound, pitch);
    library.detachStream(stream);
}

// 0x002964B8
void MusicMachine2::warp(int32_t frames) {
    const int32_t square = int32_t(uint32_t(frames) * uint32_t(frames));
    float width = float(square) * albw_f32_from_bits(0x3727C5ACu);   // 0.00001
    if (albw_f32_bits_s(width) > 0x40800000)
        width = 4.0f;
    float sine, cosine;
    angle_table_pair(gameTables().sinCos, &sine, &cosine, uint32_t(square) * 250000u);
    float pitch;
    if (arm_fcmp(sine, 0.0f).hs()) {
        pitch = albw_vfp_mla(1.0f, sine, width);
    } else {
        const float down = sine * sine * width;
        pitch = albw_vfp_mls(1.0f, down, 0.5f);
    }
    if (arm_fcmp(pitch, 0.5f).lo())
        pitch = 0.5f;
    else if (arm_fcmp(pitch, 4.0f).gt())
        pitch = 4.0f;
    float volume = 1.0f;
    if (frames >= 120) {
        volume = albw_vfp_mls(1.0f, float(frames - 120), albw_f32_from_bits(0x3BA3D70Au));   // 0.005
        if (arm_fcmp(volume, 0.0f).lo())
            volume = 0.0f;
    }
    const auto each = [&](sead::OffsetList& list, bool quieter) {
        if (list.count == 0)
            return;
        for (sead::ListNode* n = list.startEnd.next; n != &list.startEnd; n = n->next) {
            MusicMachine3& machine = *machineOf(n);
            if (!machine.handle.attached())
                continue;
            if (quieter)
                machine.setVolume(volume, 0);
            machine.setPitch(pitch);
        }
    };
    each(lists[0], true);
    each(lists[3], false);
}

// 0x002960B4
void MusicMachine2::call002960B4() {
    if (MusicMachine3* m = firstPlaying(lists[0], name2(2))) {
        m->setTrackVolume(1, 0.0f, 30);
        m->setTrackVolume(2, 1.0f, 30);
    }
}

// 0x0029699C
void MusicMachine2::call0029699C() {
    if (MusicMachine3* m = firstPlaying(lists[0], name2(6)))
        m->m3C += 1;
}

// 0x002968E0
void MusicMachine2::call002968E0() {
    if (MusicMachine3* m = firstPlaying(lists[0], name2(7))) {
        m->setTrackVolume(1, 0.0f, 120);
        m->setTrackVolume(2, 1.0f, 120);
    }
}

// 0x00296844
void MusicMachine2::call00296844() {
    if (MusicMachine3* m = firstPlaying(lists[0], name2(7)))
        m->m3C += 1;
}

// 0x00540988
bool MusicMachine2::busy() {
    return anyUnheld() || anyWaiting(lists[2]) || anyWaiting(lists[1]);
}

// 0x0029678C. Each machine's next is read after it is marked.
void MusicMachine2::markPlaying(const sead::SafeString& name) {
    const uint32_t id = system(0x00587FE8).itemId(name);
    if (id == 0xFFFFFFFFu)
        return;
    for (uint32_t i = 0; i < 3; ++i) {
        sead::OffsetList& list = lists[i];
        if (list.count == 0)
            continue;
        for (sead::ListNode* n = list.startEnd.next; n != &list.startEnd; n = n->next)
            if (machineOf(n)->plays(id))
                machineOf(n)->m38 |= 0x100;
    }
}

// 0x002973CC
void MusicMachine2::runCall(int32_t index) {
    if (uint32_t(index) >= 4)
        return;
    delegates[index].invoke();
}

// 0x002944CC
void MusicMachine2::playHeld(const sead::SafeString& name) {
    const uint32_t id = system(0x00587FE8).itemId(name);
    if (id == 0xFFFFFFFFu) {
        m128 |= 0x10;
        return;
    }
    playIdHeld(id);
}

// 0x00294D18
void MusicMachine2::playIdHeld(uint32_t id) {
    if (m1A4 == 0)
        return;
    if (lists[0].count != 0)
        for (sead::ListNode* n = lists[0].startEnd.next; n != &lists[0].startEnd; n = n->next)
            if (machineOf(n)->m64[6] == 0)   // +0x6A
                machineOf(n)->pauseFor(10);
    m128 |= 0x10;
    if (m1A4 != 0)
        playId(id, 1);
    system(0x004EC014).setPlayerVolumes(10, 0.0f);
}

// 0x00257A40
void MusicMachine3::pauseFor(int32_t frames) {
    if (m64[2] != 0)   // +0x66
        return;
    if (handle.sound)
        soundLibrary().pauseSound(*handle.sound, true, frames);   // 0x0048BCBC, 0x0040DA3C
    m64[2] = 1;
}

// 0x00547224
bool SoundSystem::poolHasSound(uint32_t id) {
    if (!pool3C)
        originalFaults(0x00547234, "no pool at +0x3C");
    return pool3C->anyIsSound(id);
}

// 0x0058791C
bool SoundSystem::soundPlays(const sead::SafeString& name) {
    name.assureTermination();
    if (!part24)
        originalFaults(0x00587940, "no archive player");
    Part10CAAC* data = part24->part140;
    if (!data)
        originalFaults(0x0057F264, "no sound data manager");
    SoundLibrary& library = soundLibrary();
    if (!library.hasArchive(*data))   // 0x0057F260
        originalFaults(0x0056D3E4, "no open sound archive");
    const uint32_t id = library.itemId(*data, name.cstr());   // 0x0056D3E4
    if (id == 0xFFFFFFFFu)
        return false;
    return poolHasSound(id);
}

// 0x00540980
bool SoundSystem::musicBusy() {
    if (!machine2)
        originalFaults(0x0054030C, "no second music machine");
    return machine2->busy();
}

// 0x00296784
void SoundSystem::markPlaying(const sead::SafeString& name) {
    if (!machine2) {
        if (itemId(name) != 0xFFFFFFFFu)
            originalFaults(0x002967BC, "no second music machine");
        return;
    }
    machine2->markPlaying(name);
}

// 0x002973C4
void SoundSystem::runMusicCall(int32_t index) {
    if (!machine2) {
        if (uint32_t(index) < 4)
            originalFaults(0x002973D8, "no second music machine");
        return;
    }
    machine2->runCall(index);
}

// 0x002944C4
void SoundSystem::playMusicHeld(const sead::SafeString& name) {
    if (!machine2)
        originalFaults(itemId(name) == 0xFFFFFFFFu ? 0x002944F8 : 0x00294D24, "no second music machine");
    machine2->playHeld(name);
}

// 0x00259354
void SoundSystem::playMusicFor(const sead::SafeString& name, int32_t frames) {
    if (!machine2)
        originalFaults(0x00294410, "no second music machine");
    machine2->play(name, frames, 0, 0);
    if (machine1)
        machine1->playByName(name);
}

// 0x004EB970
void SoundSystem::raisePlayerVolumes(float frames) {
    const uint32_t count = albw_f32_to_u32(frames);
    if (!part24)
        originalFaults(0x00320E88, "no archive player");
    for (uint32_t id : kPlayers)
        part24->setPlayerVolume(id, count, 1.0f);
}

// 0x004EBFFC
void SoundSystem::setPlayerVolumes(uint32_t frames, float value) {
    if (!part24)
        originalFaults(0x00320E88, "no archive player");
    for (uint32_t id : kPlayers)
        part24->setPlayerVolume(id, frames, value);
}

// 0x00296AF0
void MusicMachine2::setUp() {
    SoundSystem& sys = system(0x00407880);
    sys.setUpActor(part64);
    sys.setUpActor(part64);
    player0 = sys.firstPlayer();
    player1 = sys.secondPlayer();
    m18C[2] = int32_t(sys.itemId(name2(11)));
    m18C[3] = int32_t(sys.itemId(name2(12)));
}

}  // namespace sound
}  // namespace albw
