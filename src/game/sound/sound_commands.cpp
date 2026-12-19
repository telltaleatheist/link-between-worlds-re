// The sound commands the event scripts run (docs/sound.md, "The sound commands"), decompiled by hand: the dispatcher,
// the seventeen commands and the helpers they reach, each up to the first function not ported yet, where the program
// stops naming it.
#include "game/app/engine_singleton.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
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
            if (!any && !m->plays(uint32_t(which))) {
                n = next;
                continue;
            }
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
    } else if ((param & 1) && id != 0xFFFFFFFFu && list58.count != 0) {
        for (sead::ListNode* n = list58.startEnd.next; n != &list58.startEnd; n = n->next)
            if (entryOf(n)->isSound(id))
                return false;
    }
    if (param & 8)
        notPorted(0x002DF174);   // the singleton told of the sound
    else if (param & 2)
        stopById(id, 0);
    return true;
}

// 0x0025BCAC
void Ring106FC4::stopByName(Ring106FC4* ring, const sead::SafeString& name, int32_t frames) {
    const uint32_t id = SoundSystem::sInstance->itemId(name);
    if (id == 0xFFFFFFFFu)
        return;
    if (!ring)
        originalFaults(0x0025BD00, "no ring");
    ring->stopById(id, frames);
}

// 0x0025BCE8. Each entry's next is read before the entry is looked at, so an entry taken out does not end the walk.
void Ring106FC4::stopById(uint32_t id, int32_t frames) {
    if (id == 0xFFFFFFFFu || list58.count == 0)
        return;
    for (sead::ListNode* n = list58.startEnd.next; n != &list58.startEnd;) {
        sead::ListNode* next = n->next;
        RingEntry* e = entryOf(n);
        bool remove = !e->active();
        if (!remove && e->isSound(id)) {
            e->stop(frames);
            remove = frames == 0;
        }
        if (remove)
            list58.erase(n);
        n = next;
    }
}

// 0x0052EF6C
bool RingEntry::active() const {
    if (m109 != 0)
        return true;
    if (!handle)
        originalFaults(0x0057D86C, "an entry with no handle");
    return handle->attached();
}

// 0x0052EF04
bool RingEntry::isSound(uint32_t id) const {
    if (!active())
        return false;
    uint32_t own = mE0;
    if (handle && handle->attached())
        own = soundLibrary().soundId(*handle->sound);
    else if (!handle)
        originalFaults(0x0057D86C, "an entry with no handle");
    return own == id || mE4 == id;
}

// 0x00110DB8, falling into 0x00110DDC.
void RingEntry::stop(int32_t frames) {
    if (m109 != 0)
        m109 = 0;
    mF8 = 0;
    mF4 = 0x00FFFFFF;
    if (!handle)
        originalFaults(0x00110DDC, "an entry with no handle");
    stopHandle(*handle, frames);
}

// 0x00110DDC
void stopHandle(SoundHandle& handle, int32_t frames) {
    if (handle.sound)
        soundLibrary().stopSound(*handle.sound, frames);
}

// 0x00537E04
bool MusicMachine3::plays(uint32_t id) const {
    return handle.attached() && soundLibrary().soundId(*handle.sound) == id;
}

// 0x00257FC4
void MusicMachine3::playNext(const sead::SafeString& name, int32_t frames) {
    SoundSystem* sys = SoundSystem::sInstance;
    if (handle.attached()) {
        const uint32_t playing = soundLibrary().soundId(*handle.sound);
        if (playing == sys->itemId(name)) {
            m40 = -1;
            return;
        }
    }
    m40 = int32_t(sys->itemId(name));
    m44[1] = uint32_t(frames);   // +0x48
    m64[0] = 0;
}

// 0x00258E74
bool MusicMachine3::startByName(Part10C428& actor, const sead::SafeString& name, int32_t frames) {
    SoundSystem* sys = SoundSystem::sInstance;
    if (sys->lacksItem(name))
        return false;
    m44[0] = 0;   // +0x44
    return start(actor, sys->itemId(name), frames);
}

// 0x00258F5C. The start info's members the original leaves as its stack had them are 0 (SoundStartInfo).
bool MusicMachine3::start(Part10C428& actor, uint32_t id, int32_t frames) {
    if (id == 0xFFFFFFFFu)
        return false;
    SoundLibrary& library = soundLibrary();
    m40 = -1;
    if (m64[0] != 0) {
        if (handle.attached())
            return false;
        m64[0] = 0;
    }
    if (handle.attached() && library.soundId(*handle.sound) == id)
        return false;
    if (handle.sound && library.soundVirtual14(*handle.sound)) {
        stopHandle(handle, 0);
        m40 = -1;
        m64[0] = 0;
    }
    if (frames > 0) {
        SoundStartInfo info;
        info.m00 = 1;
        info.m04 = 2;
        info.m08 = frames;
        info.m20 = -1;
        info.m24 = -1;
        info.m28 = -1;
        info.m2C = -1;
        info.m3D = 0xFF;
        m44[1] = uint32_t(frames);   // +0x48
        startResult = library.startSound(actor, handle, id, &info);
    } else {
        startResult = library.startSound(actor, handle, id, nullptr);
    }
    if (startResult == 0)
        classify(id);
    m64[0] = 0;
    return startResult == 0;
}

// 0x0025716C. The four names are those of the table at 0x00711EB0 (+0, +0x14, +8, +0x10); the others are the code's
// own (0x002574E4 to 0x00257514).
void MusicMachine3::classify(uint32_t id) {
    SoundSystem* sys = SoundSystem::sInstance;
    SoundLibrary& library = soundLibrary();
    const char* label = sys->itemLabel(id);
    if (!label)
        originalFaults(0x002571D8, "a sound with no label");
    sead::FixedSafeString<64> name;
    name.copy(sead::SafeString(label));
    auto has = [&](const char* text) { return sead::include(sead::SafeString(name.cstr()), sead::SafeString(text)); };
    const auto& names = gameTables().musicNames;
    bool field = has(names[0]);
    if (!field && handle.attached()) {
        const uint32_t playing = library.soundId(*handle.sound);
        field = playing == sys->itemId(sead::SafeString(names[5]));
    }
    if (field) {
        m38 |= 1;
    } else if (has(names[2]) || has(names[4])) {
        m38 |= 2;
    } else if (has("BATTLE_ROOM_FIN")) {
        m38 |= 8;
    } else if (has("BATTLE_ROOM")) {
        m38 |= 4;
    } else if (has("BOSS")) {
        m38 |= 0x10;
        if (has("BOSS_CLEAR"))
            m38 |= 0x20;
    } else if (has("BARD")) {
        m38 |= 0x40;
        m64[8] = 1;   // +0x6C
        m60 = 3;
    }
    bool flag80 = object00709DF8Is8Or26();
    if (!flag80) {
        if (!EngineSingleton::sInstance)
            originalFaults(0x0025743C, "no engine singleton");
        flag80 = EngineSingleton::sInstance->m25 == 3;
    }
    if (flag80)
        m38 |= 0x80;
    const uint32_t param = sys->soundUserParam(id);
    if (param & 0xC00000) {
        m64[8] = 1;
        if (param & 0x800000)
            m38 |= 0x200;
    }
    if (m64[8] != 0)
        owner->raiseNode();
    setTrackVolume(m60, 1.0f, 0);
    setTrackVolume(uint16_t(~m60), 0.0f, 0);
    m60 = 1;
}

// 0x00258038
void MusicMachine3::setTrackVolume(uint32_t mask, float volume, int32_t frames) {
    SoundLibrary& library = soundLibrary();
    StreamSoundHandle stream;
    library.attachStream(stream, handle);
    if (stream.sound)
        library.setTrackVolume(*stream.sound, mask, volume, frames);
    library.detachStream(stream);
}

// 0x00297140
MusicMachine3* MusicMachine2::playByName(const sead::SafeString& name) {
    SoundSystem* sys = SoundSystem::sInstance;
    const uint32_t id = sys->itemId(name);
    if (id != 0xFFFFFFFFu)
        if (MusicMachine3* m = findPlaying(id))
            return m;
    const uint32_t again = sys->itemId(name);
    if (again != 0xFFFFFFFFu)
        if (MusicMachine3* m = findPlayingOrNext(again))
            return m;
    sead::OffsetList& free = lists[4];
    if (free.count == 0 || !free.startEnd.next)
        return nullptr;
    MusicMachine3* m = machineOf(free.startEnd.next);
    if (lists[1].count != 0 || (lists[0].count != 0 && lists[3].count != 0))
        m->playNext(name, 0);
    else if (!m->startByName(part64, name, 0))
        return m;
    free.erase(&m->node);
    lists[1].pushBack(&m->node);
    return m;
}

// 0x00540568
MusicMachine3* MusicMachine2::findPlaying(uint32_t id) {
    sead::OffsetList& list = lists[2];
    if (list.count == 0)
        return nullptr;
    for (sead::ListNode* n = list.startEnd.next; n != &list.startEnd; n = n->next)
        if (machineOf(n)->plays(id))
            return machineOf(n);
    return nullptr;
}

// 0x005405D4
MusicMachine3* MusicMachine2::findPlayingOrNext(uint32_t id) {
    sead::OffsetList& list = lists[1];
    if (list.count == 0)
        return nullptr;
    for (sead::ListNode* n = list.startEnd.next; n != &list.startEnd; n = n->next) {
        MusicMachine3* m = machineOf(n);
        if (m->plays(id) || (m->m40 != -1 && uint32_t(m->m40) == id))
            return m;
    }
    return nullptr;
}

// 0x0054030C
bool MusicMachine2::anyUnheld() {
    if (lists[0].count == 0)
        return false;
    for (sead::ListNode* n = lists[0].startEnd.next; n != &lists[0].startEnd; n = n->next)
        if (machineOf(n)->m64[6] == 0)   // +0x6A
            return true;
    return false;
}

// 0x0029740C. With fewer than two nodes the original sets a ramp through null.
void MusicMachine2::raiseNode() {
    const uint32_t frames = anyUnheld() ? 30 : 0;
    if (uint32_t(nodes.ptrNum) <= 1)
        originalFaults(0x0010C7F8, "no second node");
    nodes.at(1)->set(1.0f, frames);
}

// 0x005883F8
bool SoundSystem::lacksItem(const sead::SafeString& name) {
    name.assureTermination();
    if (!part24)
        originalFaults(0x0058841C, "no archive player");
    Part10CAAC* data = part24->part140;
    if (!data)
        originalFaults(0x0057F264, "no sound data manager");
    SoundLibrary& library = soundLibrary();
    if (!library.hasArchive(*data))   // 0x0057F260
        originalFaults(0x0056D3E4, "no open sound archive");
    return library.itemId(*data, name.cstr()) == 0xFFFFFFFFu;   // 0x0056D3E4
}

// 0x00588154
const char* SoundSystem::itemLabel(uint32_t id) {
    if (!part24)
        originalFaults(0x00588160, "no archive player");
    Part10CAAC* data = part24->part140;
    if (!data)
        originalFaults(0x0057F264, "no sound data manager");
    SoundLibrary& library = soundLibrary();
    if (!library.hasArchive(*data))   // 0x0057F260
        originalFaults(0x0056CAD4, "no open sound archive");
    return library.itemLabel(*data, id);   // 0x0056CAD4
}

// 0x004EBB28
void SoundSystem::playMusicRow(const sead::SafeString& name, uint32_t word) {
    (void)word;
    notPorted(0x00294404);   // the second machine's play of `name` with (word, 1, 1)
    machine1->playByName(name);
}

// 0x004EC4FC. The first machine's playByName after the second machine's play is empty and left out by the compiler.
void SoundSystem::playRoomMusic(int32_t arg, int32_t r2) {
    sead::FixedSafeString<64> name;   // 0x00689024
    (void)arg;
    (void)r2;
    notPorted(0x0053900C);   // the room's music into `name` (with r2); when it names one, 0x00294404 with (arg, 1, 1)
}

// 0x004EB4A4
void SoundSystem::stopMusicNow() {
    if (m78[3] == 0) {   // +0x7B
        m78[7] = 1;      // +0x7F
        return;
    }
    stopMusic(0);   // 0x002972A0
}

// 0x004EA120
MusicMachine3* SoundSystem::playMusic(const sead::SafeString& name) {
    if (!machine2)
        originalFaults(itemId(name) != 0xFFFFFFFFu ? 0x00540574 : 0x002971A4, "no second music machine");
    return machine2->playByName(name);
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
    const sead::SafeString name(gameTables().soundNames[arg]);
    Ring106FC4::stopByName(system(0x00321770).ring40, name, 0);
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
    system(0x004EBB38).playMusicRow(sead::SafeString(name.cstr()), uint32_t(gameTables().soundRows[arg].m08));
}

// 0x00321634
void Commands107D38::command00321634(int32_t arg) {
    system(0x004EC518).playRoomMusic(arg < 0 ? 0 : arg, 1);
}

// 0x00321560
void Commands107D38::command00321560(int32_t) { system(0x004EB4A4).stopMusicNow(); }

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
    system(0x004EA120).playMusic(sead::SafeString(gameTables().soundName00711FB0));
}

// 0x00321678
void Commands107D38::command00321678(int32_t) { system(0x00321684).m78[8] = 0; }   // +0x80

// 0x00321660
void Commands107D38::command00321660(int32_t) { system(0x0032166C).m78[8] = 1; }

}  // namespace sound
}  // namespace albw
