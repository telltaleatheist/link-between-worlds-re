// What is in a stage loaded into its object (stage_object.h), decompiled by hand. docs/stages.md, "What the loader does, in order" and "A
// stage loaded, ported".
#include <cfloat>

#include "crt/arm_arith.h"
#include "game/actor/actor_profile.h"
#include "game/app/app_framework.h"
#include "game/app/engine_singleton.h"
#include "game/app/resource_root.h"
#include "game/collision/collision_mgr.h"
#include "game/common/actors.h"
#include "game/common/camera_area.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070bb18.h"
#include "game/common/stage_file.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/message/msg_mgr.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/safe_string.h"

namespace albw {

namespace {

constexpr uint32_t kMapVRSimple = 351;          // the word at 0x006935DC
constexpr uint32_t kMojColiseumAudience = 243;  // the word at 0x0069342C

// The stage's file, through the resource root.
const sead::NamedResource& loadFile(const char* name) {
    sead::FixedSafeString<256> path;
    sead::BufferedSafeString(path).format("Byaml/%s_stage.byaml", name);   // 0x00276584
    sead::ResourceLoadArg arg;
    arg.path = sead::SafeString(path.cstr());
    arg.archiveName = sead::SafeString("World");   // 0x0027659C
    arg.b34 = 7;
    arg.b35 = 0xFF;
    arg.b36 = 0xF;
    arg.b37 = 0;
    arg.b38 = 1;
    if (!ResourceRoot::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x001E204C, "no resource root: its load reads its slot through null");
    const sead::NamedResource* const file = ResourceRoot::sInstance->load(arg);
    if (!file)   // FIX (A): docs/fixes.md
        originalFaults(0x00276288, "no file for the stage: its bytes read through null");
    return *file;
}

// 0x00437414: a room whose floor is higher goes after; ones it can't tell apart stay as they are.
int32_t compareFloor(const void* a, const void* b) {
    const float x = static_cast<const StageRoom*>(a)->boxMin[1], y = static_cast<const StageRoom*>(b)->boxMin[1];
    return albw_fcmp_lo(x, y) ? -1 : albw_fcmp_gt(x, y) ? 1 : 0;
}

// 0x002764A4 to 0x002765F8: the rooms' layers from the lowest up, 0, 2, 4... A room as high as the one before it gets the layer the next higher
// one gets too.
void numberLayers(StageObject& stage) {
    void* buffer[StageObject::kRooms];
    sead::PtrArray<StageRoom> rooms{};
    rooms.setBuffer(StageObject::kRooms, buffer);
    for (int32_t i = 0; i < stage.roomCount; ++i)
        rooms.pushBack(&stage.rooms[i]);
    rooms.shakerSort(compareFloor);
    uint8_t next = 0;
    float last = -FLT_MAX;
    for (int32_t i = 0; i < rooms.size(); ++i) {
        StageRoom& room = *rooms.at(i);
        room.layer = int8_t(next);
        if (!albw_fcmp_eq(room.boxMin[1], last)) {
            next = uint8_t(next + 2);
            last = room.boxMin[1];
        }
    }
}

}  // namespace

// 0x0027B7B4
void StageObject::queueSky(const Room& place) {
    Object0070C8E0* const map = Object0070C8E0::sInstance;
    if (!map)   // FIX (A): docs/fixes.md
        originalFaults(0x0027B7CC, "no object at 0x0070C8E0: whether there is a sky read through null");
    if (map->m7ABE != 0)
        return;
    const int32_t kind = place.kind, number = place.number;
    if (uint32_t(kind) >= 0x1B || kind == 6 || kind == 8)
        return;
    const char* model = "vr_Black";   // 0x0027BA38
    switch (kind) {
    case 0:
    case 5:
        if (number == (kind == 0 ? 0x2A : 9)) {
            if (!EngineSingleton::sInstance)   // FIX (A): docs/fixes.md
                originalFaults(0x0014A998, "no engine singleton: which screens are cleared read through null");
            EngineSingleton::sInstance->clearScreens(false);
            return;
        }
        if (kind == 0)
            model = "vr_Omote";   // 0x0027BA20
        break;
    case 1:
        model = "vr_Ura";   // 0x0027BA30
        break;
    case 7:
        if (number == 0 || number == 3)
            return;
        break;
    default:
        break;
    }
    Placement record;
    void* const block = sead::allocFromCurrentHeap(HeapSafeString::k3dsSize, sizeof(HeapSafeString));
    record.name = block ? makeHeapText(block, nullptr, sead::SafeString(model)) : nullptr;
    record.profile = actorProfile(kMapVRSimple);
    record.m2C0 |= 1;
    record.unique = -int16_t(kMapVRSimple);
    Object00706E20::queueRecord(Object00706E20::sInstance, record);
    map->m7ABE = 1;
}

// 0x0027AE1C
void StageObject::makeAudience(int32_t kind) {
    if (kind < 0x18 || kind > 0x1A)
        return;
    Placement record;
    record.profile = actorProfile(kMojColiseumAudience);
    record.unique = -int16_t(kMojColiseumAudience);
    Object00706E20::spawnActor(Object00706E20::sInstance, record, 0);
}

// 0x002761A0
void StageObject::load(StageObject* stage, int32_t& entrance) {
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    if (!map)   // FIX (A): docs/fixes.md
        originalFaults(0x002761E8, "no object at 0x0070C8E0: the stage's name read through null");
    const sead::NamedResource& file = loadFile(map->names[0].cstr());
    if (!stage)   // FIX (A): docs/fixes.md
        originalFaults(0x0010B3B4, "no stage object: its list of rails given its room through null");
    stage->rails.readFile(file.data, file.dataSize, map->origin);
    readLists(file.data, file.dataSize, map->origin);

    if (!Object00709DF8::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x0027B7D8, "no object at 0x00709DF8: its room read through null");
    const Room& place = Object00709DF8::sInstance->room;
    queueSky(place);
    makeAudience(place.kind);
    stage->spare.allocBuffer(kSpare);

    if (entrance >= kEntrances)   // FIX (A): docs/fixes.md
        originalFaults(0x00276378, "an entrance past the stage's 64: what lies there is read as one");
    if (entrance >= 0) {
        if (stage->entrances[entrance].unique < 0)
            for (int32_t i = 0; i < kEntrances; ++i)
                if (stage->entrances[i].unique >= 0) {
                    entrance = i;
                    break;
                }
        const int16_t room = stage->entrances[entrance].room;
        stage->room = room;
        stage->lastRoom = room;
        if (room >= 0) {
            enterRoom(stage, room, 0);
            const int32_t kind = place.kind;
            if (kind >= 9 && kind <= 0x15 && kind != 0xB && kind != 0x11 && kind != 0x14)
                Object0070C8E0::sInstance->visitFloor(int16_t(stage->rooms[stage->room].entry.arg2), 0);
        } else {
            makeRoomThings(room);
        }
    } else {
        const int32_t kept = int32_t(map->keptRoom);
        stage->room = int16_t(kept);
        if (kept >= 0)
            enterRoom(stage, int16_t(kept), 0);
        else
            makeRoomThings(int16_t(kept));
    }

    if (!Object70BB18::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x0016B8E4, "no light singleton: the lights shown read through null");
    Object70BB18::sInstance->tellLink();
    numberLayers(*stage);
    for (int32_t i = 0; i < stage->roomCount; ++i) {
        StageRoom& room = stage->rooms[i];
        if (!CameraAreas::sInstance)   // FIX (A): docs/fixes.md
            originalFaults(0x00394890, "no camera areas: the file of boxes read through null");
        room.setCameraArea(CameraAreas::sInstance->makeArea(room, stage->rails));
    }
    CollisionMgr::startRooms(CollisionMgr::sInstance, *stage);
}

}  // namespace albw
