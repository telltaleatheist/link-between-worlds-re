// The first music machine's dungeon handlers and the calls they make (docs/sound.md, "The first machine's dungeon
// handlers").
#include "crt/arm_float.h"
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

// A third machine from its node (its first member).
const MusicMachine3* machineOf(const sead::ListNode* node) { return reinterpret_cast<const MusicMachine3*>(node); }

const Room& room(uint32_t at) {
    if (!Object00709DF8::sInstance)
        originalFaults(at, "no object at 0x00709DF8");
    return Object00709DF8::sInstance->room;
}

sead::SafeString fieldName(uint32_t index) { return sead::SafeString(gameTables().roomFieldNames[index]); }
sead::SafeString text(uint32_t index) { return sead::SafeString(gameTables().machine1Texts[index]); }

// The record's volume as DungeonHera and DungeonCastle set it: 0.5 + `step` per +0x4C (the product rounded first,
// as vmla does), held to 0.5 to 1.0; the music's volume is then 1.0 less 0.7 of it (vmls).
float recordVolume(MusicMachine1& m, float step, float& music) {
    const float product = float(m.m44[2]) * step;
    float v = 0.5f + product;
    if (0.5f > v)
        v = 0.5f;
    else if (v > 1.0f)
        v = 1.0f;
    m.part78.setVolume(v, 0);
    const float drop = v * albw_f32_from_bits(0x3F333333u);   // 0.7
    music = 1.0f - drop;
    return v;
}

// The volumes both dungeon handlers end on, with +0xDA: with +0xD9 the three given, else the two by the room and 0.
void endVolumes(MusicMachine1& m, SoundSystem& sys, float a, float b, float c) {
    if (m.mD9 != 0) {
        sys.setPoolRamp5C(a, 60);
        sys.setPart34Ramp(b, 60);
        sys.setPoolRamp74(c, 60);
    } else {
        sys.setPoolRamp5C(m.volume005380E0(), 60);
        sys.setPart34Ramp(m.volume005381B4(), 60);
        sys.setPoolRamp74(0.0f, 60);
    }
}

// The kinds of room both volumes treat alike: 9 to 21, 24 to 26, 4, 5, 22 and 23 (by unsigned compares).
bool kindIsDungeon(int32_t kind) {
    return uint32_t(kind - 9) <= 12 || uint32_t(kind - 0x18) <= 2 || uint32_t(kind - 4) <= 1 ||
           uint32_t(kind - 0x16) <= 1;
}

// The states both volumes treat alike: 2, 7, 8, 9, 10, 23 and 33 give `a`, 22 gives `b`, any other keeps `v`.
float byState(uint32_t state, float v, float a, float b) {
    switch (state) {
    case 2: case 7: case 8: case 9: case 10: case 0x17: case 0x21:
        return a;
    case 0x16:
        return b;
    default:
        return v;
    }
}

// DungeonEast's and DungeonWind's code, with the text of each.
void eastOrWind(MusicMachine1& m, uint32_t textIndex) {
    if (m.mD9 != 0)
        SoundSystem::startRecordNamed(SoundSystem::sInstance, text(textIndex), &m.part78);
    if (m.mDA == 0)
        return;
    SoundSystem* sys = &system(0x00294F4C);
    if (m.mD9 != 0) {
        sys->setMusic2Ramp3(albw_f32_from_bits(0x3F19999Au), 60);   // 0.6
        sys->setPoolRamp5C(0.0f, 60);
        sys->setPart34Ramp(0.0f, 60);
    } else {
        sys->setMusic2Ramp3(1.0f, 60);
        sys->setPoolRamp5C(m.volume005380E0(), 60);
        sys->setPart34Ramp(m.volume005381B4(), 60);
    }
}

}  // namespace

// 0x005380E0. The values are -0.1 and -0.05 (0xBDCCCCCD, 0xBD4CCCCD).
float MusicMachine1::volume005380E0() const {
    const float a = albw_f32_from_bits(0xBDCCCCCDu), b = albw_f32_from_bits(0xBD4CCCCDu);
    const int32_t kind = room(0x005380F4).kind;
    float v = 1.0f;
    if (kind == 0x15)
        v = b;
    else if (kindIsDungeon(kind))
        v = a;
    else if (uint32_t(kind - 2) <= 3)
        v = b;
    return byState(m3C, v, a, b);
}

// 0x005381B4. The values are 0.4, 0.04 and 0.2 (0x3ECCCCCD, 0x3D23D70A, 0x3E4CCCCD).
float MusicMachine1::volume005381B4() const {
    const float a = albw_f32_from_bits(0x3ECCCCCDu), b = albw_f32_from_bits(0x3D23D70Au);
    const int32_t kind = room(0x005381C8).kind;
    float v = 0.0f;
    if (kind == 0x15)
        v = albw_f32_from_bits(0x3E4CCCCDu);
    else if (kindIsDungeon(kind))
        v = a;
    else if (uint32_t(kind - 2) <= 3)
        v = b;
    return byState(m3C, v, a, b);
}

// 0x00539024. Kinds 0 to 21 by its jump table; 22 and up (and below -1, read unsigned) as kind 0. The names are put
// as 0x004994B0 puts them: each is the format.
bool MusicMachine1::dungeonName(sead::BufferedSafeString* out) {
    if (!out)
        return false;
    const int32_t kind = room(0x00539038).kind;
    if (kind == -1)
        return false;
    const char* name;
    switch (uint32_t(kind)) {
    case 1: case 13: case 14: case 15: case 16: case 17: case 19: case 20:
        name = gameTables().roomFieldNames[17];
        break;
    case 9:
        name = gameTables().machine1Texts[4];
        break;
    case 12:
        name = gameTables().machine1Texts[5];
        break;
    case 21: {
        const Object0070B728* save = Object0070B728::sInstance;
        name = gameTables().roomFieldNames[save && save->flag(0x2D2) ? 19 : 18];
        break;
    }
    default:
        name = gameTables().roomFieldNames[15];
        break;
    }
    out->format(name);
    return true;
}

// 0x00259D28 (DungeonEast)
void MusicMachine1::execute00259D28() { eastOrWind(*this, 0); }

// 0x0025A258 (DungeonWind)
void MusicMachine1::execute0025A258() { eastOrWind(*this, 1); }

// 0x00259E44 (DungeonHera). The record's step is 0.05 (0x3D4CCCCD).
void MusicMachine1::execute00259E44() {
    float music = 1.0f;
    if (mD9 != 0) {
        if (!system(0x00540A70).musicPlays(fieldName(15))) {
            SoundSystem::startRecordNamed(SoundSystem::sInstance, text(3), &part78);
            if (part78.started())
                recordVolume(*this, albw_f32_from_bits(0x3D4CCCCDu), music);
        }
    }
    if (m44[2] != m44[3] || mDA != 0) {
        SoundSystem* sys = &system(0x00540980);
        if (mD9 != 0) {
            if (sys->musicBusy() && !sys->anyMusicKind(0x10))
                sys->setMusic2Ramp3(music, 60);
        } else if (sys->musicBusy()) {
            sys->setMusic2Ramp3(1.0f, 60);
        }
    }
    const Object0070B728* save = Object0070B728::sInstance;
    if (save && !save->flag(0x172)) {
        const Object0070C8E0* map = Object0070C8E0::sInstance;
        if (!map)
            originalFaults(0x005822EC, "no object at 0x0070C8E0");
        if (map->flagOf(0x17, 1)) {
            if (mDA == 0)
                return;
            SoundSystem* sys = &system(0x00540A70);
            sead::FixedSafeString<64> name;
            sead::BufferedSafeString buffered(name);
            if (mD9 != 0) {
                dungeonName(&buffered);
                if (!sys->musicPlays(sead::SafeString(name.cstr()))) {
                    sys->stopMusic(30);
                    sys->playMusicFor(sead::SafeString(name.cstr()), 60);
                    sys->setMusic2Ramp3(1.0f, 60);
                }
            } else {
                chooseRoomMusic(&buffered, room(0x005382C8), 1);
                if (!sys->musicPlays(sead::SafeString(name.cstr()))) {
                    sys->stopMusic(30);
                    sys->playMusicFor(sead::SafeString(name.cstr()), 60);
                    sys->setMusic2Ramp3(music, 60);
                }
            }
        } else if (m44[3] < m44[2] && m44[2] >= 13) {
            SoundSystem* sys = &system(0x00297298);
            sys->stopMusic(30);
            sead::FixedSafeString<64> name;
            sead::BufferedSafeString buffered(name);
            dungeonName(&buffered);
            sys->playMusic(sead::SafeString(name.cstr()));
            sys->setMusic2Ramp3(1.0f, 60);
        }
    }
    if (mDA == 0)
        return;
    endVolumes(*this, system(0x00297448), albw_f32_from_bits(0xBE4CCCCDu), albw_f32_from_bits(0x3ECCCCCDu),
               albw_f32_from_bits(0x3E99999Au));   // -0.2, 0.4, 0.3
}

// 0x0025A668 (DungeonCastle). The record's step is 0.08 (0x3DA3D70A).
void MusicMachine1::execute0025A668() {
    float music = 1.0f;
    if (mD9 != 0) {
        SoundSystem::startRecordNamed(SoundSystem::sInstance, text(2), &part78);
        if (part78.started())
            recordVolume(*this, albw_f32_from_bits(0x3DA3D70Au), music);
    }
    if (m44[2] == m44[3] && mDA == 0)
        return;
    SoundSystem* sys = &system(0x00540980);
    if (sys->musicBusy())
        sys->setMusic2Ramp3(mD9 != 0 ? music : 1.0f, 60);
    if (mDA == 0)
        return;
    endVolumes(*this, *sys, albw_f32_from_bits(0xBD4CCCCDu), albw_f32_from_bits(0x3E4CCCCDu),
               albw_f32_from_bits(0x3DCCCCCDu));   // -0.05, 0.2, 0.1
}

// 0x0025A4B0 (CastleHyrule). 4.0 is 0x40800000.
void MusicMachine1::execute0025A4B0() {
    if (m44[0] == m44[1])
        return;
    if (m44[0] != 3) {
        m58[0] = m58[1] = m58[2] = 0;
        return;
    }
    if (!SoundSystem::sInstance)
        originalFaults(0x00540848, "no sound system");
    if (!SoundSystem::sInstance->musicPending(fieldName(9)))
        return;
    const Object0070FB60* link = Object0070FB60::sInstance;
    if (!link)
        originalFaults(0x0025A524, "no Link object");
    if (!link->m1C)
        originalFaults(0x0025A528, "no part at Link's +0x1C");
    if (int32_t(albw_f32_bits(link->m1C->m04)) > 0x40800000)
        setBit(0);
}

// 0x004EC988
void SoundSystem::startRecordNamed(SoundSystem* system, const sead::SafeString& name, Part10A464* record) {
    const Object0070FB60* link = Object0070FB60::sInstance;
    if (!link || link->part14Is(0x62))
        return;
    if (!system)
        originalFaults(0x004EC9B8, "no sound system");
    Entry109A64* e = Ring106FC4::startByIdNamed(system->ring40, name);
    if (!e || !record)
        return;
    record->take(e);
    if (!system->machine1)
        originalFaults(0x004EC9DC, "no first music machine");
    record->command0B(int8_t(system->machine1->mDB));
}

// 0x00294F54
void SoundSystem::setMusic2Ramp3(float to, int32_t frames) {
    if (!machine2)
        originalFaults(0x00294F54, "no second music machine");
    Ramp* ramp = uint32_t(machine2->ramps.ptrNum) > 2 ? machine2->ramps.at(2) : nullptr;
    if (!ramp)
        originalFaults(0x0010C7F8, "no third ramp");
    ramp->set(to, uint32_t(frames));
}

// 0x00297450
void SoundSystem::setPoolRamp5C(float to, int32_t frames) {
    if (!pool38)
        originalFaults(0x0010C7F8, "no pool at +0x38");
    pool38->ramp5C.set(to, uint32_t(frames));
    pool38->m8C = to;
}

// 0x0029747C
void SoundSystem::setPoolRamp74(float to, int32_t frames) {
    if (!pool38)
        originalFaults(0x0010C7F8, "no pool at +0x38");
    pool38->ramp74.set(to, uint32_t(frames));
    pool38->m90 = to;
}

// 0x00256878
void SoundSystem::setPart34Ramp(float to, int32_t frames) {
    if (!part34)
        originalFaults(0x00256870, "no part at +0x34");
    Part109D78* p = part34->part18;
    if (!p)
        originalFaults(0x0010C7F8, "no part at +0x34's +0x18");
    p->ramp.set(to, uint32_t(frames));
    p->m40 = to;
    if (frames == 0)
        p->m44 = to;
}

// 0x00540848
bool SoundSystem::musicPending(const sead::SafeString& name) {
    if (!machine2) {
        if (itemId(name) == 0xFFFFFFFFu)
            originalFaults(0x00540884, "no second music machine");
        originalFaults(0x00540290, "no second music machine");
    }
    return machine2->pending(name);
}

// 0x00540850
bool MusicMachine2::pending(const sead::SafeString& name) {
    const uint32_t id = system(0x00540860).itemId(name);
    if (id != 0xFFFFFFFFu && anyUnheldPlays(id))
        return true;
    for (sead::OffsetList* list : {&lists[2], &lists[1]}) {
        if (list->count == 0)
            continue;
        for (sead::ListNode* n = list->startEnd.next; n != &list->startEnd; n = n->next) {
            const MusicMachine3* m = machineOf(n);
            if (m->m64[6] == 0 && m->playsName(name) && m->waiting())
                return true;
        }
    }
    return false;
}

// 0x0025BAAC
Entry109A64* Ring106FC4::startByIdNamed(Ring106FC4* ring, const sead::SafeString& name) {
    const uint32_t id = system(0x0025BABC).itemId(name);
    if (id == 0xFFFFFFFFu)
        return nullptr;
    if (!ring)
        originalFaults(0x0025BAF0, "no ring");
    return ring->startById(id);
}

// 0x0025BAE4
Entry109A64* Ring106FC4::startById(uint32_t id) {
    if (m84 == 0) {
        const uint32_t player = system(0x005883B4).soundPlayerId(id);
        if (player != 0x04000003u) {
            const uint32_t p = player - 0x04000005u;
            if (p != 0 && p != 1 && p != 2)
                return nullptr;
            if (m85 == 0)
                return nullptr;
        }
    }
    Entry109A64* e = nullptr;
    if (list58.count != 0)
        for (sead::ListNode* n = list58.startEnd.next; n != &list58.startEnd; n = n->next)
            if (entryOf(n)->isSound(id)) {
                e = entryOf(n);   // the first that is
                break;
            }
    bool fresh = false;
    if (!e) {
        e = system(0x002DEB34).takeEntry();
        if (!e)
            return nullptr;
        while (e->node00.next != nullptr || e->node00.prev != nullptr) {
            system(0x002DEAC8).giveBackEntry(e);
            e = system(0x002DEB34).takeEntry();
            if (!e)
                return nullptr;
        }
        fresh = true;
    }
    if (!e->hold(this, id)) {   // 0x001E0090
        if (fresh)
            system(0x002DEAC8).giveBackEntry(e);
        return nullptr;
    }
    if (fresh)
        list58.pushBack(&e->node00);
    return e;
}

// 0x001E0634. +0x100 below `volume` is an ordered compare (blo): a NaN on either side is not below.
void Entry109A64::setVolume(float volume, int32_t frames) {
    if (m108 == 0 && m100 < volume)
        return;
    if (m110 == 0) {
        m100 = volume;
        m104 = volume;
    } else {
        m104 = m100 * volume;
    }
    if (!handle)
        originalFaults(0x0057D86C, "an entry with no handle");
    if (!handle->attached())
        return;
    setVolumeThrough(*handle, m104, frames < 0 ? 0 : frames);
}

// 0x0025B838
void Part10A464::setVolume(float volume, int32_t frames) {
    if (entry)
        entry->setVolume(volume, frames);
}

}  // namespace sound
}  // namespace albw
