// What the world tells the sound as a kind of place and a stage come and go, as another place is asked for, and each frame
// (docs/sound.md, "The world's part in the sound"), decompiled by hand.
#include "game/app/engine_singleton.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070a500.h"
#include "game/common/world_objects.h"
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

// The engine's +0x25: 2 the title and the file select, 3 the room behind the file select.
uint8_t engineMode(uint32_t at) {
    if (!EngineSingleton::sInstance)
        originalFaults(at, "no engine singleton: its +0x25 read through null");
    return EngineSingleton::sInstance->m25;
}

// Every machine of `list`, its node being its first member.
template <class Each>
void eachMachine(sead::OffsetList& list, Each each) {
    if (list.count == 0)
        return;
    for (sead::ListNode* n = list.startEnd.next; n != &list.startEnd; n = n->next)
        each(*reinterpret_cast<MusicMachine3*>(n));
}

// A machine stopped at once, reset and moved from `from` to the free ones.
void freeMachine(MusicMachine2& m2, sead::OffsetList& from, MusicMachine3& m) {
    m.stop(0);
    m.reset();
    from.erase(&m.node);
    m2.lists[4].pushBack(&m.node);
}

// Past the ramps there are the original sets one through null.
Ramp& ramp(MusicMachine2& m2, int32_t i) {
    if (uint32_t(m2.ramps.ptrNum) <= uint32_t(i))
        originalFaults(0x0010C7F8, "no such volume ramp of the second music machine's");
    return *m2.ramps.at(i);
}

SoundPlayer& firstPlayer(MusicMachine2& m2) {
    if (!m2.player0)
        originalFaults(0x00407B38, "no first sound player");
    return *m2.player0;
}

// The players' volumes as a stage or a kind is entered: silent for the title and the room behind the file select, full
// otherwise.
void setPlayersFor(SoundSystem& s, int8_t mode) {
    if (mode != 2 && mode != 3) {
        if (!s.part24)
            originalFaults(0x00320ED4, "no archive player");
        s.part24->resetPlayerVolumes();
        return;
    }
    if (!s.part24)
        originalFaults(0x00320E88, "no archive player");
    for (uint32_t id : {4u, 8u, 9u, 10u, 5u, 7u, 6u})
        s.part24->setPlayerVolume(0x04000000u + id, 0, 0.0f);
}

// The staff credits' music plays from place to place.
bool creditsPlay(MusicMachine2* m2) {
    if (!m2)
        originalFaults(0x00540A84, "no second music machine");
    return m2->playsName(sead::SafeString(gameTables().staffCreditName));
}

// The end 0x004EAD1C and 0x004EB254 share: the places' sounds stopped, and no new ones.
void endPlaceSounds(SoundSystem& s, uint32_t ringAt) {
    if (!s.pool3C)
        originalFaults(0x002DEE30, "no pool of sounds");
    s.pool3C->stopForPlace(30);
    if (!s.ring40)
        originalFaults(ringAt, "no ring");
    s.ring40->m84 = 0;
    if (!s.pool38)
        originalFaults(0x00297648, "no sound object pool");
    s.pool38->refuseStarts();
    s.m78[9] = 0;
}

// 0x0053918C: indoors, in either world (kinds 2 and 3). The original asks for more kinds and then takes them out again.
bool indoors(int32_t kind) {
    if (uint32_t(kind - 2) > 3 && uint32_t(kind - 0x16) > 1)
        return false;
    return uint32_t(kind - 4) > 1 && uint32_t(kind - 0x16) > 1;
}

// The two places' shared start: where the music goes on indoors, it is lowered. Whether it goes on.
bool letMusicGoOn(SoundSystem& s, const Room& room, uint32_t modeAt) {
    if (!s.machine1)
        originalFaults(0x005380C0, "no first music machine: its +0x58 read through null");
    if (!s.machine1->musicGoesOn(room))
        return false;
    if (engineMode(modeAt) != 3 && indoors(room.kind)) {
        if (!s.machine2)
            originalFaults(0x00293DA0, "no second music machine");
        s.machine2->lowerThirdNode(60);
    }
    return true;
}

void stopAllMusic(MusicMachine2* m2) {
    if (!m2)
        originalFaults(0x00296DA0, "no second music machine");
    m2->stopAll(60);
    m2->freeListed();
}

// A cutscene's music, by its room's row in Mapdata.
void playRoomNamed(SoundSystem& s, const Room& room) {
    sead::FixedSafeString<64> name;   // 0x00689024
    sead::BufferedSafeString out(name);
    chooseRoomMusic(&out, room, 1);
    s.playMusic(sead::SafeString(name.cstr()));
}

}  // namespace

// ---- The sound system's own (each is called with the singleton's pointer) ----

// 0x004EA08C
void SoundSystem::kindMade(SoundSystem* s, const Room& room) {
    if (!s)
        originalFaults(0x004EA094, "no sound system");
    if (uint8_t(room.kind) == 8)
        playRoomNamed(*s, room);
}

// 0x004E985C
void SoundSystem::kindEntered(SoundSystem* s) {
    if (!s)
        originalFaults(0x004E9868, "no sound system");
    if (s->m78[10] == 0)
        s->m78[11] = 1;
    setPlayersFor(*s, int8_t(engineMode(0x004E9884)));
    if (!s->pool38)
        originalFaults(0x0010C7F8, "no sound object pool");
    s->pool38->resetVolumes();
    if (!s->machine1)
        originalFaults(0x00538140, "no first music machine: its +0x3C read through null");
    s->machine1->setRoomVolumes();
    if (!s->ring40)
        originalFaults(0x004E98B0, "no ring");
    s->ring40->m84 = 1;
    s->ring40->m85 = 1;
    s->ring40->m86 = 1;
    s->pool38->allowStarts();
    if (!s->machine2)
        originalFaults(0x004E98C8, "no second music machine");
    s->machine2->m1A4 = 1;
    if (object00709DF8Is8Or26() && Object00709DF8::sInstance->room.number == 8)
        s->ring40->m86 = 0;
}

// 0x004E977C
void SoundSystem::kindDropped(SoundSystem* s) {
    if (!s)
        originalFaults(0x004E9784, "no sound system");
    if (!s->machine1)
        originalFaults(0x002592A0, "no first music machine: its +0x3C read through null");
    s->machine1->kindDropped();
    if (!s->ring40)
        originalFaults(0x004E9794, "no ring");
    s->ring40->m84 = 0;
    s->ring40->m85 = 0;
    if (!s->pool38)
        originalFaults(0x00297648, "no sound object pool");
    s->pool38->refuseStarts();
    s->m60[0] &= ~2u;
    s->m78[10] = 0;
}

// 0x004E9C00
void SoundSystem::stageMade(SoundSystem* s, const Room& room) {
    if (!s)
        originalFaults(0x004E9C08, "no sound system");
    MusicMachine1::loadGroups(room);
    s->m78[8] = 0;
}

// 0x004E9584
void SoundSystem::stageEntered(SoundSystem* s) {
    if (!s)
        originalFaults(0x004E9594, "no sound system");
    s->m78[1] = 0;
    if (!s->machine1)
        originalFaults(0x002591C4, "no first music machine");
    s->machine1->stageEntered();
    s->m78[9] = 0;
    if (s->m78[10] != 0)
        s->m78[11] = 1;
    setPlayersFor(*s, int8_t(engineMode(0x004E95C0)));
    if (!s->part34)
        originalFaults(0x00149D4C, "no 3D sound part");
    s->part34->stageEntered();
    s->part34->resetListener();
    uint32_t& flags = s->m60[0];   // +0x60
    flags &= ~4u;
    if (!s->ring40)
        originalFaults(0x004E971C, "no ring");
    if (object00709DF8Is8Or26()) {
        s->part34->useSecondFloats();
        flags = (flags & ~1u) | 6;
        if (Object00709DF8::sInstance->room.number == 8)
            s->ring40->m86 = 0;   // set again below: kindEntered's lasts
    } else {
        const Object0070FB60* const link = Object0070FB60::sInstance;
        if (!link)
            originalFaults(0x00556E64, "no Link object");
        if (link->part28Not1()) {
            s->part34->useSecondFloats();
            flags &= ~1u;
        } else {
            s->part34->useFirstFloats();
            flags |= 1;
        }
    }
    s->ring40->m84 = 1;
    s->ring40->m85 = 1;
    s->ring40->m86 = 1;
    if (!s->pool38)
        originalFaults(0x0029753C, "no sound object pool");
    s->pool38->allowStarts();
    if (!s->machine2)
        originalFaults(0x004E9734, "no second music machine");
    s->machine2->m1A4 = 1;
    s->m60[1] = 0;
    s->m78[5] = 0;
    s->machine1->raiseRoomVolumes();
}

// 0x004EA15C
void SoundSystem::worldFrame(SoundSystem* s) {
    if (!s)
        originalFaults(0x004EA15C, "no sound system");
    if (!s->player)
        return;
    if (!s->machine2)
        originalFaults(0x00293F78, "no second music machine");
    s->machine2->worldFrame();
}

// 0x004EB178
void SoundSystem::allowSounds(SoundSystem* s) {
    if (!s)
        originalFaults(0x004EB178, "no sound system");
    if (!s->ring40)
        originalFaults(0x004EB180, "no ring");
    s->ring40->m84 = s->ring40->m85 = s->ring40->m86 = 1;
    if (!s->pool38)
        originalFaults(0x0029753C, "no sound object pool");
    s->pool38->allowStarts();
}

// 0x004EAD1C
void SoundSystem::roomAsked(SoundSystem* s, const Room& room) {
    if (!s)
        originalFaults(0x004EAD24, "no sound system");
    if (!letMusicGoOn(*s, room, 0x004EAD40))
        stopAllMusic(s->machine2);
    endPlaceSounds(*s, 0x004EAD80);
}

// 0x004EB254
void SoundSystem::placeAsked(SoundSystem* s, const Room& room) {
    if (!s)
        originalFaults(0x004EB25C, "no sound system");
    if (!letMusicGoOn(*s, room, 0x004EB280)) {
        if (s->m78[6] != 0) {
            stopAllMusic(s->machine2);
        } else {
            if (!creditsPlay(s->machine2))
                s->machine2->stopForPlace(60);
            s->machine2->freeListed();
        }
    }
    endPlaceSounds(*s, 0x004EB2BC);
}

// 0x004EC784
void SoundSystem::stageLeft(SoundSystem* s) {
    if (!s)
        originalFaults(0x004EC7AC, "no sound system");
    const auto stopButCredits = [&] {
        if (!creditsPlay(s->machine2))
            s->machine2->stopAll(60);
        s->machine2->freeListed();
    };
    const Object00709DF8* const world = Object00709DF8::sInstance;
    if (engineMode(0x004EC7A0) != 2) {
        if (!s->machine2)
            originalFaults(0x00294B34, "no second music machine");
        s->machine2->freeListed();   // 0x00294B24, 0x0029450C's code a second time
        if (!world)
            originalFaults(0x004EC7C0, "no object at 0x00709DF8");
        if (world->next.kind == -1)   // the same place again
            stopButCredits();
        const Object0070FB60* const link = Object0070FB60::sInstance;
        if (link && !link->part10Byte598())
            stopButCredits();
        if (!s->pool3C)
            originalFaults(0x002DEE30, "no pool of sounds");
        s->pool3C->stopForPlace(30);
        s->m78[3] = 0;
    }
    if (!s->machine1)
        originalFaults(0x0025B3BC, "no first music machine");
    s->machine1->sceneAsked();
    if (!s->ring40)
        originalFaults(0x004EC874, "no ring");
    s->ring40->m84 = 0;
    s->ring40->m85 = 0;
    if (!s->pool38)
        originalFaults(0x00297648, "no sound object pool");
    s->pool38->refuseStarts();
    s->m78[10] = 1;
    if (!world)
        originalFaults(0x004EC894, "no object at 0x00709DF8");
    if (uint8_t(world->next.kind) == 8)
        playRoomNamed(*s, world->next);
}

// 0x00587BA8
bool SoundSystem::dataLoaded(const sead::SafeString& name) {
    name.assureTermination();
    if (!part24)
        originalFaults(0x00587BD0, "no archive player");
    if (!part24->part140)
        originalFaults(0x0056BD30, "no sound data manager");
    return soundLibrary().dataLoaded(*part24->part140, name.cstr());   // 0x0056BD28
}

// 0x004EA028
bool SoundSystem::loadNamed(const sead::SafeString& name) {
    const uint32_t id = itemId(name);
    return id != 0xFFFFFFFFu && soundLibrary().loadData(*part24->part140, id);   // 0x00495BD0
}

// 0x004EADBC
void SoundSystem::keepHeapLevel(int32_t depth) {
    if (uint32_t(depth) >= 4 || m10[depth] > 0)
        return;
    if (!part24)
        originalFaults(0x004EADE8, "no archive player");
    m10[depth] = soundLibrary().saveHeapState(*part24);
    for (int32_t i = depth + 1; i < 4; ++i)
        m10[i] = -1;
}

// 0x00588268
bool SoundSystem::riddleSoundPlays() {
    if (!part24)
        originalFaults(0x00588298, "no archive player");
    for (const char* sound : gameTables().riddleSounds) {
        const uint32_t id = itemId(sead::SafeString(sound));
        if (id != 0xFFFFFFFFu && poolHasSound(id))
            return true;
    }
    return false;
}

// 0x004EB350
void SoundSystem::command0BMusic1(uint8_t value) {
    if (!machine1)
        originalFaults(0x0025B74C, "no first music machine");
    machine1->part78.command0B(int8_t(value));
    machine1->mDB = value;
}

// ---- Its parts ----

// 0x00320EC4
void Part107C90::resetPlayerVolumes() {
    for (uint32_t i = 0; i < playerCount; ++i) {
        if (uint32_t(volumes.ptrNum) <= i)
            originalFaults(0x0010C7F8, "a sound player with no volume ramp");
        volumes.at(int32_t(i))->set(1.0f, 0);
    }
}

// 0x0029753C
void Pool1078C0::allowStarts() {
    for (int32_t i = 0; i < entries.size(); ++i) {
        Entry109994* const e = entries.at(i);
        e->m49 = 1;
        e->m4A = 1;
        e->m4B = 0;
    }
}

// 0x00297780
void Pool1078C0::resetVolumes() {
    ramp5C.set(1.0f, 0);
    ramp74.set(0.0f, 0);
    m8C = 0.0f;
    m90 = 0.0f;
}

// 0x002DEE24. Each entry's next is read before the entry is looked at.
void Pool107AF8::stopForPlace(int32_t frames) {
    if (list24.count == 0)
        return;
    for (sead::ListNode* n = list24.startEnd.next; n != &list24.startEnd;) {
        Entry109A64* const e = Entry109A64::entryOf(n);
        n = n->next;
        if (e->active()) {
            SoundSystem& s = system(0x005883B4);
            const uint32_t player = s.soundPlayerId(e->soundId());
            if (player == 0x04000002u || player == 0x04000003u || s.soundUserParamHas(e->soundId(), 0x10))
                continue;
            e->stop(frames);
            if (frames != 0)
                continue;
        }
        giveBack(e);
    }
}

// 0x002570F0
void Part109D78::reset() {
    ramp.set(0.0f, 0);
    m40 = 0.0f;
    m44 = 0.0f;
    m1C = 0.0f;
}

// 0x00149D44
void Part1064F8::stageEntered() {
    if (!part18)
        originalFaults(0x0010C7F8, "no Part109D78");
    part18->reset();
    m90[2] = 25.0f;   // +0x98
    m90[3] = 25.0f;   // +0x9C
    useFirstFloats();
    mA1 = 1;
    mA2 = 0;
}

// 0x004091F8
void Part1064F8::resetListener() {
    if (!params)
        originalFaults(0x00409208, "no listener's parameters");
    params->reset();
}

// 0x00409200. +0x30 to +0x38, where the listener is, stays.
void Params10C5EC::reset() {
    for (int i = 0; i < 12; ++i)
        m00[i] = 0.0f;
    for (int i = 15; i < 18; ++i)
        m00[i] = 0.0f;
    m60 = 1;
}

// ---- The first music machine ----

// 0x002591B4
void MusicMachine1::stageEntered() { takeRoom(0x002591DC, 0x00259200); }

void MusicMachine1::takeRoom(uint32_t worldFault, uint32_t rowFault) {
    room30 = room24;
    const Object00709DF8* const world = Object00709DF8::sInstance;
    if (!world)
        originalFaults(worldFault, "no object at 0x00709DF8: its room read through null");
    room24 = world->room;
    m40 = m3C;
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    if (!map)
        originalFaults(0x00582278, "no Mapdata object at 0x0070C8E0");
    const MapRow* const row = map->row(world->room.kind, world->room.number);
    if (!row)
        originalFaults(rowFault, "a kind with no rows: its sound group read through null");
    m3C = row->group;
}

// 0x00259938
void MusicMachine1::raiseRoomVolumes() {
    SoundSystem& s = system(0x00297448);
    s.setPoolRamp5C(volume005380E0(), 30);
    s.setPart34Ramp(volume005381B4(), 30);
    s.setPoolRamp74(m3C == 0x11 ? 0.8f : 0.0f, 30);
}

// 0x00259304
void MusicMachine1::setRoomVolumes() {
    SoundSystem& s = system(0x00297448);
    s.setPoolRamp5C(volume005380E0(), 0);
    s.setPart34Ramp(volume005381B4(), 0);
    s.setPoolRamp74(0.0f, 0);
}

// 0x00259214
void MusicMachine1::kindDropped() {
    SoundSystem& s = system(0x00297448);
    s.setPoolRamp5C(0.0f, 30);
    s.setPart34Ramp(0.0f, 30);
    s.setPoolRamp74(0.0f, 30);
    const int8_t mode = int8_t(engineMode(0x00259260));
    if (mode == 3)
        return;
    const Object00709DF8* const world = Object00709DF8::sInstance;
    const auto outside = [](const Room& r) { return r.kind == 8 || r.kind == 0x26; };
    if (!world || mode == 2 || outside(world->next) || outside(world->room))
        s.loadHeapStart();
    else if (m3C != 0x1A)
        s.loadHeapLevel(1);
    else if (s.m78[9] != 0)
        s.loadHeapStart();
}

// 0x00259550
void MusicMachine1::loadGroups(const Room& room) {
    const GameTables& t = gameTables();
    const int8_t mode = int8_t(engineMode(0x00259568));
    if (mode == 3)
        return;
    if (mode == 2) {
        loadGroup(sead::SafeString(t.loadGroupTexts[0]), 2);
        return;
    }
    if (room.kind == -1)
        return;
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    if (!map)
        originalFaults(0x00582278, "no Mapdata object at 0x0070C8E0");
    const MapRow* const row = map->row(room.kind, room.number);
    if (!row)
        originalFaults(0x002595A4, "a kind with no rows: its sound group read through null");
    const int32_t group = int32_t(row->group);
    if (!object00709DF8Is8Or26() && group != 0x1A)
        loadGroup(sead::SafeString(t.commonLoadGroup), 1);

    sead::FixedSafeString<64> text;   // built in line
    sead::BufferedSafeString out(text);
    const sead::SafeString name(text.cstr());
    if (room.kind == 8) {
        out.format(t.demoGroupFormat, int32_t(uint32_t(room.number) + 1));
    } else {
        if (room.kind < 0 || room.kind >= 0x40)
            originalFaults(0x001001A6, "a kind outside the 64 with a name: what lies past their table is read as a text");
        out.format(t.kindGroupFormat, lightSettingName(room.kind).cstr());
    }
    if (system(0x00588370).hasItem(name)) {
        if (group != 0x1A && group != 0xB) {
            if (room.kind == 1 && room.number == 0x1E && room.m08 == 2) {
                out.format("%s", t.loadGroupTexts[1]);
            } else if (room.kind == 0x15) {
                const Object0070B728* const save = Object0070B728::sInstance;
                out.format("%s", t.loadGroupTexts[save && save->flag(0x2D2) ? 3 : 2]);
            }
            loadGroup(name, 2);
            if (group <= 0)
                return;
        }
    } else if (group <= 0) {
        return;
    }
    if (group >= 37)   // the names of the next table are read there
        originalFaults(0x00259754, "a sound group past the 37 with names");
    out.format(t.soundGroupFormat, t.loadGroupNames[group]);
    loadGroup(name, 3);
}

// 0x0025B57C
bool MusicMachine1::loadGroup(const sead::SafeString& name, int32_t depth) {
    SoundSystem& s = system(0x00588414);
    if (s.lacksItem(name))
        return false;
    name.assureTermination();
    if (s.dataLoaded(name) || !s.loadNamed(name))
        return false;
    s.keepHeapLevel(depth);
    return true;
}

// 0x00537F54
bool MusicMachine1::musicGoesOn(const Room& room) const {
    const int8_t mode = int8_t(engineMode(0x00537F6C));
    if (mode == 3 || mode == 2)
        return true;
    sead::FixedSafeString<64> name;   // built in line
    sead::BufferedSafeString out(name);
    const bool named = chooseRoomMusic(&out, room, 1);
    const int32_t kind = room.kind;
    SoundSystem& s = system(0x00540368);
    const bool kept = (s.anyMusicKind(1) && kind == 2) || (s.anyMusicKind(2) && kind == 3);
    if (kept && !named)
        return true;
    if (named) {
        if (s.anyMusicKind(4))
            return false;
        if (s.anyMusicKind(0x10) && !s.anyMusicKind(0x20))
            return false;
        if (s.musicPlays(sead::SafeString(name.cstr())))
            return true;
    }
    // A bit for each kind (setBit); 0x40 and up, and below 0, have none (the original's look at +0x60 is never reached).
    if (uint32_t(kind) >= 0x40)
        return false;
    return (m58[kind >= 0x20 ? 1 : 0] & 1u << (kind & 0x1F)) != 0;
}

// ---- The third machines ----

// 0x00259118
void MusicMachine3::clearSoundE4() {
    if (m64[6] != 0 || !handle.sound)
        return;
    SoundLibrary& library = soundLibrary();
    library.soundCommand0B(*handle.sound, 1);   // 0x0040D864
    if (handle.sound)
        library.setSoundE4(*handle.sound, 0.0f);   // 0x0040D8C0
}

// 0x00258CCC
void MusicMachine3::pause65(int32_t frames) {
    if (m64[1] != 0)
        return;
    if (handle.sound)
        soundLibrary().pauseSound(*handle.sound, true, frames);   // 0x0048BCBC, 0x0040DA3C
    m64[1] = 1;
}

// 0x00258F24
void MusicMachine3::resume65(int32_t frames) {
    if (m64[1] == 0)
        return;
    m64[1] = 0;
    if (m64[2] == 0 && m64[3] == 0 && handle.sound)
        soundLibrary().pauseSound(*handle.sound, false, frames);   // 0x0048BCF4, 0x0040DA3C
}

// 0x002581CC
void MusicMachine3::resume66(int32_t frames) {
    if (m64[2] == 0)
        return;
    m64[2] = 0;
    if (m64[1] == 0 && m64[3] == 0 && handle.sound)
        soundLibrary().pauseSound(*handle.sound, false, frames);   // 0x0048BCF4, 0x0040DA3C
}

// ---- The second music machine ----

// 0x00293F60
void MusicMachine2::worldFrame() {
    // Nothing held plays any more: the rest go on, but behind a battle's only the battle's.
    if ((m128 & 0x10) != 0) {
        bool held = false, battle = false;
        eachMachine(lists[0], [&](MusicMachine3& m) { held = held || m.m64[6] != 0; });
        if (!held) {
            eachMachine(lists[0], [&](MusicMachine3& m) {
                m.resume66(30);
                battle = battle || (m.m38 & 4) != 0;
            });
            if (battle)
                eachMachine(lists[0], [](MusicMachine3& m) {
                    if ((m.m38 & 4) == 0)
                        m.pause65(0);
                });
            m128 &= ~0x18u;
            const int8_t mode = int8_t(engineMode(0x00294088));
            SoundSystem& s = system(0x004EC014);
            if (mode == 2 || mode == 3)
                s.setPlayerVolumes(0, 0.0f);
            else
                s.setPlayerVolumes(30, 1.0f);
        }
    }
    if ((m128 & 4) != 0 && !system(0x00588290).riddleSoundPlays()) {
        m128 &= ~4u;
        ramp(*this, 3).set(1.0f, 120);
    }

    const Object0070FB60* const link = Object0070FB60::sInstance;
    if (!link)
        originalFaults(0x00556E64, "no Link object");
    const bool not1 = link->part28Not1();
    // What the settings do to the music: docs/sound.md, "What a sound player does to its sounds".
    if ((m128 & 1) != 0) {
        if (!not1)
            clearPlayer0();
    } else if (not1) {
        SoundPlayer& p = firstPlayer(*this);
        p.set44(2, 0.7f);
        p.m40 = 0.0f;
        p.set50(0, 1.0f);
        p.set50(1, 1.0f);
        p.m4C = -0.1f;
        ramp(*this, 0).set(0.8f, 10);
        m128 = (m128 & ~2u) | 1;
        eachMachine(lists[0], [](MusicMachine3& m) { m.setSoundE4(0.25f); });
        system(0x004EB358).command0BMusic1(0);
    } else if ((m128 & 2) != 0) {
        if (!Object0070FB60::part14ByteC0(link)) {
            clearPlayer0();
            m128 &= ~2u;
        }
    } else if (Object0070FB60::part14ByteC0(link)) {   // the Hint Glasses on
        clearPlayer0();
        SoundPlayer& p = firstPlayer(*this);
        p.m40 = -0.5f;
        p.set50(0, 1.0f);
        p.m4C = -0.0f;
        ramp(*this, 0).set(0.7f, 10);
        m128 |= 2;
    }

    state.executeState(0x00294338);

    // After a battle: its music goes on for +0x1A8 frames, then ends, and what comes after it plays.
    if (int32_t(m1A8) <= 0)
        return;
    if (anyKind(4)) {
        if (--m1A8 == 0 && stopMachines(4, -1, 5, 0))
            playKind8();
    } else {
        resume65All(120);
        freeKinds(8);
        m1A8 = 0;
    }
}

// 0x0029536C
void MusicMachine2::clearPlayer0() {
    SoundPlayer& p = firstPlayer(*this);
    p.set44(2, 0.0f);
    p.m40 = 0.0f;
    p.set50(0, 0.0f);
    p.set50(1, 0.0f);
    p.m4C = 0.0f;
    ramp(*this, 0).set(1.0f, 10);
    m128 &= ~1u;
    eachMachine(lists[0], [](MusicMachine3& m) { m.clearSoundE4(); });
    if (lists[3].count != 0)   // the ones fading out counted, but the playing ones told again
        eachMachine(lists[0], [](MusicMachine3& m) { m.clearSoundE4(); });
    system(0x004EB358).command0BMusic1(1);
}

// 0x002972C0
void MusicMachine2::resume65All(int32_t frames) {
    eachMachine(lists[0], [&](MusicMachine3& m) { m.resume65(frames); });
}

// 0x0029669C
void MusicMachine2::playKind8() {
    for (int i : {2, 1}) {
        MusicMachine3* first = nullptr;
        eachMachine(lists[i], [&](MusicMachine3& m) {
            if (!first && (m.m38 & 8) != 0)
                first = &m;
        });
        if (!first)
            continue;
        if (m1A4 != 0)
            playId(first->handle.sound ? soundLibrary().soundId(*first->handle.sound) : 0xFFFFFFFFu, 0);
        return;
    }
}

// 0x00296190. Each machine's next is read before it is moved.
void MusicMachine2::stopForPlace(int32_t frames) {
    if (lists[0].count != 0)
        for (sead::ListNode* n = lists[0].startEnd.next; n != &lists[0].startEnd;) {
            MusicMachine3& m = *reinterpret_cast<MusicMachine3*>(n);
            n = n->next;
            if ((m.m38 & 0x80) != 0 && m.m64[7] == 0)
                continue;
            m.stop(frames);
            lists[0].erase(&m.node);
            if (frames == 0)
                m.reset();
            lists[frames != 0 ? 3 : 4].pushBack(&m.node);
        }
    for (int i : {1, 2}) {
        if (lists[i].count == 0)
            continue;
        for (sead::ListNode* n = lists[i].startEnd.next; n != &lists[i].startEnd;) {
            MusicMachine3& m = *reinterpret_cast<MusicMachine3*>(n);
            n = n->next;
            if (m.waiting())
                freeMachine(*this, lists[i], m);
        }
    }
}

}  // namespace sound
}  // namespace albw
