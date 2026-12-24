// The object at 0x00709D28: where every collider is, and who is told when a shape is tried against them (docs/stages.md,
// "Shapes, colliders and who touches whom").
#ifndef ALBW_GAME_COLLISION_COLLISION_MGR_H
#define ALBW_GAME_COLLISION_COLLISION_MGR_H

#include <cstdint>
#include <optional>

#include "game/collision/collider.h"
#include "game/collision/collision_file.h"
#include "game/collision/line.h"
#include "game/collision/room_lists.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/singleton.h"

namespace albw {

class StageObject;
struct ActorReaction;

// A shape tried against the lists (0x24 bytes on the 3DS; 0x004331A0). Both listeners are told of the target.
struct CollisionQuery {
    float* place = nullptr;        // +0x00: moved out of what it touches; null and nothing is
    LineListener* listener = nullptr;   // +0x04: the last told; the place is pushed when it counts
    LineListener* first = nullptr;      // +0x08: told before the target's own: when it doesn't count, the target isn't touched
    uint32_t number = 0;           // +0x0C: whose it is: that actor's own are passed over
    int16_t room = -1;             // +0x10
    uint32_t m14 = 0xFF;           // +0x14
    const ActorReaction* reaction = nullptr;   // +0x18: how it takes hits; null: the first target near it puts its actor's here
    Shape* shape = nullptr;        // +0x1C
    uint8_t m20 = 0;               // +0x20: a push is times the target's +0x3C
};

// What answers for itself when a shape is tried (vtable 0x006ED898; 0x64 bytes on the 3DS).
class CollisionTarget : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x64;
    explicit CollisionTarget(uint32_t address3ds);   // 0x004EE484: it joins the current heap
    CollisionTarget() : IDisposer(nullptr, HeapNullOption::NoHeap, 0) {}   // the tests' own, in no heap
    ~CollisionTarget() override;                     // 0x004EE540: out of its two lists

    // 0x004EDEA0: whose it is, and that actor's room when there is such an actor.
    void setActor(uint32_t number);
    // 0x00435BE8, on its part at +0x20: it hurts as `reaction` says.
    void takeReaction(const ActorReaction& reaction);

    // +0x10 (0x004EDD4C): whether the query's shape touches it, those who listen told. `push` (null when the query has no place)
    // takes how far out of it the place is moved: two vectors, both added.
    virtual bool touchedBy(float push[6], CollisionQuery& query);
    // +0x18 (0x004EDEDC): whether the two shapes touch, by shapesTouch. `answer`, when not null, is its.
    virtual bool meets(LineAnswer* answer, const CollisionQuery& query) const;

    Shape* shape = nullptr;   // +0x10: what is touched
    uint32_t number = 0;     // +0x14: its actor's
    uint16_t room = 0xFF;    // +0x18: its actor's
    LineListener* listener = nullptr;   // +0x1C: told of who touches it; when it doesn't count, it isn't touched
    HitInfo hit{0, 0x1F, -1, 0, {}, 0, 0xFFFF, 1.0f};   // +0x20
    float m38 = 0.0f;        // +0x38: told to all (LineAnswer::part)
    float m3C = 1.0f;        // +0x3C: how much of a push is taken by one that asks with CollisionQuery::m20
    sead::TListMember<CollisionTarget> node{this};    // +0x40: in a list of the manager's or a room's
    sead::TListMember<CollisionTarget> node50{this};  // +0x50
    uint8_t m60 = 0;         // +0x60
    uint8_t on = 1;          // +0x61

private:
    bool takes(CollisionQuery& query) const;                                       // 0x00589DFC: whether the asker may be hit by it at all
    bool tell(float push[6], LineAnswer* answer, const CollisionQuery& query);     // 0x004EDEFC
};

class CollisionMgr {
public:
    static constexpr uint32_t k3dsSize = 0xBFA8;
    static constexpr uint32_t kCells = 26 * 26;
    static constexpr uint32_t kLayers = 6;
    static constexpr uint32_t kTargetLists = 15;

    static CollisionMgr* sInstance;                                    // 0x00709D28
    static sead::SingletonDisposer<CollisionMgr>* sSingletonDisposer_;   // 0x00709D2C
    // 0x004A90B8: made once in `heap` (the current heap when null); with no room, null.
    static void createInstance(sead::Heap* heap);
    static void deleteSingleton_();   // 0x004A99AC, the disposer's destructor (vtable 0x006F7FF0) past its check

    CollisionMgr() = default;   // the tests' own, in no heap, with no loader
    CollisionMgr(sead::Heap* disposerHeap, uint32_t address3ds);   // 0x004AB348, after the disposer

    // 0x004AB3EC, the rest of its constructor: what is needed to go flat along walls made ready (wall_shapes.h), and the loader of ".kcl"
    // files made and told to the resource manager. 0x004A99E0, in its destructor: that loader gone.
    void makeLoader();
    void dropLoader() { loader.reset(); }

    // 0x004A9948: `target` put last in the list `i` (15 or more: the first) of every room, out of the one it was in.
    void addTarget(CollisionTarget& target, uint32_t i);
    // 0x004A8BFC: `target`, its shape taken as standing still, put last in the list `i` (15 or more: the first) of its room (its actor's, or Link's
    // when that has none; none of its own: 0xFF), or of every room when Link is in none. 0x004A9120: a target out of both its lists; the manager it
    // is given is not looked at.
    static void addTargetToRoom(CollisionMgr* mgr, CollisionTarget& target, uint32_t i);
    static void removeTarget(CollisionTarget& target);

    // 0x004A8610: the room Link is now in, and those whose links name it, put last in the list at +0xBF3C, each unless it is in it.
    static void addRooms(CollisionMgr* mgr, StageObject& stage);

    // 0x004A872C: a stage is made: what every room shares goes in the list at +0xBF3C, before any room, unless it is in it; then addRooms,
    // when Link is in a room.
    static void startRooms(CollisionMgr* mgr, StageObject& stage);

    // 0x004A879C: a collider put in the list `layer` (6 or more: the first) of the cell its shape stands in. One whose box is
    // more than 2 wide or deep goes to its whole room's (addToRoom).
    static void add(CollisionMgr* mgr, Collider& collider, uint32_t layer);
    // 0x004A7F00: its shapes taken as standing still, it goes in the list `layer` of its room, or of every room when its own
    // is below 0.
    static void addToRoom(CollisionMgr* mgr, Collider& collider, uint32_t layer);
    // 0x004A9510: the same, put first in the list, so asked before all that is in it.
    static void addToRoomFirst(CollisionMgr* mgr, Collider& collider, uint32_t layer);
    // 0x004A8304: a collider taken out of the list it is in, if any. The manager it is given is not looked at.
    static void remove(Collider& collider);
    // 0x00581A18: the cell of a place in a room: 2 by 2 each, 26 by 26 of them about the room's middle; a place outside takes
    // the nearest.
    static uint32_t cellOf(const float place[3], int32_t room);

    // Inlined in all that asks of one room: the room of the actor `number`, or the one Link is in when it has none (below 0: none). `atMap` and
    // `atStage`: where the original reads through null without a stage.
    static int32_t roomOf(uint32_t number, uint32_t atMap, uint32_t atStage);

    // 0x004A8F40: each target there is in the room of the query's actor (Link's when that has none) and in every room, in the
    // lists `mask` has a bit for, asked whether the query's shape touches it, until one ends the asking (`stop`). Whether
    // any did; then the query's place is moved.
    static bool query(CollisionMgr* mgr, CollisionQuery& query, uint32_t mask);
    // 0x004A9640: the same in every room that is asked (mBF3C). Those of every room are asked once more for each of these.
    static bool queryRooms(CollisionMgr* mgr, CollisionQuery& query, uint32_t mask);
    // 0x004A9BDC: a ball as wide as the query's (a ball, or an upright cylinder; any other shape's is a point) goes from where its shape was to where
    // it is, a radius at a time, and asks at each step as `query` does, until one is touched. A way longer than 3 is not gone: the shape asks where
    // it is. FIX (A): a way that never ends, a point's, stops.
    static bool queryAlong(CollisionMgr* mgr, CollisionQuery& query, uint32_t mask);

    // 0x004A8030: each collider in the lists `layers` has a bit for asked whether the line meets it, until one ends the asking (`stop`): those of
    // the rooms that are asked, then of the squares about the line. Whether any was met; then the query's place is moved.
    static bool line(CollisionMgr* mgr, const LineQuery& query, uint32_t layers);

    // In moved_ball.cpp. 0x004A7620: a ball goes its way, longer than `least` of its radii but no more than `most` in steps, else in one go, and
    // each collider in the lists `layers` has a bit for is asked whether it meets it, from the layer 5 down. Whether one does; then the query's
    // place is moved out. The steps end at the first that meets something. The query's +0x24 is made how long the way is.
    static bool ball(CollisionMgr* mgr, LineQuery& query, uint32_t layers, float least, float most);
    // 0x004A9F98: the same with the lists of one room, the query's +0x10, in place of those of every room Link has been near; 0xFF: its actor's
    // room, or the one Link is in. With no room it is the other, from 2 to 4 radii in steps.
    static bool ballInRoom(CollisionMgr* mgr, LineQuery& query, uint32_t layers, float least, float most);

    // Lists of colliders that are asked one after the other.
    struct CellLists {
        static constexpr int32_t kMost = 100;
        int32_t count = 0;                     // +0x00
        const sead::ListImpl* lists[kMost];    // +0x08
    };
    static CellLists sLineCells;               // 0x007342FC: the line's, once made: one that is asked within another writes over them
    static Collider* sAsked;                   // 0x00709D30: the collider that is asked now
    // 0x004A97F8: the lists `layer` (6 or more: the first) of the squares about a line in the room Link is in, put last in `out`, 99 at most.
    static void gatherCells(CollisionMgr* mgr, const float from[3], const float to[3], CellLists& out, uint32_t layer);

    sead::SingletonDisposer<CollisionMgr> singletonDisposer;   // +0x00
    sead::ListImpl targets[kTargetLists];      // +0x10: those of every room
    sead::ListImpl everywhere[kLayers];        // +0xC4: the colliders of every room
    int32_t m10C = -1;                         // +0x10C
    uint8_t m110 = 0;                          // +0x110
    RoomLists node114{everywhere, targets};   // +0x114: the place of what every room shares in the list at +0xBF3C, as a room's node504
    sead::ListImpl cells[kCells][kLayers];     // +0x11C
    sead::ListImpl mBF3C;                      // +0xBF3C: whose lists are asked: every room's own (node114), then those Link has been near (StageRoom::node504)
    int32_t mBF48 = 0x104;                     // +0xBF48: how far such a node lies past the lists of its room
    uint8_t stop = 0;                          // +0xBF4C: set by a target that is asked: no more are
    uint8_t mBF4D = 0;                         // +0xBF4D
    std::optional<CollisionFileFactory> loader;   // +0xBF50
    static CollisionFileFactory* sLoader;      // 0x00709D34: the last one made, even once it is gone

    // The list `i` (15 or more: the first) of every room, or that of a room and then of every room.
    bool askEverywhere(float push[6], uint32_t i, CollisionQuery& query);                          // 0x004A9ADC
    bool askRoom(const sead::ListImpl* lists, float push[6], uint32_t i, CollisionQuery& query);   // 0x004A99FC

private:
    bool ask(const sead::ListImpl& list, float push[6], CollisionQuery& query);
    bool askLine(const sead::ListImpl& list, float push[6], const LineQuery& query);
};

}  // namespace albw

#endif
