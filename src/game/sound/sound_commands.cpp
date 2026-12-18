// The sound commands the event scripts run (docs/sound.md, "The sound commands"), decompiled by hand: the dispatcher,
// the seventeen commands and the helpers they reach, each up to the first function not ported yet, where the program
// stops naming it.
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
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

// A third machine from its node (its first member).
MusicMachine3* machineOf(sead::ListNode* node) { return reinterpret_cast<MusicMachine3*>(node); }

// A row of 0x007120E4 put in a 64-character string as 0x004994B0 does: it formats with the row's name as the format,
// and none of the names holds a '%' (checked in the player's code.bin), so the name is copied, cut to 63 characters.
void rowName(sead::FixedSafeString<64>& out, uint32_t row) {
    out.copy(sead::SafeString(gameTables().soundRows[row].name));
}

}  // namespace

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

// 0x0032178C, 0x00321794
void SoundSystem::runCommand(uint32_t index, int32_t arg) {
    if (index >= 17)
        return;
    if (!commands)
        originalFaults(0x0032179C, "no sound commands");
    commands->commands[index].invoke(arg);   // the delegate's invoke (0x0068B714)
}

// 0x00587FCC
uint32_t SoundSystem::itemId(const sead::SafeString& name) {
    name.assureTermination();
    if (!part24)
        originalFaults(0x00587FF0, "no archive player");
    Part10CAAC* data = part24->part140;
    if (!data)
        originalFaults(0x0057F264, "no sound data manager");
    SoundLibrary& library = soundLibrary();
    if (!library.hasArchive(*data))   // 0x0057F260
        originalFaults(0x0056D3E4, "no open sound archive");
    return library.itemId(*data, name.cstr());   // 0x0056D3E4
}

// 0x005883B0
uint32_t SoundSystem::soundPlayerId(uint32_t id) {
    if (!part24)
        originalFaults(0x005883C0, "no archive player");
    Part10CAAC* data = part24->part140;
    if (!data)
        originalFaults(0x0057F264, "no sound data manager");
    SoundLibrary& library = soundLibrary();
    if (!library.hasArchive(*data))   // 0x0057F260
        originalFaults(0x00569718, "no open sound archive");
    return library.soundPlayerId(*data, id);   // 0x00569710
}

// 0x00588174
uint32_t SoundSystem::soundUserParam(uint32_t id) {
    if (!part24)
        originalFaults(0x00588180, "no archive player");
    Part10CAAC* data = part24->part140;
    if (!data)
        originalFaults(0x0057F264, "no sound data manager");
    SoundLibrary& library = soundLibrary();
    if (!library.hasArchive(*data))   // 0x0057F260
        originalFaults(0x0056988C, "no open sound archive");
    return library.soundUserParam(*data, id);   // 0x00569884
}

// 0x00297298, 0x002972A0
bool SoundSystem::stopMusic(int32_t arg) {
    if (!machine2)
        originalFaults(0x00296DA0, "no second music machine");
    return machine2->stopMachines(0x10000, -1, arg, 1);
}

// 0x00296A38
void SoundSystem::markMachines() {
    if (!machine2)
        originalFaults(0x00296A58, "no second music machine");
    machine2->markListed();
}

// 0x00296A40
void MusicMachine2::markListed() {
    for (uint32_t i = 0; i < 3; ++i) {
        sead::OffsetList& list = lists[i];
        if (list.count == 0)
            continue;
        for (sead::ListNode* n = list.startEnd.next; n != &list.startEnd; n = n->next) {
            MusicMachine3* m = machineOf(n);
            m->m38 |= 0x200;
            m->m64[8] = 1;   // +0x6C
        }
    }
}

// 0x00296D70, up to its first stop.
bool MusicMachine2::stopMachines(uint32_t mask, int32_t which, int32_t arg, int32_t keepHeld) {
    (void)arg;   // passed on at the stops (0x00258CA8)
    const bool any = which == -1;
    const bool all = (mask & 0x10000) != 0;
    if (lists[0].count != 0) {
        for (sead::ListNode* n = lists[0].startEnd.next; n != &lists[0].startEnd;) {
            sead::ListNode* next = n->next;
            MusicMachine3* m = machineOf(n);
            if (!any)
                notPorted(0x00537E04);   // whether the machine plays `which`
            if (all || (m->m38 & mask) != 0) {
                const bool held = m->m64[6] != 0;   // +0x6A
                if (!held || keepHeld == 0)
                    notPorted(0x00258CA8);   // the machine stopped, then moved to the free lists
            }
            n = next;
        }
    }
    for (uint32_t i = 1; i < 3; ++i)
        if (lists[i].count != 0 && lists[i].startEnd.next != &lists[i].startEnd)
            notPorted(0x00537D70);   // whether the machine is playing
    return false;
}

// 0x0025BDA4, up to its check.
uint32_t Ring106FC4::startByName(Ring106FC4* ring, const sead::SafeString& name) {
    const uint32_t id = SoundSystem::sInstance->itemId(name);
    if (id == 0xFFFFFFFFu)
        return 0;
    if (!ring)
        originalFaults(0x0025B97C, "no ring");
    if (!ring->mayStart(id))
        return 0;
    notPorted(0x002DEB34);   // the next free slot of the ring's player
}

// 0x0025B970, up to the calls its sound's user parameter leads to.
bool Ring106FC4::mayStart(uint32_t id) {
    SoundSystem* system = SoundSystem::sInstance;
    if (m84 == 0) {
        // The players 2 and 3 may start; 5 to 7 only with +0x85 set; any other (and none) may not.
        const uint32_t player = system->soundPlayerId(id) - 0x04000002u;
        if (player >= 6 || player == 2)
            return false;
        if (player >= 3 && m85 == 0)
            return false;
    }
    const uint32_t param = system->soundUserParam(id);
    if (param & 4) {
        notPorted(0x00547224);   // the singleton asked about the sound (its answer refuses the start when not 0)
    } else if ((param & 1) && id != 0xFFFFFFFFu && list58.count != 0 && list58.front() != list58.end()) {
        notPorted(0x0052EF04);   // each of the list's sounds asked whether it is `id` (one that is refuses it)
    }
    if (param & 8)
        notPorted(0x002DF174);   // the singleton told of the sound
    else if (param & 2)
        notPorted(0x0025BCE8);   // the ring's own handling of the sound
    return true;
}

// 0x003217B0
void Commands107D38::command003217B0(int32_t arg) {
    if (uint32_t(arg) >= 0x47)
        return;
    const sead::SafeString name(gameTables().soundNames[arg]);
    Ring106FC4::startByName(system(0x003217E4).ring40, name);
}

// 0x00321738
void Commands107D38::command00321738(int32_t arg) {
    if (uint32_t(arg) >= 0x47)
        return;
    notPorted(0x0025BCAC);
}

// 0x0032181C
void Commands107D38::command0032181C(int32_t arg) {
    if (uint32_t(arg) > 12)
        return;
    sead::FixedSafeString<64> name;
    if (arg == 0)
        notPorted(0x00539000);   // the first machine's current name into `name` (0x0053900C)
    rowName(name, uint32_t(arg));
    notPorted(0x00540A70);       // whether that music is the one playing
}

// 0x00321800
void Commands107D38::command00321800(int32_t arg) {
    if (arg < 0)
        return;
    system(0x00297298).stopMusic(arg);
}

// 0x0032140C
void Commands107D38::command0032140C(int32_t arg) {
    if (uint32_t(arg) > 12)
        return;
    sead::FixedSafeString<64> name;
    if (arg == 0)
        notPorted(0x00539000);
    rowName(name, uint32_t(arg));
    notPorted(0x00297138);
}

// 0x00321610
void Commands107D38::command00321610(int32_t arg) {
    if (arg < 0)
        return;
    system(0x00321624).m74 = arg > 0 ? 1 : 0;
}

// 0x0032153C
void Commands107D38::command0032153C(int32_t arg) {
    if (arg < 0)
        return;
    system(0x00321550).m76 = arg > 0 ? 1 : 0;
}

// 0x00321690
void Commands107D38::command00321690(int32_t arg) {
    if (uint32_t(arg) > 12)
        return;
    sead::FixedSafeString<64> name;
    if (arg == 0)
        notPorted(0x00539000);
    rowName(name, uint32_t(arg));
    notPorted(0x004EBB28);   // with the row's third word
}

// 0x00321634
void Commands107D38::command00321634(int32_t arg) {
    (void)arg;   // below 0 taken as 0
    notPorted(0x004EC4FC);
}

// 0x00321560
void Commands107D38::command00321560(int32_t) { notPorted(0x004EB4A4); }

// 0x00321570
void Commands107D38::command00321570(int32_t arg) {
    if (uint32_t(arg) > 12)
        return;
    sead::FixedSafeString<64> name;
    if (arg == 0)
        notPorted(0x00539000);
    rowName(name, uint32_t(arg));
    notPorted(0x00296784);
}

// 0x00321650
void Commands107D38::command00321650(int32_t) { system(0x00296A38).markMachines(); }

// 0x003213FC
void Commands107D38::command003213FC(int32_t) { notPorted(0x002973C4); }

// 0x003214AC
void Commands107D38::command003214AC(int32_t arg) {
    if (arg != 0)
        return;
    notPorted(0x002944C4);   // with the name at 0x00711FB0
}

// 0x003214F4
void Commands107D38::command003214F4(int32_t arg) {
    if (arg != 0)
        return;
    notPorted(0x004EA120);   // with the name at 0x00711FB0
}

// 0x00321678
void Commands107D38::command00321678(int32_t) { system(0x00321684).m78[8] = 0; }   // +0x80

// 0x00321660
void Commands107D38::command00321660(int32_t) { system(0x0032166C).m78[8] = 1; }

}  // namespace sound
}  // namespace albw
