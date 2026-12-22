// The sound system's step each frame: the pause of the sound players, the tracked sounds and the music (docs/sound.md,
// "The pause").
#include "game/common/not_ported.h"
#include "game/common/world_objects.h"
#include "game/sound/music_machines.h"
#include "game/sound/sound_library.h"
#include "game/sound/sound_parts.h"
#include "game/sound/sound_system.h"

namespace albw::sound {

namespace {

// 0x0048BCBC: the sound `handle` holds paused over `frames`.
void pauseHandle(SoundHandle& handle, int32_t frames) {
    if (handle.sound)
        soundLibrary().pauseSound(*handle.sound, true, frames);   // 0x0040DA3C
}

}  // namespace

// 0x0048EE5C
void Part10B64C::pausePlayers(int32_t frames) {
    if (playerCount == 0)
        return;
    for (uint32_t i = 0; i < playerCount; ++i)
        soundLibrary().pauseAllSounds(*playerById(0x04000000u + i), true, frames);   // 0x00407AF4
    m148 = 1;
}

// 0x0048EAC0
void Part10B64C::resumePlayers(int32_t frames) {
    if (playerCount == 0)
        return;
    for (uint32_t i = 0; i < playerCount; ++i)
        soundLibrary().pauseAllSounds(*playerById(0x04000000u + i), false, frames);   // 0x00407AF4
    m148 = 0;
}

// 0x001E01A8
void Entry109A64::pause(int32_t frames) {
    if (!handle)
        originalFaults(0x0048BCBC, "an entry with no handle");
    pauseHandle(*handle, frames);
    m10C = 1;
}

// 0x002DEA2C
void Pool107AF8::pauseAll(int32_t frames) {
    if (list24.count != 0) {
        for (sead::ListNode* n = list24.front(); n != list24.end(); n = n->next) {
            Entry109A64* const e = Entry109A64::entryOf(n);
            if (!e->active())
                continue;
            const uint32_t player = SoundSystem::sInstance->soundPlayerId(e->soundId());
            if (player != 0x04000002u && player != 0x04000003u)
                e->pause(frames);
        }
    }
    m34 = 1;
}

// 0x002DE9CC
void Pool107AF8::resumeAll(int32_t frames) {
    if (list24.count != 0)
        for (sead::ListNode* n = list24.front(); n != list24.end(); n = n->next)
            Entry109A64::entryOf(n)->unpause(frames);
    m34 = 0;
}

// 0x0019A38C
void Entry109994::pauseSounds() {
    if (m48 == 0 || list28.count == 0)
        return;
    for (sead::ListNode* n = list28.front(); n != list28.end(); n = n->next) {
        Entry109A64* const e = Entry109A64::entryOf(n);
        if (!SoundSystem::sInstance->soundUserParamHas(e->soundId(), 0x04000000))
            e->pause(1);
    }
}

// 0x002974A0
void Pool1078C0::pauseSounds() {
    if (list24.count == 0)
        return;
    for (sead::ListNode* n = list24.front(); n != list24.end(); n = n->next)
        Entry109994::objectOf(n)->pauseSounds();
}

// 0x00257F98
void MusicMachine3::pauseIfHeld() {
    if (m64[1] != 0 || m64[2] != 0 || m64[3] != 0)
        pauseHandle(handle, 0);
}

// 0x00294E2C
void MusicMachine2::pauseHeld() {
    if (lists[0].count == 0)
        return;
    for (sead::ListNode* n = lists[0].front(); n != lists[0].end(); n = n->next)
        reinterpret_cast<MusicMachine3*>(n)->pauseIfHeld();   // its node is its first member
}

// 0x004E9A68. FIX (A): +0x79's pause lets sound player 2 go whether the archive has one or not; with fewer players the
// original walks what lies past them, ours stops (docs/fixes.md).
void SoundSystem::step() {
    if (!part24)
        originalFaults(0x004E9A80, "no archive player");
    const bool paused = part24->m148 != 0;
    if (m78[1] != 0) {
        if (!paused) {
            part24->pausePlayers(0);
            if (!part24->players)
                originalFaults(0x00407B00, "no sound players: the third's list is read through null");
            if (part24->playerCount < 3)
                originalFaults(0x00409F74, "no third sound player");
            soundLibrary().pauseAllSounds(*part24->playerById(0x04000002), false, 0);
            if (!part30)
                originalFaults(0x0048CE50, "no aux buses' part");
            part30->holdEffects(0);
        }
    } else if (paused) {
        part24->resumePlayers(30);
        if (m78[2] != 0) {
            if (!pool3C)
                originalFaults(0x004E9AEC, "no pool of tracked sounds");
            if (pool3C->m34 != 0)
                pool3C->pauseAll(0);
        }
        if (!pool38)
            originalFaults(0x002974A0, "no pool of actors' sound objects");
        pool38->pauseSounds();
        if (!machine2)
            originalFaults(0x00294E2C, "no second music machine");
        machine2->pauseHeld();
        if (!part30)
            originalFaults(0x0048CE10, "no aux buses' part");
        part30->releaseEffects();
    } else {
        if (!pool3C)
            originalFaults(0x004E9B34, "no pool of tracked sounds");
        if (m78[2] != 0) {
            if (pool3C->m34 == 0)
                pool3C->pauseAll(0);
        } else if (pool3C->m34 != 0) {
            pool3C->resumeAll(30);
            if (!pool38)
                originalFaults(0x002974A0, "no pool of actors' sound objects");
            pool38->pauseSounds();
        }
    }

    uint32_t& flags = m58[2];   // +0x60
    if ((flags & 4) != 0 || m58[0] == 0)
        return;
    const Object0070FB60* const link = Object0070FB60::sInstance;
    if (!link)
        originalFaults(0x00556E64, "no Link object");
    const bool not1 = link->part28Not1();
    if ((flags & 1) != 0) {
        if (!not1)
            return;
        if (!part34)
            originalFaults(0x0014A0A0, "no 3D sound part");
        part34->useSecondFloats();
        flags &= ~1u;
    } else {
        if (not1)
            return;
        if (!part34)
            originalFaults(0x0014A104, "no 3D sound part");
        part34->useFirstFloats();
        flags |= 1;
    }
}

}  // namespace albw::sound
