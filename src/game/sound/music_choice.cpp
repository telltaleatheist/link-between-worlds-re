// The room's music, chosen as the game chooses it (docs/sound.md, "Room music"), decompiled by hand: 0x005382AC with
// the calls that put it to the first machine, the questions it asks (which music and which sounds are playing, the
// event flags, the race, Link) and the dark field's rule.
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

// The names (game_tables.h): the field table's entry `i`, and the texts in 0x005382AC's code.
const char* field(uint32_t i) { return gameTables().roomFieldNames[i]; }
enum Text : uint32_t { kTelepathy, kEventMedium, kDemoFormat, kRentalShop, kHyruleBarrier, kLevelFormat };
const char* text(Text i) { return gameTables().roomTexts[i]; }

// The music `name` played by a machine of the second machine's first list (0x00540A70 on the instance).
bool playing(const char* name) { return system(0x00540A70).musicPlays(sead::SafeString(name)); }

// The inlined test of the sound flags at 0x0053843C and 0x00538984: flags 0x174 and 0x156 set, 0x175 and 0x176 clear,
// and the telepathy sound not playing.
bool telepathyWaits(const Object0070B728& save) {
    return save.flag(0x174) && save.flag(0x156) && !save.flag(0x175) && !save.flag(0x176) &&
           !system(0x005471AC).soundLabelHas(sead::SafeString(text(kTelepathy)));
}

// The race's music asked for (`flag`), the race object in state 4 and its time above 0 (0x00538B14 to 0x00538B4C).
bool raceRuns(int32_t flag) {
    const Object0070D858* race = Object0070D858::sInstance;
    return flag != 0 && race && race->m70 == 4 && race->seconds() > 0.0f;
}

// 0x00538B5C to 0x00538C9C: the light field's rule.
void lightField(sead::BufferedSafeString& out) {
    out.format(field(0));
    const Object0070FB60* link = Object0070FB60::sInstance;
    if (link && link->part10Kind() != 0 && link->part10Kind() != 4) {
        out.format(playing(field(4)) ? field(4) : field(3));
        return;
    }
    if (playing(field(1))) {
        out.format(field(1));
        return;
    }
    const Object0070B728* save = Object0070B728::sInstance;
    if (!save)
        return;
    if (save->flag(1) && !save->flag(0xE1)) {
        out.format(field(2));
        return;
    }
    if (!save->flag(0xA6))
        out.format(field(1));
}

// 0x00538B14: the race's music, or the light field's rule.
void raceOrLight(sead::BufferedSafeString& out, int32_t flag) {
    if (raceRuns(flag))
        out.format(field(26));
    else
        lightField(out);
}

// 0x00538CAC to 0x00538DE0: the dark field's rule.
void darkField(sead::BufferedSafeString& out, const Room& room) {
    if (playing(field(5))) {
        out.format(field(5));
        return;
    }
    const Object0070B728* save = Object0070B728::sInstance;
    if (playing(field(7)) || (save && save->flag(0x29E))) {
        out.format(field(7));
        return;
    }
    const bool intro = playing(field(6)) || system(0x00588474).darkFieldRoom(room) || (save && !save->flag(0x20A));
    out.format(intro ? field(6) : field(5));
}

// 0x00538DF0 to 0x00538EA0: the last castle's name with its level appended (one more than the four flags set), or in
// the group 23 only at the fourth level.
void lastCastle(sead::BufferedSafeString& out, const Object0070B728& save, uint32_t group) {
    int32_t levels = 0;
    for (uint32_t id : {0x2C6u, 0x2C8u, 0x2CAu, 0x2CCu})
        if (save.flag(id))
            ++levels;
    if (group == 0x17) {
        if (levels != 4) {
            out.buffer[0] = '\0';
            return;
        }
        out.format(field(10));
    } else {
        out.format(field(10));
        if (levels <= 0)
            return;
    }
    out.appendWithFormat(text(kLevelFormat), levels + 1);
}

// 0x00538AC0 to 0x00538B10, 0x00538CA0 and 0x00538DE4: what the marks the group set lead to.
void byMarks(sead::BufferedSafeString& out, const Room& room, uint32_t group, int32_t flag, bool light, bool dark,
             bool race, bool castle) {
    if (race) {
        const Object0070D858* r = Object0070D858::sInstance;
        if (flag == 0 || !r || r->m70 != 4 || !(r->seconds() > 0.0f)) {
            raceOrLight(out, flag);   // 0x00538B24 asks again, and finds the same
            return;
        }
        out.format(field(26));
    }
    if (light) {
        raceOrLight(out, flag);
        return;
    }
    if (dark) {
        darkField(out, room);
        return;
    }
    const Object0070B728* save = Object0070B728::sInstance;
    if (castle && save)
        lastCastle(out, *save, group);
}

}  // namespace

// 0x005382AC
bool chooseRoomMusic(sead::BufferedSafeString* out, const Room& room, int32_t flag) {
    if (!out)
        return false;
    const Object0070C8E0* map = Object0070C8E0::sInstance;
    if (!map)   // FIX (A): the original reads the kind's rows through null
        originalFaults(0x00582278, "no Mapdata object at 0x0070C8E0");
    const int32_t kind = room.kind;
    const MapRow* row = map->row(kind, room.number);
    if (!row)   // FIX (A): the original reads the group through null (or near it)
        originalFaults(0x005382DC, "a room kind with no rows");
    const uint32_t group = row->group;
    if (kind == -1)
        return false;
    out->buffer[0] = '\0';
    const Object0070B728* save = Object0070B728::sInstance;
    const GameTables& t = gameTables();
    bool light = false, dark = false, race = false, castle = false;

    if (group == 0) {
        if (uint32_t(kind - 4) <= 1 || uint32_t(kind - 0x16) <= 1) {
            out->format(field(12));
        } else {
            switch (uint32_t(kind) < 27 ? kind : -1) {
            case 0: {
                bool none = false;
                if (save) {
                    if (save->flag(0xFB) && !save->flag(0x136))
                        break;
                    none = telepathyWaits(*save);
                }
                if (!none)
                    raceOrLight(*out, flag);
                break;
            }
            case 1:
                darkField(*out, room);
                break;
            case 2:
                byMarks(*out, room, group, flag, false, false, true, false);
                break;
            case 7:
                out->format(field(16));
                break;
            case 8:
                if (uint32_t(room.number) < 10)
                    out->format(text(kDemoFormat), room.number + 1);
                break;
            case 9:
                if (room.number == 2 && save && !save->flag(0xFA))
                    out->format(text(kEventMedium));
                else
                    out->format(t.roomDungeonNames[0]);
                break;
            case 12:
                if (room.number != 5)
                    out->format(t.roomDungeonNames[3]);
                else if (save && !save->flag(0x1A4))
                    out->format(field(24));
                break;
            case 10:
            case 11:
            case 13:
            case 14:
            case 15:
            case 16:
            case 17:
            case 18:
            case 19:
                out->format(t.roomDungeonNames[kind - 9]);
                break;
            case 20:
                if (save)
                    lastCastle(*out, *save, group);
                break;
            case 24:
            case 25:
            case 26:
                out->format(field(20));
                break;
            default:   // 3, 6, 21 and 27 and up: no mark is set, so nothing
                break;
            }
        }
    } else {
        if (flag != 0 && (kind == 2 || group == 3 || group == 4) && raceRuns(flag)) {
            out->format(field(26));
        } else {
            switch (int32_t(group)) {
            case 1:
                if (!save)
                    break;
                if (save->flag(0x104)) {
                    out->format(text(kRentalShop));
                } else if (!(save->flag(0x6E) && !save->flag(0xD2))) {
                    if (save->flag(0xD2))
                        out->format(field(22));
                    else if (save->flag(7))
                        out->format(field(2));
                }
                break;
            case 10:
                if (save && save->flag(0x136))
                    out->format(field(9));
                break;
            case 13:
                out->format(!save || save->flag(0x144) ? field(13) : field(23));
                break;
            case 0x17:
                castle = true;
                break;
            case 0x18:
            case 0x19:
                switch (kind) {
                case 0:
                case 2:
                case 4:
                case 9:
                case 10:
                case 11:
                case 12:
                case 0x12:
                case 0x16:
                    light = true;
                    break;
                default:
                    dark = true;
                    break;
                }
                break;
            case 0x1B:
                if (!save || !telepathyWaits(*save))
                    light = true;
                break;
            case 0x1C:
            case 0x1D:
                if (!save || !save->flag(0x69) || save->flag(0x6E))
                    light = true;
                else
                    out->format(field(21));
                break;
            case 0x1E:
                if (!save)
                    light = true;
                else if (save->flag(0xFB) && !save->flag(0x134))
                    out->format(text(kHyruleBarrier));
                else if (!save->flag(0x136) || save->flag(0x19A))
                    light = true;
                break;
            case 0x1F:
                if (save && save->flag(0x20A))
                    dark = true;
                break;
            case 0x24:
                race = true;
                break;
            default:
                break;
            }
        }
        if (out->buffer[0] == '\0') {
            // FIX (A): a group past the table's 37 stops ours (the original formats with whatever word lies there).
            if (group >= 37)
                originalFaults(0x00538AB4, "a sound group past the table at 0x007122D4");
            out->format(t.roomGroupNames[group]);
        }
        byMarks(*out, room, group, flag, light, dark, race, castle);
    }

    if (out->buffer[0] == '\0')
        return false;
    out->assureTermination();   // 0x00587FCC's call of the string's slot +0x08
    if (system(0x00587FE8).itemId(sead::SafeString(out->cstr())) != 0xFFFFFFFFu)
        return true;
    out->buffer[0] = '\0';
    return false;
}

// 0x0053900C
bool MusicMachine1::roomMusic(sead::BufferedSafeString& out, int32_t flag) {
    const Object00709DF8* scene = Object00709DF8::sInstance;
    if (!scene)   // FIX (A): the original reads the room at 0x18 through null
        originalFaults(0x005382C8, "no object at 0x00709DF8");
    return chooseRoomMusic(&out, scene->room, flag);
}

// 0x00539000
bool SoundSystem::roomMusic(sead::BufferedSafeString& out) {
    return MusicMachine1::roomMusic(out, 1);
}

// 0x00537DB4
bool MusicMachine3::playsName(const sead::SafeString& name) const {
    if (!handle.attached())
        return false;
    const uint32_t id = soundLibrary().soundId(*handle.sound);
    return id == system(0x00587FE8).itemId(name);
}

// 0x00540A78. A machine is found from its node (its first member).
bool MusicMachine2::playsName(const sead::SafeString& name) {
    if (lists[0].count == 0)
        return false;
    for (sead::ListNode* n = lists[0].startEnd.next; n != &lists[0].startEnd; n = n->next)
        if (reinterpret_cast<MusicMachine3*>(n)->playsName(name))
            return true;
    return false;
}

// 0x00540A70
bool SoundSystem::musicPlays(const sead::SafeString& name) {
    if (!machine2)
        originalFaults(0x00540A84, "no second music machine");
    return machine2->playsName(name);
}

// 0x002583A0
int32_t MusicMachine3::streamPosition() const {
    SoundLibrary& library = soundLibrary();
    StreamSoundHandle stream;
    library.attachStream(stream, handle);   // 0x00409BC8
    const int32_t position = stream.sound ? library.streamPosition(*stream.sound) : -1;   // 0x0056A1C0
    library.detachStream(stream);   // 0x00409B8C
    return position;
}

// 0x005403D4
int32_t MusicMachine2::positionIn(const sead::SafeString& name) {
    for (sead::ListNode* n = lists[0].startEnd.next; lists[0].count != 0 && n != &lists[0].startEnd; n = n->next)
        if (reinterpret_cast<MusicMachine3*>(n)->playsName(name))
            return reinterpret_cast<MusicMachine3*>(n)->streamPosition();
    return -1;
}

// 0x005403CC
int32_t SoundSystem::musicPosition(const sead::SafeString& name) {
    if (!machine2)
        originalFaults(0x005403E0, "no second music machine");
    return machine2->positionIn(name);
}

// 0x0052EF94
bool Entry109A64::labelHas(const sead::SafeString& name) const {
    if (m109 == 0) {
        if (!handle)
            originalFaults(0x0057D86C, "an entry with no handle");
        if (!handle->attached())
            return false;
    }
    const char* label = system(0x00588158).itemLabel(uint32_t(mE0));
    if (!label)
        return false;
    sead::FixedSafeString<64> copy;
    copy.copy(sead::SafeString(label));
    return sead::include(sead::SafeString(copy.cstr()), name);
}

// 0x005471B4
bool Pool107AF8::anyLabelHas(const sead::SafeString& name) {
    if (list24.count == 0)
        return false;
    for (sead::ListNode* n = list24.startEnd.next; n != &list24.startEnd; n = n->next)
        if (Entry109A64::entryOf(n)->labelHas(name))
            return true;
    return false;
}

// 0x005471AC
bool SoundSystem::soundLabelHas(const sead::SafeString& name) {
    if (!pool3C)
        originalFaults(0x005471BC, "no pool at +0x3C");
    return pool3C->anyLabelHas(name);
}

// 0x0058843C
bool SoundSystem::darkFieldRoom(const Room& room) {
    const Object0070B728* save = Object0070B728::sInstance;
    if (!save)
        return false;
    const GameTables& t = gameTables();
    for (const char* name : t.darkFieldNames)
        if (musicPlays(sead::SafeString(name)))
            return false;
    if (uint8_t(room.kind) != 1)
        return false;
    const int32_t a = room.m08;
    auto clear = [&](uint32_t id) { return !save->flag(id); };
    switch (room.number) {
    case 0:
        return clear(0x230) && a == 0x19;
    case 1:
        return clear(0x230) && a == 3;
    case 3:
        return clear(0x258) && (a == 3 || a == 7);
    case 0xA:
        return clear(0x20B) && a == 3;
    case 0xB:
        return clear(0x20B) && a == 0x14;
    case 0xC:
        return clear(0x20C) && (a == 4 || a == 2);
    case 0xE:
        return clear(0x20C) && a == 0;
    case 0xF:
        return clear(0x230) && a == 0xD;
    case 0x12:
        return clear(0x20C) && a == 2;
    case 0x15:
        return clear(0x20C) && a == 4;
    case 0x1B:
        return clear(0x280) && a == 4;
    case 0x1C:
        return clear(0x280) && (a == 5 || a == 3);
    case 0x1D:
        return clear(0x20C) && a == 0x14;
    case 0x1E:
        return clear(0x26C) && (a == 0xC || a == 1 || a == 0xA || a == 0xB || a == 0xD || a == 0xF);
    case 0x22:
        return clear(0x280) && (a == 0x14 || a == 1 || a == 2);
    case 0x23:
        return (clear(0x280) && a == 2) || (clear(0x280) && a == 4);
    case 0x24:
        return clear(0x26C) && (a == 3 || a == 1);
    default:
        return false;
    }
}

}  // namespace sound
}  // namespace albw
