// A stage as the game holds it: its rooms, the entrances Link comes in by, the scenery laid out in blocks, and its rails
// (docs/stages.md, "The rooms, entrances and scenery blocks, ported"). The names here follow what the code does with
// each; the binary has none.
#ifndef ALBW_GAME_COMMON_STAGE_OBJECT_H
#define ALBW_GAME_COMMON_STAGE_OBJECT_H

#include <cfloat>
#include <cstdint>

#include "game/collision/line.h"
#include "game/collision/room_lists.h"
#include "game/common/stage_file.h"
#include "game/common/state_mgr.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/obj_array.h"
#include "game/sead/ptr_array.h"

namespace albw {

// 0x006890C8: sead's HeapSafeString built in `block` (0xC bytes on the 3DS) with a copy of `text`, its buffer from `heap`
// (the current heap when null). A text of more than 0x40000 characters counts as empty.
HeapSafeString* makeHeapText(void* block, sead::Heap* heap, const sead::SafeString& text);

// A place Link can come into the stage by ("System", "ID" 7; 0x28 bytes on the 3DS, made by 0x00234BEC).
struct StageEntrance {
    static constexpr uint32_t k3dsSize = 0x28;
    float position[3] = {};     // +0x00
    float position2[3] = {};    // +0x0C: the same place again, set by 0x00276950
    uint32_t angle = 0;         // +0x18: about the y axis
    uint16_t arg1 = 0;          // +0x1C: "ARG" 1
    int16_t room = -1;          // +0x1E: "CLP"
    int16_t unique = -1;        // +0x20: "UNQ"
    int16_t link = -1;          // +0x22: the first number of its first "LNK", -1 with none
    HeapSafeString* name = nullptr;   // +0x24: "NME"
};

// A block of scenery: grass, bushes, rocks or trees (any other "System" entry; 0x38 bytes on the 3DS). Its "ID" is not
// kept.
struct StageBlock {
    static constexpr uint32_t k3dsSize = 0x38;
    int32_t unique;       // +0x00: "UNQ"
    float position[3];    // +0x04
    float scale[3];       // +0x10
    uint32_t angles[3];   // +0x1C
    uint16_t arg0;        // +0x28: "ARG" 0 to 7
    uint16_t arg1;        // +0x2A
    uint16_t arg2;        // +0x2C
    uint16_t arg3;        // +0x2E
    uint8_t arg4;         // +0x30
    uint8_t arg5;         // +0x31
    uint16_t arg6;        // +0x32
    uint16_t arg7;        // +0x34
};

class CameraArea;
struct Room;
struct StageRoom;

// Up to four rooms, the room for them inside (0x1C bytes on the 3DS).
struct StageRoomList : sead::PtrArray<StageRoom> {
    static constexpr int32_t kMost = 4;
    StageRoomList() : sead::PtrArray<StageRoom>() { setBuffer(kMost, buffer); }
    StageRoomList(const StageRoomList&) = delete;
    StageRoomList& operator=(const StageRoomList&) = delete;

    void* buffer[kMost] = {};   // +0x0C
};

// A room of a stage ("System", "ID" 0x1B; 0x50C bytes on the 3DS, vtable 0x006C8914). What neither the constructor nor
// the file gives is as the heap had it in the original, 0 here.
struct StageRoom {
    static constexpr uint32_t k3dsSize = 0x50C;
    static constexpr int32_t kMostEntrances = 0x40;
    enum State : int8_t { Sleep, FadeIn, Active, FadeOut, Destroy };

    StageRoom();   // 0x0016ECBC
    ~StageRoom();  // 0x0016F13C: out of the collision's list, when it is in it
    StageRoom(const StageRoom&) = delete;
    StageRoom& operator=(const StageRoom&) = delete;

    // 0x0016EA5C: the entry's record kept, with its rails and the middle of the room's box.
    void setUp(const Placement& entry_);
    // Inlined at 0x0027BE38: the entrance `number` added. The list has no check: the 65th goes over the low half of the
    // count, so the next are put from that number on, over those there.
    void addEntrance(int16_t number_);
    // 0x0016E9D4: the room given its camera area, or none.
    void setCameraArea(CameraArea* area);
    // The camera held in the room's area (CameraArea::hold, holdMove): false with no area. The area told to forget the
    // camera's last place: 0x0016E87C.
    bool holdCamera(float push[3], const float place[3], const float followed[3]);   // 0x005230BC
    bool holdCameraMove(float push[3], const float to[3], const float followed[3], const float from[3]);   // 0x005230E0
    void forgetCamera();
    void step();   // 0x0016EC48: a frame of its state
    // Inline in 0x002769DC: its things are to be there, faded in or (without `fade`) at once, unless they are or come already.
    void wake(bool fade);
    void markSeen() const;   // 0x0016E8A8: in a dungeon, Link has been in it: its bit ("ARG" 10) of the kind's set at +0x15C

    // The states' handlers (the table at 0x0069DFFC; docs/world-frame.md, "How a room fills and empties").
    void enterSleep();       // 0x0016E898
    void executeSleep() {}   // 0x0016E7A4
    void enterFadeIn();      // 0x0016E930
    void executeFadeIn();    // 0x0016E7AC: once no actor waits to be made or set up, +0x3F8 up by 0.05; at 1, Active
    void enterActive();      // 0x0016E8F8
    void executeActive() {}  // 0x0016E7A8
    void enterFadeOut() {}   // 0x0016E9D0
    void executeFadeOut();   // 0x0016E834: +0x3F8 down by 0.05; at 0, Destroy
    void enterDestroy();     // 0x0016E95C
    void executeDestroy();   // 0x0016E820: Sleep

    float boxMin[3] = {FLT_MAX, FLT_MAX, FLT_MAX};      // +0x04
    float boxMax[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};   // +0x10
    Placement entry;               // +0x1C
    StateMgr<StageRoom> state;     // +0x2E0
    StageRoomList namedBy;         // +0x304: the rooms whose links name this one
    StageRoomList neighbors;       // +0x320: the rooms its own links name
    int16_t entrances[kMostEntrances];   // +0x33C: their numbers, -1 past the last
    int32_t entranceCount = 0;     // +0x3BC
    int32_t number = 0;            // +0x3C0
    float middle[3] = {};          // +0x3C4
    CameraArea* cameraArea = nullptr;   // +0x3D0 (camera_area.h)
    Placement::RailUse rails[Placement::kMostRails];   // +0x3D4: the entry's
    int32_t railCount = 0;         // +0x3F4: those before the first with a number below 0
    float m3F8 = 0.0f;             // +0x3F8: how far it has faded in, 0 to 1
    int8_t m3FC = -1;              // +0x3FC
    int8_t layer = 0;              // +0x3FD: its place among the rooms by height, set by the loader (0x002761A0)
    uint8_t m3FE = 0;              // +0x3FE: its things are there: made by FadeIn or Active (0x0027A3A8), gone with Destroy
    uint8_t m3FF = 0;              // +0x3FF: its camera area's `turned` when that is a ring
    sead::ListImpl m400[15];       // +0x400 (0x00689C78)
    sead::ListImpl m4B4[6];        // +0x4B4 (0x00689C64)
    int32_t number2 = -1;          // +0x4FC: its number again
    uint8_t m500 = 0;              // +0x500
    RoomLists node504{m4B4, m400};   // +0x504: its place in the collision's list at +0xBF3C
};

// Degrees to the game's 32-bit angle: by 0x4B360B61 (2^32 / 360), cut to 64 bits, the low word kept (inlined in 0x0027BAFC
// and 0x00279C14).
uint32_t entryAngle(float degrees);

// The stage object (0x15B74 bytes on the 3DS, vtable 0x006D79E4), made by 0x004ABA98 for each stage; it goes with its
// heap.
class StageObject : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x15B74;
    static constexpr int32_t kMostKept = 0x180;
    static constexpr int32_t kMostBlocks = 0x200;
    static constexpr int32_t kEntrances = 0x40;
    static constexpr int32_t kRooms = 0x40;
    static constexpr int32_t kSpare = 0x40;

    explicit StageObject(uint32_t address3ds);   // 0x00277240
    ~StageObject() override;                     // 0x0027735C: its rooms go, the last first, and 0x0070C8E0 forgets +0x3C
    // 0x002771B4: keeps the highest of the places it is told of at +0x15B68; all of them count.
    virtual int32_t slot08(const LineAnswer* met);
    // 0x002760AC (0x002760A4 is its caller through the map): the height of the floor under `at`, from 1 above it to 20 below, in the lists
    // `layers` has a bit for; -FLT_MAX with none.
    float floorUnder(const float at[3], uint32_t layers);
    static bool (*sLine)(const LineQuery& query, uint32_t layers);   // 0x004A8030, on the collision; the tests put theirs round it

    // stage_load.cpp. 0x002761A0: the file of the place the map names read into `stage`, each thing moved by the map's origin, and the room
    // of the entrance `entrance` entered. One that is not there becomes the first that is; below 0 it is the room that the map keeps (+0x771C).
    static void load(StageObject* stage, int32_t& entrance);
    // 0x0027B7B4: the sky, which no file lists: a MapVRSimple named after its model, by the kind of place, unless one is queued already.
    static void queueSky(const Room& place);
    // 0x0027AE1C: the battles' audience (the kinds 0x18 to 0x1A), which no file lists either: a MojColiseumAudience, made at once.
    static void makeAudience(int32_t kind);

    // 0x0027BAFC: an entry of the file's "System" list of the kind `id`, moved by `origin`, added to the current stage (the
    // object at 0x0070C8E0's): 7 an entrance, 0x1B a room, any other a block of scenery. An entry that lacks what its kind
    // needs is passed over.
    static void readSystem(uint16_t id, const ByamlIter& entry, const float origin[3]);

    // 0x0027AE98 (stage_entries.cpp): a stage file's "System" read, its rooms joined, then its "Objs", each place moved by
    // `origin`. False at an entry of "Objs" with no "ID", which ends the reading.
    static bool readLists(const uint8_t* file, uint32_t size, const float origin[3]);
    // 0x00279C14: an entry of "Objs" of the actor `actor`, whose "ID" is at `place` of the game's table, checked against the
    // save and, if it belongs there now, kept for its room or handed on to be made. Without `firstRoom` (the stage has no
    // room 0) an entry that names no room is given the room 0.
    static void readObject(Object0070C8E0& map, const ByamlIter& entry, int32_t actor, int32_t place, bool firstRoom,
                           const float origin[3]);

    void setEntrance(int16_t number, const StageEntrance& entrance);   // 0x00276950
    // 0x002767E8: the room of the entry's number set up, its box standing on the entry's place, as big as its scale.
    void setRoom(const Placement& entry);
    void addBlock(StageBlock* block) { blocks.pushBack(block); }   // 0x00276EAC: nothing once there are 0x200
    // 0x0027A3A8: the actors of the entries kept for the room `room` made (from the current stage), and those of the
    // entries that span a floor when their room is on the same one and none with their "UNQ" lives.
    static void makeRoomThings(int16_t room);
    void step();   // 0x002771F4: a frame of each room
    // 0x0053B3E8: the room `place` is in, of those whose box holds it the one whose corner of greatest x and z is nearest,
    // given to `found`; with none, the room Link was last in. Whether it is another than that one.
    bool findRoom(int32_t& found, const float* place) const;
    // 0x00276664: whether a link of the room `number` names the room `room`.
    bool namedBy(int32_t number, int32_t room) const;
    // 0x002766D0: each room and the rooms its links name (by their "UNQ") put in each other's lists. A link to 0 or below
    // ends a room's links, so a room with the "UNQ" 0 cannot be named.
    void joinRooms();
    // 0x002769DC: Link is in the room `number` from now on: the collision and the lights told, that room and those whose links name
    // it woken (StageRoom::wake), its camera area made to forget, and the room noted as seen.
    static void enterRoom(StageObject* stage, int32_t number, int32_t fade);
    // 0x00276D80, before the pictures of the way into the room `number` are made: every room with something in it but that one
    // and those whose links name it given to the render singleton (takeRoom), the last one's meshes left there. False, and
    // nothing done, while a screen capture is shown.
    static bool takeOtherRooms(StageObject* stage, int32_t number);
    // 0x00276ED4, as Link's way into the room he is in is over: every room that is there (+0x3FE) but this one, and those whose
    // links name it, sent off: with `fade` by way of FadeOut, else to Destroy at once. Then the floors of a dungeon, when he is
    // on another, and the interface's map.
    void leaveOtherRooms(bool fade);

    sead::PtrArray<Placement> kept{};     // +0x10: the entries that wait for their room
    void* keptBuffer[kMostKept] = {};     // +0x1C
    sead::ObjArray<Placement> spare;      // +0x61C: room for the records of actors made later (made by load)
    sead::PtrArray<StageBlock> blocks{};  // +0x630
    void* blockBuffer[kMostBlocks] = {};  // +0x63C
    StageEntrance entrances[kEntrances];  // +0xE3C
    StageRoom rooms[kRooms];              // +0x183C
    int32_t roomCount = 0;                // +0x15B3C: one past the highest room given
    int16_t room = -1;                    // +0x15B40: the room Link is in
    int16_t lastRoom = -1;                // +0x15B42: the one before
    int32_t greatestSerial = 0;           // +0x15B44
    int32_t greatestUnique = 0;           // +0x15B48
    StageRails rails;                     // +0x15B4C
    // +0x15B58: a delegate on this object's slot +0x08 (vtable 0x006F48C0; its call is 0x00684B24)
    LineDelegate<StageObject> watcher;
    float highest[3] = {};                // +0x15B68: as the heap had it in the original
};

}  // namespace albw

#endif
