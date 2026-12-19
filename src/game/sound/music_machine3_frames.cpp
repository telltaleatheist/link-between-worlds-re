// The third music machine's per-frame handlers and the sound system's calls they make (docs/sound.md, "The third
// machine's handlers").
#include "crt/arm_float.h"
#include "game/app/engine_singleton.h"
#include "game/common/actors.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/demo/demo.h"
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

sead::SafeString musicName(uint32_t index) { return sead::SafeString(gameTables().musicNames[index]); }

// Link's object's +0x1C's float +0x04 (what it measures is not traced) as the handlers compare it: its bits as a
// signed word.
int32_t link1CBits(uint32_t at) {
    const Object0070FB60* link = Object0070FB60::sInstance;
    if (!link)
        originalFaults(at, "no Link object");
    if (!link->m1C)
        originalFaults(at + 4, "no part at Link's +0x1C");
    return int32_t(albw_f32_bits(link->m1C->m04));
}

Object00706E20& world(uint32_t at) {
    if (!Object00706E20::sInstance)
        originalFaults(at, "no object at 0x00706E20");
    return *Object00706E20::sInstance;
}

// 0x0048BCF4: the sound the handle holds let go of its pause over `frames`; nothing when it holds none.
void resumeHandle(SoundHandle& handle, int32_t frames) {
    if (handle.sound)
        soundLibrary().pauseSound(*handle.sound, false, frames);
}

// 0x002587A8's stream part (written out again in 0x002583E4): with the stream the handle holds, the loop checked at
// where it plays, and back to state 0 when it has gone back past where it was (+0x58) with +0x6B set and +0x50 not
// after +0x58; without one, back to state 0.
void followStream(MusicMachine3& m) {
    SoundLibrary& library = soundLibrary();
    StreamSoundHandle stream;
    library.attachStream(stream, m.handle);
    if (stream.sound) {
        const uint32_t position = uint32_t(library.streamPosition(*stream.sound));
        m.checkLoop(int32_t(position), 1);
        if (m.m64[7] != 0 && m.m44[3] <= m.m44[5] && m.m44[5] > position)   // +0x6B, +0x50, +0x58
            m.state.changeState(0);
        m.m44[5] = position;
    } else {
        m.state.changeState(0);
    }
    library.detachStream(stream);
}

}  // namespace

// 0x00257A68 (BardSong). The kinds are the words at 0x00693814 and 0x00693810, the sound's name the text at
// 0x00257E44 (read from the player's code.bin).
void MusicMachine3::execute00257A68() {
    Object00706E20& w = world(0x00257A8C);
    Actor** slotA = w.findKind(gameTables().actorKind00693814);
    Actor** slotB = w.findKind(gameTables().actorKind00693810);
    if (w.end == slotA || w.end == slotB)
        return;
    Actor* a = *slotA;
    Actor* b = *slotB;
    if (b && !dynamic_cast<Actor006F64F4*>(b))   // sead's type check against the object at 0x006F64F4
        b = nullptr;
    if (Object0070B728* save = Object0070B728::sInstance) {
        if (save->m44) {
            if (m60 & 1) {
                if (save->checkActor(a) || save->checkActor(b))
                    setTrackVolume(2, 0.0f, 15);
                m60 = 2;
            }
        } else if (m60 & 2) {
            SoundLibrary& library = soundLibrary();
            StreamSoundHandle stream;   // attached and let go around the change, unused
            library.attachStream(stream, handle);
            setTrackVolume(2, 1.0f, 60);
            m60 = 1;
            library.detachStream(stream);
        }
    }
    Part10A464 recordB(0x00000000);   // sp
    Part10A464 recordA(0x00000000);   // sp+0x60
    const sead::SafeString name(gameTables().bardSongSound);
    if (!b)
        originalFaults(0x001507F4, "no second actor");
    startActorSound(b, name, &recordB);
    if (!a)
        originalFaults(0x001507F4, "no first actor");
    startActorSound(a, name, &recordA);
    // Each record's sound's floats +0x38 and +0x3C (0.0 with no entry) to the stream's tracks: the second actor's
    // to the mask 2, the first's to 1.
    auto send = [&](const Part10A464& record, uint32_t mask, uint32_t at) {
        SoundLibrary& library = soundLibrary();
        float v8 = 0.0f;
        float vC = 0.0f;
        if (record.started()) {
            const LibrarySound* sound = record.entrySound();
            if (!sound)
                originalFaults(at, "a started record whose entry holds no sound");
            v8 = library.soundPart30(*sound, 8);
            vC = library.soundPart30(*sound, 0xC);
        }
        StreamSoundHandle stream;
        library.attachStream(stream, handle);
        if (stream.sound)
            library.streamTrack2C(*stream.sound, mask, v8);   // 0x0040EBA8
        library.detachStream(stream);
        library.attachStream(stream, handle);
        if (stream.sound)
            library.streamTrack2D(*stream.sound, mask, vC);   // 0x0040EE34
        library.detachStream(stream);
    };
    send(recordB, 2, 0x00257C58);
    send(recordA, 1, 0x00257D38);
}

// 0x0025808C (EventZora). The kind is the word at 0x00693700 (read from the player's code.bin).
void MusicMachine3::execute0025808C() {
    Object0070B728* save = Object0070B728::sInstance;
    if (!save)
        return;
    if (save->m44) {
        if (!(m60 & 1))
            return;
        Object00706E20& w = world(0x002580E4);
        Actor** slot = w.findKind(gameTables().actorKind00693700);
        if (w.end != slot && save->checkActor(*slot)) {
            setTrackVolume(1, 0.0f, 15);
            setTrackVolume(2, 1.0f, 15);
            m64[8] = 1;   // +0x6C
        }
        m60 = 2;
        return;
    }
    if (!(m60 & 2))
        return;
    SoundLibrary& library = soundLibrary();
    StreamSoundHandle stream;   // attached and let go around the change, unused
    library.attachStream(stream, handle);
    setTrackVolume(1, 1.0f, 15);
    setTrackVolume(2, 0.0f, 15);
    m60 = 1;
    m64[8] = 0;
    library.detachStream(stream);
}

// 0x002587A8 (DemoFrameCheck)
void MusicMachine3::execute002587A8() { followStream(*this); }

// 0x002583E4 (StaffCredit). The stream positions are the twelve words at 0x006A37C0 (read from the player's
// code.bin).
void MusicMachine3::execute002583E4() {
    const EngineSingleton* engine = EngineSingleton::sInstance;
    if (!engine)
        originalFaults(0x002583F8, "no engine singleton");
    Object00709DF8Part14* credits = nullptr;
    if (engine->m25 == 3) {
        const Object00709DF8* scene = Object00709DF8::sInstance;
        if (!scene)
            originalFaults(0x0025840C, "no object at 0x00709DF8");
        credits = scene->m14;
    }
    if (!credits) {
        state.changeState(0);
        return;
    }
    followStream(*this);
    const int32_t next = int32_t(m3C);
    if (next >= 12)
        return;
    // FIX (A): a step below 0 reads the stack below the copied table; ours stops.
    if (next < 0)
        originalFaults(0x002584DC, "a credits step below 0");
    if (gameTables().creditPoints[next] > m44[5])
        return;
    if (credits->leaveState3())
        m3C += 1;
}

// 0x0025915C (Race)
void MusicMachine3::execute0025915C() {
    if (m3C != 0)
        return;
    const Object0070D858* race = Object0070D858::sInstance;
    if (!race)
        originalFaults(0x00523964, "no object at 0x0070D858");
    if (int32_t(albw_f32_bits(race->fraction())) < 0x3F400000)   // 0.75, its bits compared as a signed word
        return;
    setTrackVolume(2, 1.0f, 60);
    m3C += 1;
}

// 0x002585A0 (DungionCastle)
void MusicMachine3::execute002585A0() {
    SoundSystem& sys = system(0x00588090);
    if (!sys.musicState1Is(30))
        return;
    if (link1CBits(0x002585C8) >= 0x3F800000)   // 1.0, its bits compared as a signed word
        return;
    sys.playRoomMusicFor(60, 1);
    sys.clearMusic1Words();
    sys.stopMusicNamed(musicName(3), 30);
}

// 0x0025862C (EventTriforce). The values are 8.0 and 18.0 (0x41000000, 0x41900000) compared as signed words.
void MusicMachine3::execute0025862C() {
    if (m3C == 0) {
        const int32_t bits = link1CBits(0x002586A0);
        if (bits > 0x41900000) {
            setVolumeThrough(handle, 0.0f, 0);
        } else if (bits > 0x41000000) {
            const float over = albw_f32_from_bits(uint32_t(bits)) - 8.0f;
            const float drop = over * albw_f32_from_bits(0x3DCCCCCDu);   // 0.1 (vmls: the product rounded first)
            setVolumeThrough(handle, 1.0f - drop, 0);
        } else {
            setVolumeThrough(handle, 1.0f, 0);
        }
        if (!system(0x00540448).heldMusicPlays(musicName(14)))
            return;
    } else if (m3C == 1) {
        if (system(0x00540448).heldMusicPlays(musicName(14)))
            return;
        setVolumeThrough(handle, 1.0f, 60);
    } else {
        return;
    }
    m3C += 1;
}

// 0x00258890 (BossMediumGanon2nd) and 0x00258B6C (BossMediumGanon2ndEvent): in step 1, unless the stream is past
// `from` and not within 0x442 samples after a multiple of `period` from `offset` (docs/sound.md), the music stopped
// over `frames` (as stop, 0x00258CA8, inlined), the second machine asked to play the music `next` and the step moved
// on.
namespace {

void bossStep(MusicMachine3& m, int32_t from, int32_t offset, int32_t period, int32_t frames, uint32_t next) {
    if (m.m3C != 1)
        return;
    SoundLibrary& library = soundLibrary();
    StreamSoundHandle stream;
    library.attachStream(stream, m.handle);
    int32_t position = -1;
    bool go = true;
    if (stream.sound) {
        position = library.streamPosition(*stream.sound);
        go = position < from;
    }
    library.detachStream(stream);
    const int32_t x = int32_t(uint32_t(position) + uint32_t(offset));
    const int32_t phase = x % period;
    if (phase < 0x442)
        go = true;
    if (!go)
        return;
    stopHandle(m.handle, frames);
    m.m40 = -1;
    m.m64[0] = 0;
    system(0x004EC674).playMusicNamed(musicName(next));
    m.m3C += 1;
}

}  // namespace

void MusicMachine3::execute00258890() { bossStep(*this, 0x33980, -0x32EDB, 27272, 60, 8); }

void MusicMachine3::execute00258B6C() { bossStep(*this, 0, 0xAA5, 13636, 120, 9); }

// 0x002589F8. The position is compared with twice the loop's length in seconds (+0x62 over 60) past where the stream
// should be by the sound system's frame count (+0x68 less +0x54, times +0x62, over 60).
void MusicMachine3::checkLoop(int32_t position, int32_t count) {
    if (m64[3] == 0)   // +0x67
        return;
    const EngineSingleton* engine = EngineSingleton::sInstance;
    if (!engine)
        originalFaults(0x00258A1C, "no engine singleton");
    const bool engine3 = engine->m25 == 3;
    if (!Demo::sInstance && !engine3) {
        state.changeState(0);
    } else {
        SoundSystem& sys = system(0x00258A50);
        const uint32_t rate = m62;
        const uint32_t seconds = (rate * 0x8889u) >> 21;
        const int32_t played = int32_t(rate * (sys.m58[4] - m44[4]));   // +0x68, +0x54
        const int32_t expected = played / 60;
        if (int32_t(uint32_t(position) - uint32_t(expected)) > int32_t(seconds << 1)) {
            if (count == 0 || m64[1] != 0 || m64[2] != 0 || sys.part24Byte148() != 0)   // +0x65, +0x66
                return;
            m44[6] += 1;   // +0x5C
            if (m44[6] != 15)
                return;
        }
    }
    if (m64[1] == 0 && m64[2] == 0 && system(0x005883E8).part24Byte148() == 0)
        resumeHandle(handle, 30);
    m64[3] = 0;
}

// 0x00540448 (falling into 0x00540450): the second machine's anyHeldPlays for the archive's item `name`; false when
// there is no such item.
bool SoundSystem::heldMusicPlays(const sead::SafeString& name) {
    const uint32_t id = itemId(name);
    if (id == 0xFFFFFFFFu)
        return false;
    if (!machine2)
        originalFaults(0x00540490, "no second music machine");
    return machine2->anyHeldPlays(id);
}

// 0x00588090
bool SoundSystem::musicState1Is(uint32_t value) {
    if (!machine1)
        originalFaults(0x00588094, "no first music machine");
    return machine1->m3C == value;
}

// 0x005883E8
int8_t SoundSystem::part24Byte148() {
    if (!part24)
        originalFaults(0x005883F0, "no archive player");
    return int8_t(part24->m148);
}

// 0x004EB908. The first machine's playByName after the second machine's play is empty and left out by the compiler.
void SoundSystem::playRoomMusicFor(int32_t frames, int32_t flag) {
    sead::FixedSafeString<64> name;   // 0x00689024
    sead::BufferedSafeString buffered(name);
    if (!MusicMachine1::roomMusic(buffered, flag))
        return;
    if (!machine2)
        originalFaults(0x00294410, "no second music machine");
    machine2->play(sead::SafeString(name.cstr()), frames, 0, 0);
}

// 0x0025A64C (falling into 0x0025A654)
void SoundSystem::clearMusic1Words() {
    if (!machine1)
        originalFaults(0x0025A658, "no first music machine");
    machine1->m58[0] = 0;
    machine1->m58[1] = 0;
    machine1->m58[2] = 0;
}

// 0x00296B84 (falling into 0x00296B8C)
void SoundSystem::stopMusicNamed(const sead::SafeString& name, int32_t frames) {
    const uint32_t id = itemId(name);
    if (id == 0xFFFFFFFFu)
        return;
    if (!machine2)
        originalFaults(0x00296DA0, "no second music machine");
    machine2->stopMachines(0x10000, int32_t(id), frames, 0);
}

// 0x004EC66C: the second machine's playNamed, then the first machine's playByName (0x00259384, empty).
void SoundSystem::playMusicNamed(const sead::SafeString& name) {
    const uint32_t id = itemId(name);
    if (id == 0xFFFFFFFFu)
        return;
    if (!machine2)
        originalFaults(0x00296D4C, "no second music machine");
    machine2->playNamed(id);
}

// 0x00296D28, once the id is known: played free (playId) when +0x1A4 is set.
void MusicMachine2::playNamed(uint32_t id) {
    if (m1A4 != 0)
        playId(id, 0);
}

}  // namespace sound
}  // namespace albw
