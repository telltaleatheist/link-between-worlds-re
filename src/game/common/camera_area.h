// The camera's limit areas: where the camera may go in each room of a stage (docs/stages.md, "The rooms' camera areas").
// A room whose entry names no rail has a box, one with rails the shape its rails give. The binary has no type names;
// these names are ours.
#ifndef ALBW_GAME_COMMON_CAMERA_AREA_H
#define ALBW_GAME_COMMON_CAMERA_AREA_H

#include <cstdint>

#include "game/sead/method_tree.h"
#include "game/sead/obj_array.h"
#include "game/sead/ptr_array.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
class NamedResource;
}  // namespace sead

namespace albw {

struct RailPoint;
struct StageRoom;
class StageRails;

// An area of one room (its first 0x10 bytes on the 3DS).
class CameraArea {
public:
    // The classes the run-time type check tells apart (each a type record of the original's).
    enum class Class { Area /* 0x00726684 */, Box /* 0x00726E0C */, Path /* 0x00726E14 */, Ring /* 0x00726F9C */ };

    CameraArea(int32_t kind_, int32_t unique_) : kind(kind_), unique(unique_) {}
    CameraArea(const CameraArea&) = delete;
    CameraArea& operator=(const CameraArea&) = delete;

    // Slot +0x00: whether the area is of the class `c` or of one made from it.
    virtual bool isClass(Class c) const = 0;
    // Slot +0x08: what it remembers of the camera's last place forgotten.
    virtual void forget() {}   // 0x0029FAA4
    // Slot +0x0C: `push` gets what brings `place` back into the area added to it. `followed` is the place the camera looks
    // after, which only a path reads.
    virtual void hold(float push[3], const float place[3], const float followed[3]) = 0;
    // Slot +0x10: the same for a camera that goes from `from` to `to`; a ring's own puts in `push` how far it may go.
    virtual void holdMove(float push[3], const float to[3], const float followed[3], const float from[3]);   // 0x0029FAA8

    int32_t kind;                // +0x04: 0 a box, 1 a ring, 2 a path
    int32_t unique;              // +0x08: its room's "UNQ"
    StageRoom* room = nullptr;   // +0x0C: set when the area is given to its room (0x0016E9D4)

protected:
    ~CameraArea() = default;
};

// A box (vtable 0x006E5F14; 0x28 bytes on the 3DS).
class CameraBox final : public CameraArea {
public:
    static constexpr uint32_t k3dsSize = 0x28;
    explicit CameraBox(int32_t unique_) : CameraArea(0, unique_) {}
    bool isClass(Class c) const override;   // 0x0055A10C
    // 0x0037DC1C: along x and z only, against the room's middle.
    void hold(float push[3], const float place[3], const float followed[3]) override;

    float min[3] = {};   // +0x10
    float max[3] = {};   // +0x1C
};

// A closed shape around the room, its rails' points in order (vtable 0x006E820C; 0x2C bytes on the 3DS).
class CameraRing final : public CameraArea {
public:
    static constexpr uint32_t k3dsSize = 0x2C;

    // From a point to the next (0x24 bytes on the 3DS). Its direction and normal lie flat.
    struct Edge {
        static constexpr uint32_t k3dsSize = 0x24;
        const RailPoint* point = nullptr;   // +0x00: where it starts
        float normal[3] = {};               // +0x04: up x its direction
        float distance = 0.0f;              // +0x10: how far along the normal it lies
        float direction[3] = {};            // +0x14
        float length = 0.0f;                // +0x20
    };

    // 0x003A1FB0: the edges of all the room's rails, one rail after another.
    CameraRing(const StageRoom& of, const StageRails& rails);
    bool isClass(Class c) const override;   // 0x0055D970
    void forget() override;                 // 0x003A16D0
    void hold(float push[3], const float place[3], const float followed[3]) override;   // 0x003A11D0
    void holdMove(float push[3], const float to[3], const float followed[3], const float from[3]) override;   // 0x003A16F0

    int32_t edgeCount = 0;    // +0x10
    int32_t edgeMost = 0;     // +0x14
    Edge* edges = nullptr;    // +0x18
    float last[3] = {};       // +0x1C: where the last place held was brought to, and a tenth further
    uint8_t fresh = 1;        // +0x28: no place was held yet
    // +0x29: 1 when at least half of the edges turn to the side where the cross product is below 0 (none: 0)
    uint8_t turned = 0;
};

// A stretch of a path from one point to one after it (0x4C bytes on the 3DS). As a tree's node it has the stretches that
// go on from it as its children, and those from the same point beside it.
struct CameraSegment : sead::TTreeNode<CameraSegment*> {
    static constexpr uint32_t k3dsSize = 0x4C;
    // Inlined at 0x0037DD60.
    CameraSegment(const RailPoint& from_, const RailPoint& to_);

    const RailPoint* from;    // +0x14
    const RailPoint* to;      // +0x18
    float fromXz[2];          // +0x1C
    float toXz[2];            // +0x24
    float direction[3];       // +0x2C: flat
    float normal[3];          // +0x38: up x the direction
    float length;             // +0x44
    float inverseLength;      // +0x48
};

// A path the camera keeps to, open and with branches (vtable 0x006E5F34; 0x44 bytes on the 3DS).
class CameraPath final : public CameraArea {
public:
    static constexpr uint32_t k3dsSize = 0x44;
    // 0x0037E190: the stretches from each of the room's rails' first point on, then their tree.
    CameraPath(const StageRoom& of, const StageRails& rails);
    bool isClass(Class c) const override;   // 0x0055A1C0
    void forget() override;                 // 0x0037E16C
    void hold(float push[3], const float place[3], const float followed[3]) override;   // 0x0037DE88

    sead::PtrArray<CameraSegment> segments{};   // +0x10
    CameraSegment* current = nullptr;           // +0x1C: the stretch nearest what is followed
    float along = 0.0f;                         // +0x20: how far along it, 0 to 1
    float m24;                                  // +0x24: FLT_MAX
    float held[3] = {};                         // +0x28: where the camera was put
    float m34 = 0.0f;                           // +0x34
    sead::PtrArray<CameraSegment> roots{};      // +0x38: those that nothing goes on to and that come first from their point

private:
    // 0x0037DCFC: the stretch between the two made, unless there is one, then those after it.
    void addSegments(const RailPoint& from, const RailPoint* to);
    void joinSegments();
};

// The object at 0x00708974 (0x228 bytes on the 3DS): the areas of the stage the game is in, and the file of boxes made by
// hand for some rooms.
class CameraAreas {
public:
    static constexpr uint32_t k3dsSize = 0x228;
    static constexpr int kMost = 0x40;

    // A place in the list, which holds an area made apart.
    struct Slot {
        static constexpr uint32_t k3dsSize = 4;
        CameraArea* area = nullptr;
    };

    static CameraAreas* sInstance;                                    // 0x00708974
    static sead::SingletonDisposer<CameraAreas>* sSingletonDisposer_;   // 0x00708978
    // 0x003947D0: made once in `heap` (the current heap when null); with no room, null.
    static CameraAreas* createInstance(sead::Heap* heap);
    // 0x00394B90, the disposer's destructor (vtable 0x006EF828) past its check: the instance let go.
    static void deleteSingleton_();

    // 0x00394D28, after the disposer: the list made, and World/Byaml/CameraLimitArea.byaml loaded from the current heap.
    CameraAreas(sead::Heap* disposerHeap, uint32_t address3ds);

    // 0x00394834: the room's area made and kept. With no rail: the box the file gives the room, found by the stage's name
    // and the room's "UNQ", or one of 5000 each way.
    CameraArea* makeArea(const StageRoom& of, const StageRails& rails);
    // 0x00394BC4: from the room's rails, a ring when one of them is a ring, else a path; in the place of the room's area
    // when it has one.
    CameraArea* makeRailArea(const StageRoom& of, const StageRails& rails);
    // 0x00394794: every place free again. The areas' memory goes with the stage's heap.
    void clear();

    sead::SingletonDisposer<CameraAreas> singletonDisposer;   // +0x00
    sead::FixedObjArray<Slot, kMost> slots;                   // +0x10
    const sead::NamedResource* file = nullptr;                // +0x224

private:
    Slot* addSlot();
    bool makeFileBox(CameraBox*& made, const StageRoom& of) const;
};

}  // namespace albw

#endif
