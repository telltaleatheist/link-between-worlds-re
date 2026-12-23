// What of a stage file's "Objs" is there now, by the save, and where it goes (stage_object.h, stage_file.h), decompiled by
// hand. docs/stages.md, "What is in a room now, ported".
#include <cstring>

#include "crt/arm_float.h"
#include "game/actor/actor_profile.h"
#include "game/common/actors.h"
#include "game/common/byaml_iter.h"
#include "game/common/entry_actor.h"
#include "game/common/not_ported.h"
#include "game/common/stage_file.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/engine/vec_math.h"
#include "game/graphics/render_mgr.h"
#include "game/message/msg_mgr.h"
#include "game/sead/heap.h"

namespace albw {

namespace {

// The entry's "NME" as a text of its own; false with none. With no room for the text's object the record has no name.
bool readName(Placement& record, const ByamlIter& entry) {
    const char* name = nullptr;
    if (!entry.tryGetStringByKey(&name, "NME"))
        return false;
    void* const block = sead::allocFromCurrentHeap(HeapSafeString::k3dsSize, sizeof(HeapSafeString));
    record.name = block ? makeHeapText(block, nullptr, sead::SafeString(name)) : nullptr;
    return true;
}

// 0x00279E84 to 0x00279EF8: the model a "TYP" 7 names, loaded. The kind's common model is looked in for textures the while.
void loadNamedModel(const Object0070C8E0& map, const Placement& record) {
    display::gModelFallback = map.bch7728;
    display::RenderMgr::LoadArg arg = display::RenderMgr::loadArg(sead::SafeString(""));
    if (!record.name)   // FIX (A): docs/fixes.md
        originalFaults(0x00279EB8, "no room for a model's name: it is read through null");
    const sead::FormatFixedSafeString<128> path("MapActor/%s.bch", record.name->buffer);
    arg.name = sead::SafeString(path.cstr());
    arg.arg.b36 = 7;
    display::RenderMgr::load(display::RenderMgr::sInstance, arg);
    display::gModelFallback = nullptr;
}

Object007142C8& object7142C8(uint32_t at) {
    if (!Object007142C8::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(at, "no object at 0x007142C8");
    return *Object007142C8::sInstance;
}

Object007142C8::Part12C& part12C(uint32_t at) {
    Object007142C8& object = object7142C8(at);
    if (!object.m12C)   // FIX (A): docs/fixes.md
        originalFaults(at + 4, "no part at 0x007142C8's +0x12C");
    return *object.m12C;
}

// 0x00279FF8 to 0x0027A178: the object at 0x007142C8 told of an actor it must know of, by the place of its ID.
void announceActor(int32_t place) {
    switch (place) {
    case 0x1A: object7142C8(0x0027A170).m340 |= 0x40; break;    // NpcShopManMagic
    case 0x126: part12C(0x0027A0F4).m11 = 1; break;             // MojCrossBoard
    case 0x12B: object7142C8(0x0027A124).m340 |= 4; break;      // MiniGameRSMgr
    case 0x13C:                                                 // NpcGameGiriGiri
    case 0x15D: object7142C8(0x0027A134).m340 |= 8; break;      // NpcGameGiriGiriUra
    case 0x17F:                                                 // ObjKokkoMiniGame
        Object0070FB60::setPart14Byte7C(Object0070FB60::sInstance, 1);
        object7142C8(0x0027A154).m340 |= 0x30;
        break;
    case 0x1BB: object7142C8(0x0027A114).m340 |= 1; break;      // NpcShopManKinSta
    case 0x212: part12C(0x0027A0E4).m10 = 1; break;             // NpcCrossOldMan
    case 0x22A: part12C(0x0027A104).m12 = 1; break;             // NpcShadowLink
    default: break;
    }
}

// 0x0027A1BC to 0x0027A220: the first room one of the entry's links names by its "UNQ", or -1. A link to 0 or below ends them.
int32_t linkedRoom(const StageObject& stage, const Placement& record) {
    for (const Placement::Link& link : record.links) {
        const int16_t to = link.v[0];
        if (to <= 0)
            break;
        for (int32_t i = 0; i < StageObject::kRooms; ++i)
            if (stage.rooms[i].entry.unique == to)
                return i;
    }
    return -1;
}

}  // namespace

// 0x00547578
bool Placement::leftOut(const Object0070C8E0& map) const {
    if (type == 3)
        return false;
    if (map.flagOf(offFlag, offBank))
        return true;
    if (type == 7)
        switch (profile->id) {
        case 0:   // the word at 0x00693060: MapFloatRoom
        case 1:   // 0x00693064: MapFloatFloor
        case 2:   // 0x00693068: MapFloatAlways
        case 5:   // 0x00693074: MapPartsMove
            return false;
        default:
            break;
        }
    return onFlag != 0 && !map.flagOf(onFlag, onBank);
}

// 0x005474CC
bool Placement::taken(const Object0070C8E0& map) const { return serial >= 0 && map.serialTaken(serial); }

// 0x005474F0, 0x00547550
bool Placement::waitsAs(uint8_t how) const { return serial >= 0 && profile->m21 == how; }

// 0x005478B0
bool Placement::isIn(int32_t room_) const {
    if (m2C0 & 1)
        return false;
    if (serial < 0)
        return room < 0 || room == room_;
    if (!profile)   // FIX (A): docs/fixes.md
        originalFaults(0x005478E8, "an entry with a serial and no profile: how it waits read through null");
    return profile->m21 == 1 && room == room_;
}

// 0x0027AE98
bool StageObject::readLists(const uint8_t* file, uint32_t size, const float origin[3]) {
    const ByamlIter root(file, size);   // 0x003C7A20
    ByamlIter list;
    root.tryGetIterByKey(&list, "System");
    const int32_t systems = list.getSize();
    for (int32_t i = 0; i < systems; ++i) {
        ByamlIter entry;
        list.tryGetIterByIndex(&entry, i);
        int32_t id = 0;
        if (entry.tryGetIntByKey(&id, "ID"))   // 0x0069E230
            readSystem(uint16_t(id), entry, origin);
    }
    Object0070C8E0* const map = Object0070C8E0::sInstance;
    if (!map)   // FIX (A): docs/fixes.md
        originalFaults(0x0027AF44, "no object at 0x0070C8E0");
    if (!map->stage)   // FIX (A): docs/fixes.md
        originalFaults(0x0027AF60, "no stage object: its first room's box read through null");
    map->stage->joinRooms();
    // A room the file has not given still has the constructor's box, its corners the wrong way round. A NaN is not.
    const StageRoom& first = map->stage->rooms[0];
    const bool firstRoom = !(first.boxMin[0] > first.boxMax[0] || first.boxMin[1] > first.boxMax[1] ||
                             first.boxMax[2] < first.boxMin[2]);

    ByamlIter objects;
    root.tryGetIterByKey(&objects, "Objs");
    const int32_t count = objects.getSize();
    for (int32_t i = 0; i < count; ++i) {
        ByamlIter entry;
        objects.tryGetIterByIndex(&entry, i);
        int32_t id = 0;
        if (!entry.tryGetIntByKey(&id, "ID"))
            return false;
        if (id < 0)
            continue;
        const int32_t place = entryPlace(uint16_t(id));
        const int32_t actor = entryActor(place);
        if (actor >= 0)
            readObject(*map, entry, actor, place, firstRoom, origin);
    }
    return true;
}

// 0x00279C14. An entry that is dropped leaves its record, and any name, in the heap: they go with it.
void StageObject::readObject(Object0070C8E0& map, const ByamlIter& entry, int32_t actor, int32_t place, bool firstRoom,
                             const float origin[3]) {
    int32_t unique = 0;
    if (!entry.tryGetIntByKey(&unique, "UNQ"))   // 0x00279F20
        return;
    Placement* const record = game_new<Placement>();   // 0x002DFF7C
    int32_t serial = -1;
    if (!entry.tryGetIntByKey(&serial, "SER"))   // 0x00279F24
        return;
    if (!record)   // FIX (A): docs/fixes.md
        originalFaults(0x00279CA8, "no room for an entry's record: its serial written through null");
    record->serial = int16_t(serial);
    StageObject& stage = *map.stage;
    if (stage.greatestSerial <= serial)
        stage.greatestSerial = serial;
    if (map.serialTaken(serial))
        return;
    record->unique = int16_t(unique);
    if (stage.greatestUnique <= unique)
        stage.greatestUnique = unique;
    float scale[3], rotation[3], position[3];
    if (!readPlace(scale, rotation, position, entry))
        return;
    vec3_add(position, position, origin);
    record->profile = actorProfile(uint32_t(actor));
    for (int32_t i = 0; i < 3; ++i) {
        record->scale[i] = scale[i];
        record->position[i] = albw_f32_canon(position[i]);
        record->angles[i] = entryAngle(rotation[i]);
    }
    if (record->profile->m20 != 1)   // 0x00547B0C
        return;
    int32_t type = 0;
    if (!entry.tryGetIntByKey(&type, "TYP"))   // 0x00279F30
        return;
    record->type = uint32_t(type);
    if (!record->readNumbers(entry) || record->leftOut(map))
        return;

    if (type == 7) {
        if (!readName(*record, entry))
            return;
        loadNamedModel(map, *record);
    } else if (type == 3 || type == 5 || type == 6) {
        readName(*record, entry);
    } else if (type == 0xA) {   // named, given an argument for a load that is not made (0x0027A0A8), and dropped
        readName(*record, entry);
        return;
    }
    announceActor(place);

    if (!firstRoom)
        record->room = 0;
    if (!record->readLinks(entry) || !record->readRails(entry))
        return;
    int32_t room = linkedRoom(stage, *record);
    if (room < 0)
        entry.tryGetIntByKey(&room, "CLP");   // 0x0069E21C
    if (room >= 0)
        record->room = record->m52 = int16_t(room);
    // Otherwise the original asks 0x00547AC4, which changes nothing, and does not use the answer.

    if (record->waitsAs(1) || record->waitsAs(2)) {
        if (record->room >= 0) {
            stage.kept.pushBack(record);   // 0x0027A2A0: nothing once there are 0x180
            loadActorModels(*record->profile, false, nullptr);
        } else {
            Object00706E20::queueRecord(Object00706E20::sInstance, *record);
        }
        return;
    }
    record->room = -1;
    if (actorMadeAtOnce(record->profile->id)) {
        Object00706E20::spawnActor(Object00706E20::sInstance, *record, 0);
        return;
    }
    Object00706E20::queueRecord(Object00706E20::sInstance, *record);
    if (actorIsMapVR(record->profile->id))
        map.m7ABE = 1;
    // The original then looks for an actor of the number -351 (0x0052FBDC, the word at 0x006935DC negated) to set its +0x2D7:
    // a number of 0 or below finds none (0x0052FBE4).
}

}  // namespace albw
