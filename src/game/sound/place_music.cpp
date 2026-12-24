// The music of a place Link has come to (docs/sound.md, "The music as a place is entered"), decompiled by hand: which tune
// plays, whether the one before goes on, and what the first music machine remembers of the place for the next one.
#include "game/app/engine_singleton.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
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

// The room of the world Link is in; `at` reads its kind.
const Room& roomNow(uint32_t at) {
    if (!Object00709DF8::sInstance)
        originalFaults(at, "no object at 0x00709DF8: its room read through null");
    return Object00709DF8::sInstance->room;
}

bool plays(const char* name) { return system(0x00540A70).musicPlays(sead::SafeString(name)); }

constexpr int32_t kFrames = 60, kFramesWalked = 30;   // how long the music before takes to go

}  // namespace

// ---- The second music machine ----

// 0x00540AE8
bool MusicMachine2::anyListed() const { return lists[0].count != 0; }

// 0x00540784
bool MusicMachine2::anyListedOrWaiting() const {
    if (lists[0].count != 0)
        return true;
    for (int i : {2, 1}) {
        const sead::OffsetList& list = lists[i];
        if (list.count == 0)
            continue;
        for (const sead::ListNode* n = list.startEnd.next; n != &list.startEnd; n = n->next)
            if (reinterpret_cast<const MusicMachine3*>(n)->waiting())
                return true;
    }
    return false;
}

// 0x00296C48. Past the ramps or the nodes there are the original sets one through null.
void MusicMachine2::putBack(int32_t frames) {
    for (int32_t i = 0; i < 4; ++i) {
        if (uint32_t(ramps.ptrNum) <= uint32_t(i))
            originalFaults(0x0010C7F8, "no such volume ramp of the second music machine's");
        ramps.at(i)->set(1.0f, frames);
    }
    for (int32_t i = 0; i < 3; ++i) {
        if (uint32_t(nodes.ptrNum) <= uint32_t(i))
            originalFaults(0x0010C7F8, "no such node of the second music machine's");
        nodes.at(i)->set(1.0f, frames);
    }
    clearPlayer0();
    state.changeState(0);
    m1A5 = 0;
    m128 = 0;
}

// ---- The first music machine ----

// 0x00538FEC
bool MusicMachine1::musicGoesOnHere() const { return musicGoesOn(roomNow(0x005382C8)); }

// 0x0053819C
bool MusicMachine1::cameFromCutscene() const { return room30.kind == 8 || room30.kind == 0x26; }

// 0x00538274. The original asks for more kinds and then takes them out again.
bool MusicMachine1::cameFromIndoors() const { return room30.kind == 2 || room30.kind == 3; }

// 0x00538F00
bool MusicMachine1::roomMusicIs(const sead::SafeString& name) {
    sead::FixedSafeString<64> chosen;   // built in line
    sead::BufferedSafeString out(chosen);
    return roomMusic(out, 1) && sead::SafeString(chosen.cstr()).isEqual(name);
}

// 0x0025AA50, which runs on into 0x002599A4
void MusicMachine1::placeMusicChosen(bool walked) {
    const auto& names = gameTables().roomFieldNames;
    // Where the tune of a place may be heard on: the kinds of place it goes on into (musicGoesOn).
    switch (roomNow(0x0025AA78).kind) {
    case 0:
        if (plays(names[9])) {
            setBit(2);
            setBit(0xC);
        }
        break;
    case 0xC:
        if (roomMusicIs(sead::SafeString(names[9])))
            setBit(0);
        break;
    case 0x10:
        if (plays(names[25]))
            setBit(0x10);
        break;
    default:
        break;
    }
    if (m3C >= 4 && m3C <= 6 && plays(names[4])) {
        setBit(0);
        if (m3C != 5)
            setBit(2);
    }
    stateForPlace(walked);
}

// 0x002599A4
void MusicMachine1::stateForPlace(bool walked) {
    const int32_t kind = roomNow(0x002599BC).kind;
    if (walked)
        takeRoom(0x002599BC, 0x00259A00);
    switch (kind) {
    case 8:
    case 0x26:
        state.changeState(2);
        break;
    case 9:
    case 0xA:
    case 0xB:
    case 0xC:
        state.changeState(int8_t(kind - 6));
        break;
    default:
        if (m3C == 0x11) {
            SoundSystem& s = system(0x004EAA44);
            s.listenSecond();
            s.m60[0] |= 4;
        } else if (m3C == 0x13) {
            SoundSystem& s = system(0x004EAE3C);
            s.listenThird();
            s.m60[0] |= 4;
        }
        if (m3C >= 37)   // FIX (A): docs/fixes.md
            originalFaults(0x00259B1C, "a sound group past the 37 with a state: what lies past their table is read as one");
        if (state.current != gameTables().groupStates[m3C])
            state.changeState(gameTables().groupStates[m3C]);
        break;
    }
    m54 = 0;
}

// ---- The sound system's own ----

// 0x004EAA3C
void SoundSystem::listenSecond() {
    if (!part34)
        originalFaults(0x0014A0A0, "no 3D sound part");
    part34->useSecondFloats();   // 0x0014A098
    m60[0] &= ~1u;
}

// 0x004EAE34
void SoundSystem::listenThird() {
    if (!part34)
        originalFaults(0x0014A0C8, "no 3D sound part");
    part34->useThirdFloats();   // 0x0014A0C0
    m60[0] = (m60[0] & ~1u) | 4;
}

// 0x004EA1E4
void SoundSystem::startPlaceMusic(bool walked) {
    if (!EngineSingleton::sInstance)
        originalFaults(0x004EA200, "no engine singleton: its +0x25 read through null");
    const auto mode = [] { return EngineSingleton::sInstance->m25; };
    if (mode() == 2 || mode() == 3) {
        m78[6] = 0;
        m78[7] = 0;
        if (!machine2)
            originalFaults(0x00296C74, "no second music machine");
        machine2->putBack(0);
        return;
    }

    if (!machine1)
        originalFaults(0x005380C0, "no first music machine: its +0x58 read through null");
    const GameTables& names = gameTables();
    const bool byName = m78[7] != 0 || object00709DF8Is8Or26();
    const bool goesOn = machine1->musicGoesOnHere() && machine2->anyUnheld();
    if (goesOn && machine1->cameFromIndoors())
        machine2->raiseThirdNode(45);
    clearMusic1Words();   // 0x0025A654

    const auto choose = [&] {
        int32_t before = kFrames;
        if (walked) {
            before = kFramesWalked;
        } else if (m78[10] != 0) {   // another stage of the same kind of place
            const int32_t kind = Object00709DF8::sInstance->room.kind;
            if (kind >= 9 && kind <= 0x15 && machine2->playsName(sead::SafeString(names.bossClearName)))
                return;
            before = kFramesWalked;
        }
        if (goesOn)
            return;

        sead::FixedSafeString<64> text;   // 0x00689024
        sead::BufferedSafeString out(text);
        const bool named = MusicMachine1::roomMusic(out, 1);
        const sead::SafeString name(text.cstr());
        if (named && machine2->playsName(name))
            return;

        // The music before goes; what a cutscene or the staff credits play may last.
        bool wasListed = machine2->anyListed();
        if (wasListed) {
            const bool mayLast = m78[6] == 0 && (machine2->playsName(sead::SafeString(names.staffCreditName)) ||
                                                machine1->cameFromCutscene());
            if (mayLast)
                machine2->stopForPlace(before);
            else
                machine2->stopAll(before);
        } else if (machine2->anyListedOrWaiting()) {
            machine2->stopAll(0);
        }
        if (!named) {
            if (!object00709DF8Is8Or26() && mode() != 3)
                machine2->freeListed();
            return;
        }
        machine2->freeListed();
        if (itemId(name) == 0xFFFFFFFFu)
            return;

        int32_t wait = 30;
        if (wasListed && (walked || m78[10] != 0))
            wait = before + 10;
        const Object0070FB60* const link = Object0070FB60::sInstance;
        if (!link)
            originalFaults(0x00556E7C, "no Link object");
        if (link->part14Is(0x61) || name.isEqual(sead::SafeString(names.crossBattleName)) || byName)
            machine2->playByName(name);
        else if (name.isEqual(sead::SafeString(names.darkFieldNames[1])) || darkFieldRoom(Object00709DF8::sInstance->room))
            machine2->play(name, 60, 1, 1);
        else
            machine2->play(name, wait, 0, 0);
        // then the first machine's playByName, which does nothing
    };
    choose();

    if (!goesOn)
        machine2->putBack(30);
    if (!part24)
        originalFaults(0x00320E88, "no archive player");
    for (uint32_t id : {4u, 8u, 9u, 10u, 5u, 7u, 6u})
        part24->setPlayerVolume(0x04000000u + id, walked ? 15 : 0, 1.0f);
    machine1->placeMusicChosen(walked);
    m78[10] = 0;
    m78[3] = 1;
    m78[6] = 0;
    m78[7] = 0;
}

// 0x002976F8, which runs on into 0x00297724
void SoundSystem::walkedOver(SoundSystem* s) {
    if (!s)
        originalFaults(0x00297700, "no sound system");
    if (!s->pool3C)
        originalFaults(0x002DEFE4, "no pool of sounds");
    s->pool3C->stopForScroll(30);   // 0x002DEFD8
    s->startPlaceMusic(true);
    if (!s->pool38)
        originalFaults(0x00297724, "no sound object pool");
    s->pool38->limitStarts();
}

// ---- Its parts ----

// 0x00297724
void Pool1078C0::limitStarts() {
    for (int32_t i = 0; i < entries.size(); ++i)
        entries.at(i)->m4B = 1;
}

}  // namespace sound
}  // namespace albw
