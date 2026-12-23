// The sound commands the event scripts run (docs/sound.md, "The sound commands"), decompiled by hand: the dispatcher,
// the seventeen commands and the helpers they reach, each up to the first function not ported yet, where the program
// stops naming it.
#include <cstring>

#include "crt/arm_float.h"
#include "game/app/engine_singleton.h"
#include "game/common/bit_flags.h"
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

// A third machine from its node (its first member).
MusicMachine3* machineOf(sead::ListNode* node) { return reinterpret_cast<MusicMachine3*>(node); }

// The start info 0x00258F5C and 0x00258CF4 fill for `frames` above 0, the same members with the same values.
SoundStartInfo musicStartInfo(int32_t frames) {
    SoundStartInfo info;
    info.m00 = 1;
    info.m04 = 2;
    info.m08 = frames;
    info.m20 = -1;
    info.m24 = -1;
    info.m28 = -1;
    info.m2C = -1;
    info.m3D = 0xFF;
    return info;
}

// The archive's item of that name (0x00587FCC on the sound system at 0x00711F50).
uint32_t itemIdOf(const char* name) {
    if (!SoundSystem::sInstance)
        originalFaults(0x00587FE8, "no sound system");
    return SoundSystem::sInstance->itemId(sead::SafeString(name));
}

// The room kinds 0x00257528 asks for: 2 to 5, 0x16 and 0x17, of the object at 0x00709DF8 (false with none).
bool roomKindIn2To5Or16To17() {
    const Object00709DF8* o = Object00709DF8::sInstance;
    if (!o)
        return false;
    return uint32_t(o->room.kind - 2) <= 3 || uint32_t(o->room.kind - 0x16) <= 1;
}

// A row of 0x007120E4 put in a 64-character string as 0x004994B0 does: it formats with the row's name as the format,
// and none of the names holds a '%' (checked in the player's code.bin), so the name is copied, cut to 63 characters.
void rowName(sead::FixedSafeString<64>& out, uint32_t row) {
    out.copy(sead::SafeString(gameTables().soundRows[row].name));
}

// Row 0's name is the room's music (0x00539000 on the instance), and the command ends when there is none; the other
// rows' names as rowName gives them.
bool roomOrRowName(sead::FixedSafeString<64>& out, int32_t row) {
    if (row != 0) {
        rowName(out, uint32_t(row));
        return true;
    }
    sead::BufferedSafeString buffered(out);
    return system(0x00539000).roomMusic(buffered);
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
bool MusicMachine2::stopMachines(uint32_t mask, int32_t which, int32_t frames, int32_t keepHeld) {
    const bool any = which == -1;
    const bool all = (mask & 0x10000) != 0;
    bool stopped = false;
    bool battle = false;   // a battle room's music (+0x38's bit 4) among those stopped
    const auto picked = [&](MusicMachine3* m) {
        if (!any && !m->plays(uint32_t(which)))
            return false;
        if (!all && (m->m38 & mask) == 0)
            return false;
        return m->m64[6] == 0 || keepHeld == 0;   // +0x6A: a held one is kept when `keepHeld`
    };
    if (lists[0].count != 0) {
        for (sead::ListNode* n = lists[0].startEnd.next; n != &lists[0].startEnd;) {
            MusicMachine3* m = machineOf(n);
            n = n->next;
            if (!picked(m))
                continue;
            if ((m->m38 & 4) != 0)
                battle = true;
            m->stop(frames);
            lists[0].erase(&m->node);
            if (frames != 0) {
                lists[3].pushBack(&m->node);
            } else {
                m->reset();
                lists[4].pushBack(&m->node);
            }
            stopped = true;
        }
    }
    for (uint32_t i = 1; i < 3; ++i) {
        if (lists[i].count == 0)
            continue;
        for (sead::ListNode* n = lists[i].startEnd.next; n != &lists[i].startEnd;) {
            MusicMachine3* m = machineOf(n);
            n = n->next;
            if (!m->waiting() || !picked(m))
                continue;
            if ((m->m38 & 4) != 0)
                battle = true;
            m->stop(0);
            m->reset();
            lists[i].erase(&m->node);
            lists[4].pushBack(&m->node);
            stopped = true;
        }
    }
    if (battle && (mask & 4) == 0) {
        freeKinds(8);
        m1A8 = 0;
        m128 &= ~0x60u;
    }
    return stopped;
}

// 0x00295E40
void MusicMachine2::freeKinds(uint32_t mask) {
    for (uint32_t i = 1; i < 3; ++i) {
        if (lists[i].count == 0)
            continue;
        for (sead::ListNode* n = lists[i].startEnd.next; n != &lists[i].startEnd;) {
            MusicMachine3* m = machineOf(n);
            n = n->next;
            if ((m->m38 & mask) == 0)
                continue;
            m->stop(0);
            m->reset();
            lists[i].erase(&m->node);
            lists[4].pushBack(&m->node);
        }
    }
}

// 0x00537D70
bool MusicMachine3::waiting() const {
    if (!handle.attached() && m40 == -1)
        return false;
    return m64[0] == 0 && int32_t(m44[0]) > 0;
}

// 0x0025BC5C
void Ring106FC4::setUp() {
    if (!SoundSystem::sInstance)
        originalFaults(0x00407880, "no sound system");
    SoundSystem::sInstance->setUpActor(*this);   // 0x00407880
    m7C = int32_t(SoundSystem::sInstance->itemId(sead::SafeString(gameTables().ringSoundName)));   // 0x00587FCC
}

// 0x0025BDA4
Entry109A64* Ring106FC4::startByName(Ring106FC4* ring, const sead::SafeString& name) {
    const uint32_t id = SoundSystem::sInstance->itemId(name);
    return id == 0xFFFFFFFFu ? nullptr : start(ring, id);
}

// 0x0025BE98
Entry109A64* Ring106FC4::start(Ring106FC4* ring, uint32_t id) {
    if (!ring)
        originalFaults(0x0025B97C, "no ring");
    if (!ring->mayStart(id))
        return nullptr;
    SoundSystem* system = SoundSystem::sInstance;
    Entry109A64* e = system->takeEntry();
    if (!e)
        return nullptr;
    while (e->node00.next != nullptr || e->node00.prev != nullptr) {   // still in a ring's list
        system->giveBackEntry(e);
        e = system->takeEntry();
        if (!e)
            return nullptr;
    }
    if (!e->begin(ring, id)) {   // 0x001E035C
        system->giveBackEntry(e);
        return nullptr;
    }
    ring->list58.pushBack(&e->node00);
    return e;
}

// 0x0025B970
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
        if (system->poolHasSound(id))
            return false;
    } else if ((param & 1) && id != 0xFFFFFFFFu && list58.count != 0) {
        for (sead::ListNode* n = list58.startEnd.next; n != &list58.startEnd; n = n->next)
            if (entryOf(n)->isSound(id))
                return false;
    }
    if (param & 8)
        system->stopPoolSound(id, 0);   // 0x002DF174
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
        Entry109A64* e = entryOf(n);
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
bool Entry109A64::active() const {
    if (m109 != 0)
        return true;
    if (!handle)
        originalFaults(0x0057D86C, "an entry with no handle");
    return handle->attached();
}

// 0x0052EF04
bool Entry109A64::isSound(uint32_t id) const {
    if (!active())
        return false;
    uint32_t own = uint32_t(mE0);
    if (handle->attached())
        own = soundLibrary().soundId(*handle->sound);
    return own == id || uint32_t(mE4) == id;
}

// 0x0054722C
bool Pool107AF8::anyIsSound(uint32_t id) {
    if (list24.count == 0)
        return false;
    for (sead::ListNode* n = list24.startEnd.next; n != &list24.startEnd; n = n->next)
        if (Entry109A64::entryOf(n)->isSound(id))
            return true;
    return false;
}

// 0x00110DB8, falling into 0x00110DDC.
void Entry109A64::stop(int32_t frames) {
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
        const SoundStartInfo info = musicStartInfo(frames);
        m44[1] = uint32_t(frames);   // +0x48
        startResult = library.prepareSound(actor, handle, id, &info);
    } else {
        startResult = library.prepareSound(actor, handle, id, nullptr);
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

// 0x0029733C. With fewer than two nodes the original sets a ramp through null.
void MusicMachine2::lowerNode() {
    if (!anyUnheld())
        return;
    for (sead::ListNode* n = lists[0].startEnd.next; n != &lists[0].startEnd; n = n->next)
        if (machineOf(n)->m64[8] != 0)   // +0x6C
            return;
    if (uint32_t(nodes.ptrNum) <= 1)
        originalFaults(0x0010C7F8, "no second node");
    nodes.at(1)->set(0.4f, 15);
}

// 0x004EC690
void SoundSystem::talkStarted(SoundSystem* s, int32_t always, uint16_t kind) {
    if (!s)
        originalFaults(0x004EC69C, "no sound system");
    if (!s->machine2)
        originalFaults(0x0054030C, "no second music machine");
    s->machine2->lowerNode();
    s->m76 = kind;
    if (s->m74 != 0 && (s->m74 == 1 || always != 0))
        Ring106FC4::startByName(s->ring40, sead::SafeString(s->m78[4] ? "SE_S_TALK_START" : "SE_S_TALK_START_S"));   // 0x0025BDA4
    s->m78[4] = 0;
}

// 0x004EC8E8
void SoundSystem::talkEnded(SoundSystem* s) {
    if (!s)
        originalFaults(0x004EC8F0, "no sound system");
    if (!s->machine2)
        originalFaults(0x0054030C, "no second music machine");
    s->machine2->raiseNode();   // 0x0029740C
    if (s->m76 != 0) {
        if (!s->pool3C)
            originalFaults(0x005471B4, "no pool of sounds");
        if (!s->pool3C->anyLabelHas(sead::SafeString("SE_S_TALK_DECIDE")))   // 0x005471B4
            Ring106FC4::startByName(s->ring40, sead::SafeString("SE_S_TALK_END"));
    }
    s->m74 = 0xFFFF;
    s->m78[8] = 0;
    s->m76 = 0xFFFF;
}

// 0x0025B8E0, which runs on into 0x0025B8E8
void SoundSystem::startTalk(SoundSystem* s, const sead::SafeString& name) {
    if (!s)
        originalFaults(0x0025B8E0, "no sound system");
    if (!s->ring40)
        originalFaults(0x0025B8E8, "no ring");
    if (s->ring40->m86)
        Ring106FC4::startByName(s->ring40, name);
}

// 0x00581314
void SoundSystem::heartFills(SoundSystem* s) {
    if (!s)
        originalFaults(0x0025B8FC, "no sound system");
    if (!s->ring40)
        originalFaults(0x0025B90C, "no ring");
    if ((s->ring40->m68[2] & 3) == 0)
        Ring106FC4::startByName(s->ring40, sead::SafeString("SE_S_HEART_RECOVER"));   // 0x0025BDA4
    s->ring40->m68[0] = 30;
    ++s->ring40->m68[2];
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
    if (!machine2)
        originalFaults(0x00294410, "no second music machine");
    machine2->play(name, int32_t(word), 1, 1);
    if (machine1)   // 0x00259384 does nothing, and does not read the machine
        machine1->playByName(name);
}

// 0x004EC4FC. The first machine's playByName after the second machine's play is empty and left out by the compiler.
void SoundSystem::playRoomMusic(int32_t arg, int32_t r2) {
    sead::FixedSafeString<64> name;   // 0x00689024
    sead::BufferedSafeString buffered(name);
    if (!MusicMachine1::roomMusic(buffered, r2))
        return;
    if (!machine2)
        originalFaults(0x00294410, "no second music machine");
    machine2->play(sead::SafeString(name.cstr()), arg, 1, 1);
}

// 0x00259CBC
void SoundSystem::setMusic1Bit(int32_t bit) {
    if (!machine1) {
        if (bit == -1)
            originalFaults(0x00259CF0, "no first music machine");
        if (uint32_t(bit) < 0x40)
            originalFaults(bit < 0x20 ? 0x00259D14 : 0x00259D08, "no first music machine");
        return;
    }
    machine1->setBit(bit);
}

// 0x00540368
bool SoundSystem::anyMusicKind(uint32_t mask) {
    if (!machine2)
        originalFaults(0x00540370, "no second music machine");
    return machine2->anyKind(mask);
}

// 0x00259CC4 (set_flag_of_96, over the three words at +0x58).
void MusicMachine1::setBit(int32_t bit) {
    uint8_t view[0x64];
    std::memcpy(view + 0x58, m58, sizeof m58);
    set_flag_of_96(view, bit);
    std::memcpy(m58, view + 0x58, sizeof m58);
}

// 0x00294404
MusicMachine3* MusicMachine2::play(const sead::SafeString& name, int32_t frames, int32_t mark68, int32_t mark69) {
    if (m1A4 == 0)
        return nullptr;
    if ((frames | mark68 | mark69) != 0) {
        MusicMachine3* m = playByName(name);
        if (!m)
            return nullptr;
        if (mark68 != 0 && m->m64[0] == 0)
            m->m64[4] = 1;   // +0x68
        if (mark69 != 0 && m->m64[0] == 0)
            m->m64[5] = 1;   // +0x69
        m->startOrWait(frames);
        return m;
    }
    const uint32_t id = itemIdOf(name.cstr());
    if (id == 0xFFFFFFFFu || m1A4 == 0)
        return nullptr;
    return playId(id, 0);
}

// 0x00293DC0
MusicMachine3* MusicMachine2::playId(uint32_t id, int32_t hold) {
    if (hold == 0) {
        if (anyUnheldPlays(id))
            return nullptr;
    } else if (anyHeldPlays(id)) {
        stopPlaying(id, 10, 1);
    }
    sead::OffsetList* from = &lists[2];
    MusicMachine3* m = findPlaying(id);
    if (!m) {
        from = &lists[1];
        m = findPlayingOrNext(id);
    }
    if (!m) {
        from = &lists[4];
        if (from->count == 0 || !from->startEnd.next)
            return nullptr;
        m = machineOf(from->startEnd.next);
    }
    from->erase(&m->node);
    if (hold != 0)
        m->m64[6] = 1;   // +0x6A
    if (m->startNow(part64, id) == 0) {
        m->reset();
        lists[4].pushBack(&m->node);
        return nullptr;
    }
    lists[0].pushBack(&m->node);
    const Object0070FB60* link = Object0070FB60::sInstance;
    if (link && link->part28Not1())
        m->setSoundE4(0.25f);
    return m;
}

// 0x00295D34. Each machine's next is read before the machine is looked at.
void MusicMachine2::stopPlaying(uint32_t id, int32_t frames, int32_t heldOnly) {
    const bool any = id == 0xFFFFFFFFu;
    if (lists[0].count == 0)
        return;
    for (sead::ListNode* n = lists[0].startEnd.next; n != &lists[0].startEnd;) {
        sead::ListNode* next = n->next;
        MusicMachine3* m = machineOf(n);
        n = next;
        if (!any && !m->plays(id))
            continue;
        if (m->m64[6] == 0 && heldOnly != 0)
            continue;
        m->stop(frames);
        lists[0].erase(&m->node);
        if (frames != 0) {
            lists[3].pushBack(&m->node);
        } else {
            m->reset();
            lists[4].pushBack(&m->node);
        }
    }
}

// 0x00540288
bool MusicMachine2::anyUnheldPlays(uint32_t id) {
    if (lists[0].count == 0)
        return false;
    for (sead::ListNode* n = lists[0].startEnd.next; n != &lists[0].startEnd; n = n->next)
        if (machineOf(n)->m64[6] == 0 && machineOf(n)->plays(id))
            return true;
    return false;
}

// 0x00540488
bool MusicMachine2::anyHeldPlays(uint32_t id) {
    if (lists[0].count == 0)
        return false;
    for (sead::ListNode* n = lists[0].startEnd.next; n != &lists[0].startEnd; n = n->next)
        if (machineOf(n)->m64[6] != 0 && machineOf(n)->plays(id))
            return true;
    return false;
}

// 0x00540370
bool MusicMachine2::anyKind(uint32_t mask) {
    if (lists[0].count == 0)
        return false;
    for (sead::ListNode* n = lists[0].startEnd.next; n != &lists[0].startEnd; n = n->next)
        if ((machineOf(n)->m38 & mask) != 0)
            return true;
    return false;
}

// 0x00293CF0
void MusicMachine2::raiseThirdNode(uint32_t frames) {
    if (uint32_t(nodes.ptrNum) <= 2)
        originalFaults(0x0010C7F8, "no third node");
    nodes.at(2)->set(1.0f, frames);
}

// 0x00293DA0. 0.4 is the float 0x3ECCCCCD.
void MusicMachine2::lowerThirdNode(uint32_t frames) {
    if (uint32_t(nodes.ptrNum) <= 2)
        originalFaults(0x0010C7F8, "no third node");
    nodes.at(2)->set(0.4f, frames);
}

// 0x00258520
void MusicMachine3::startOrWait(int32_t frames) {
    if (m64[0] != 0)
        return;
    if (m64[4] != 0 || m64[5] != 0) {   // +0x68, +0x69
        m44[0] = uint32_t(frames > 0 ? frames : 1);
        return;
    }
    if (frames > 0) {
        m44[0] = uint32_t(frames);
        return;
    }
    if (!handle.attached())
        return;
    SoundLibrary& library = soundLibrary();
    library.startPrepared(*handle.sound);   // 0x0040D80C
    chooseState(library.soundId(*handle.sound));
}

// 0x00258CF4
int8_t MusicMachine3::startNow(Part10C428& actor, uint32_t id) {
    if (id == 0xFFFFFFFFu)
        return 0;
    SoundLibrary& library = soundLibrary();
    m40 = -1;
    m44[0] = 0;   // +0x44
    if (m64[0] != 0) {
        if (handle.attached())
            return 0;
        m64[0] = 0;
    }
    if (handle.attached() && library.soundId(*handle.sound) == id) {
        library.startPrepared(*handle.sound);   // 0x0040D80C
        chooseState(library.soundId(*handle.sound));
        return int8_t(m64[0]);
    }
    if (int32_t(m44[1]) > 0) {   // +0x48
        const SoundStartInfo info = musicStartInfo(int32_t(m44[1]));
        startResult = library.startSound(actor, handle, id, &info);
    } else {
        startResult = library.startSound(actor, handle, id, nullptr);
    }
    if (startResult == 0) {
        classify(id);
        chooseState(id);
    }
    return int8_t(m64[0]);
}

// 0x00257528 (docs/sound.md, "The music's states"). The names are those of the table at 0x00711EB0 (by index) and the
// one in this function's code (GameTables::musicName00257918).
void MusicMachine3::chooseState(uint32_t id) {
    SoundLibrary& library = soundLibrary();
    m64[0] = startResult == 0 ? 1 : 0;
    m44[0] = 0;   // +0x44
    m40 = -1;
    m44[1] = 0;   // +0x48
    m44[3] = 0;   // +0x50
    m44[4] = 0;   // +0x54
    m44[5] = 0;   // +0x58
    m44[6] = 0;   // +0x5C
    StreamSoundHandle stream;
    library.attachStream(stream, handle);   // 0x00409BC8
    bool read = false;
    if (stream.sound) {
        StreamInfo info;
        read = library.readStreamInfo(stream, info);   // 0x0056A1A4
        if (read) {
            m64[7] = uint8_t(info.loop);   // +0x6B
            m62 = uint16_t(info.m04);
            if (info.loop != 0) {
                const uint32_t near = info.m0C - 10u * m62;
                m44[3] = info.m08 > near ? info.m08 : near;   // +0x50
            }
        }
    }
    if (m64[6] == 0) {   // +0x6A
        SoundSystem* sys = SoundSystem::sInstance;
        const EngineSingleton* engine = EngineSingleton::sInstance;
        if (!engine)
            originalFaults(0x002575F4, "no engine singleton");
        const auto& names = gameTables().musicNames;
        const auto is = [&](const char* name) { return itemIdOf(name) == id; };
        if (engine->m25 == 3) {
            state.changeState(3);
            m64[8] = 1;   // +0x6C
        } else if (object00709DF8Is8Or26()) {
            if (read) {
                state.changeState(2);
                m64[8] = 1;
                if (is(gameTables().musicName00257918)) {
                    if (!sys)
                        originalFaults(0x00259CBC, "no sound system");
                    sys->setMusic1Bit(8);
                }
            }
        } else if (is(names[6])) {
            state.changeState(5);
        } else if (is(names[10])) {
            state.changeState(6);
        } else if (is(names[3])) {
            state.changeState(7);
        } else if (is(names[11])) {
            state.changeState(8);
        } else if (is(names[12])) {
            if (!sys)
                originalFaults(0x00259CBC, "no sound system");
            sys->setMusic1Bit(0x10);
        } else if (is(names[13])) {
            if (roomKindIn2To5Or16To17() && (m38 & 0x100) == 0)
                owner->lowerThirdNode(0);
            state.changeState(4);
        } else if ((m38 & 0x40) != 0) {
            state.changeState(1);
            owner->raiseThirdNode(0);
        } else if (is(names[7])) {
            state.changeState(9);
        } else if (is(names[8])) {
            state.changeState(10);
        } else if (is(names[1])) {
            if (Object0070B728::sInstance)
                Object0070B728::sInstance->setFlag(0xA6, true);
        } else if (roomKindIn2To5Or16To17()) {
            if ((m38 & 3) != 0 && (m38 & 0x100) == 0)
                owner->lowerThirdNode(0);
            else
                owner->raiseThirdNode(0);
        }
        if (!sys)
            originalFaults(0x00540368, "no sound system");
        if (m64[6] == 0 && sys->anyMusicKind(0xC) && m64[1] == 0) {
            if (handle.sound)
                library.pauseSound(*handle.sound, true, 0);   // 0x0048BCBC, 0x0040DA3C
            m64[1] = 1;   // +0x65
        }
    }
    library.detachStream(stream);   // 0x00409B8C
}

// 0x00258ED4
void MusicMachine3::setSoundE4(float value) {
    if (m64[6] != 0)
        return;
    SoundLibrary& library = soundLibrary();
    if (handle.sound)
        library.soundCommand0B(*handle.sound, 0);   // 0x0040D864
    if (handle.sound)
        library.setSoundE4(*handle.sound, value);   // 0x0040D8C0
}

// 0x00258CA8
void MusicMachine3::stop(int32_t frames) {
    stopHandle(handle, frames);
    m40 = -1;
    m64[0] = 0;
}

// 0x00258998 (DemoFrameCheck's enter): with a demo (0x0070A210) or the engine's +0x25 at 3, the sound system's +0x68
// kept at +0x54 and +0x5C cleared; otherwise back to state 0.
void MusicMachine3::enter00258998() {
    if (!Demo::sInstance) {
        if (!EngineSingleton::sInstance)
            originalFaults(0x002589B0, "no engine singleton");
        if (EngineSingleton::sInstance->m25 != 3) {
            state.changeState(0);
            return;
        }
    }
    if (!SoundSystem::sInstance)
        originalFaults(0x002589C8, "no sound system");
    m44[4] = SoundSystem::sInstance->m5C[3];   // +0x54 = the system's +0x68
    m44[6] = 0;                                // +0x5C
}

// 0x00258830 (StaffCredit's enter): the same code.
void MusicMachine3::enter00258830() {
    if (!Demo::sInstance) {
        if (!EngineSingleton::sInstance)
            originalFaults(0x00258848, "no engine singleton");
        if (EngineSingleton::sInstance->m25 != 3) {
            state.changeState(0);
            return;
        }
    }
    if (!SoundSystem::sInstance)
        originalFaults(0x00258860, "no sound system");
    m44[4] = SoundSystem::sInstance->m5C[3];
    m44[6] = 0;
}

// 0x00257E5C (Race's enter): with the object at 0x0070D858, when its fraction's bits compare at or above 0.75's
// (0x3F400000, as signed words), +0x60 is 3 and +0x3C counts one more.
void MusicMachine3::enter00257E5C() {
    const Object0070D858* race = Object0070D858::sInstance;
    if (!race)
        return;
    if (int32_t(albw_f32_bits(race->fraction())) < 0x3F400000)
        return;
    m60 = 3;
    m3C += 1;
}

// 0x0025825C (KinSta's enter): with the object at 0x0070B728 and its +0x44 not 0, +0x60 is 2 and +0x6C set.
void MusicMachine3::enter0025825C() {
    const Object0070B728* o = Object0070B728::sInstance;
    if (!o || !o->m44)
        return;
    m60 = 2;
    m64[8] = 1;
}

// 0x00258778 (EventZora's enter): the same code.
void MusicMachine3::enter00258778() {
    const Object0070B728* o = Object0070B728::sInstance;
    if (!o || !o->m44)
        return;
    m60 = 2;
    m64[8] = 1;
}

// 0x00258B2C (BossMediumGanon2nd's enter): the second machine plays the ninth name of 0x00711EB0 (through 0x00297138,
// the same code as 0x004EA120).
void MusicMachine3::enter00258B2C() {
    if (!SoundSystem::sInstance)
        originalFaults(0x00297138, "no sound system");
    SoundSystem::sInstance->playMusic(sead::SafeString(gameTables().musicNames[8]));
}

// 0x00258C68 (BossMediumGanon2ndEvent's enter): the same with the tenth name.
void MusicMachine3::enter00258C68() {
    if (!SoundSystem::sInstance)
        originalFaults(0x00297138, "no sound system");
    SoundSystem::sInstance->playMusic(sead::SafeString(gameTables().musicNames[9]));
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
    if (!roomOrRowName(name, arg))
        return;
    const sead::SafeString music(name.cstr());
    if (system(0x00540A70).musicPlays(music))
        return;
    const SoundCommandRow& row = gameTables().soundRows[arg];
    if (system(0x00540980).musicBusy() && row.m04 >= 0)
        system(0x00297298).stopMusic(row.m04);
    system(0x00259364).playMusicFor(music, row.m08);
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
    if (!roomOrRowName(name, arg))
        return;
    system(0x00297138).playMusic(sead::SafeString(name.cstr()));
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
    if (!roomOrRowName(name, arg))
        return;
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
    if (!roomOrRowName(name, arg))
        return;
    system(0x00296784).markPlaying(sead::SafeString(name.cstr()));
}

// 0x00321650
void Commands107D38::command00321650(int32_t) { system(0x00296A38).markMachines(); }

// 0x003213FC
void Commands107D38::command003213FC(int32_t arg) { system(0x002973C4).runMusicCall(arg); }

// 0x003214AC
void Commands107D38::command003214AC(int32_t arg) {
    if (arg != 0)
        return;
    system(0x002944C4).playMusicHeld(sead::SafeString(gameTables().soundName00711FB0));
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
