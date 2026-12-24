// The camera the player sees a stage through (docs/stages.md, "The play camera"): made once for the play mode, put for a
// stage and for where Link comes in. The binary has no type names; these names are ours.
#ifndef ALBW_GAME_COMMON_PLAY_CAMERA_H
#define ALBW_GAME_COMMON_PLAY_CAMERA_H

#include <cstdint>

#include "game/common/follow_view.h"
#include "game/engine/fading_wave.h"
#include "game/graphics/render_cameras.h"
#include "game/sead/disposer.h"
#include "game/sead/obj_array.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {

class ByamlIter;
struct CameraSubject;

// The numbers a stage's camera goes by (0x28 bytes on the 3DS). The names are of what the ported code does with each.
struct CameraRow {
    static constexpr uint32_t k3dsSize = 0x28;
    static const CameraRow kStandard;   // the nine floats at 0x00708A68, and what every reader sets with them
    // 0x002E1BC4: the list under `key`: its nine floats, or as many as come first, then a standard one for the next; then
    // three bools from there on, false and not passed when it is not one. False, and as it was, with no such list.
    bool read(const ByamlIter& file, const char* key);

    float pitch = 0.0f;                                // +0x00: degrees down at what it looks at
    float m04 = 0.0f, m08 = 0.0f, m0C = 0.0f, m10 = 0.0f;
    float m14 = 0.0f;                                  // +0x14: the depth of its StereoLook
    float distance = 0.0f;                             // +0x18
    float m1C = 0.0f;                                  // +0x1C: its strength
    float fov = 0.0f;                                  // +0x20: degrees
    uint8_t steady = 0;                                // +0x24: its height is told from the room's floor, not from Link's
    uint8_t m25 = 0;                                   // +0x25
    int8_t m26 = 0;                                    // +0x26: not 0: a flat Link is seen by `flatOwn`
    uint8_t m27 = 0;                                   // +0x27: it is the standard one, not the file's
};

// The object at 0x00708A50 (0x5B0 bytes on the 3DS): every stage's numbers, from Byaml/CameraParamStage.byaml.
struct CameraValues {
    static constexpr uint32_t k3dsSize = 0x5B0;

    // 0x00328114: made once in `heap` (the current heap when null); with no room, none.
    static void createInstance(sead::Heap* heap);
    static void deleteSingleton_();   // 0x00328178, past the disposer's check
    CameraValues() = default;         // the tests' own, in no heap
    // 0x003281AC: the three for a flat Link by their keys, then one a row of the object at 0x0070C8E0, by the room's name. One
    // the file has not is the standard one. FIX (A): with no such object, no file, or no room for a kind's the original goes
    // through null.
    CameraValues(sead::Heap* disposerHeap, uint32_t address3ds);

    // 0x003280C4 (world_stage.cpp), as a stage is made ready: `now` is the row of the room the world is in. FIX (A): with no
    // object, no world or no row for the room the original reads through null.
    static void takeStage(CameraValues* self);

    sead::SingletonDisposer<CameraValues> singletonDisposer;   // +0x00 (vtable 0x006EF7CC)
    CameraRow now;         // +0x10: the stage's
    sead::ObjArray<CameraRow> rows[0x40];   // +0x38: by the kind of place and the room's number
    CameraRow flatOwn;     // +0x538: for a flat Link, by the stage's own +0x26
    CameraRow flat;        // +0x560: the same in other places
    CameraRow flatField;   // +0x588: the same outdoors (PlayCamera::outdoors)

    static CameraValues* sInstance;                                        // 0x00708A50
    static sead::SingletonDisposer<CameraValues>* sSingletonDisposer_;     // 0x00708A54
};

// Two shakes laid on the view (vtable 0x006E3498; 0x44 bytes on the 3DS).
struct CameraShakes {
    static constexpr uint32_t k3dsSize = 0x44;
    explicit CameraShakes(uint32_t address3ds);   // 0x00351CF8
    void stop();                                  // 0x00351C7C
    void step();                                  // 0x00351CB0

    sead::IDisposer disposer;   // +0x00
    uint8_t running = 0;        // +0x10: bit 0 the first, bit 1 the second
    FadingWave upDown, sideways;   // +0x14, +0x2C
};

// The views the camera has gone through, the newest one used (vtable 0x006D2468; 0xF0C bytes on the 3DS).
struct CameraStates {
    static constexpr uint32_t k3dsSize = 0xF0C;
    static constexpr int32_t kMost = 5;

    // A ring of the memory in front of it.
    template <class T>
    struct Ring {
        T* buffer = nullptr;
        int32_t most = 0;
        int32_t start = 0;
        int32_t count = 0;
        // `i` past the start, one turn at most taken off.
        T* at(int32_t i) const {
            i += start;
            return buffer + (i >= most ? i - most : i);
        }
    };

    // The memory of one view, of any kind.
    struct Slot {
        CameraState* view() { return reinterpret_cast<CameraState*>(bytes); }
        alignas(FollowView) unsigned char bytes[sizeof(FollowView)];
    };
    static_assert(sizeof(PlacedView) <= sizeof(FollowView), "every kind of view goes in a slot");

    explicit CameraStates(uint32_t address3ds);   // 0x001E8DA8
    CameraStates(const CameraStates&) = delete;
    CameraStates& operator=(const CameraStates&) = delete;

    // 0x001E89AC: every view left, the one under it taken up again each time.
    void leaveAll();
    // 0x001E81A8: every view left, then a new one that follows Link, and `pose` where it stands.
    void restart(CameraPose& pose, uint32_t yaw, const CameraSubject& subject);

    // 0x001E8C8C: the current view's step, then its own StereoLook into `look` when it is one of a place.
    void step(CameraPose& pose, StereoLook& look, const CameraSubject& subject);

    // 0x001E804C: a view of one place laid over the current one, whose pose and StereoLook are kept; `handle` is given its
    // number. False, with nothing changed, when four are kept already. The rest is for PlacedView.
    bool push(int32_t& handle, const CameraPose& pose, const float place[3], const PlacedLook& look, const StereoLook& wanted,
              float& depth, int32_t pitchMore, float away, float more);
    // 0x001E8270: the view with that number looks at `place` from here on; false when it is gone or is of another kind.
    bool change(int32_t handle, const float place[3], const PlacedLook& look);
    // 0x001E8660: the view with that number left, and the one now on top taken up again. `newest`: it was on top. False
    // when there is none; `handle` is 0 after either.
    bool leave(bool& newest, int32_t& handle);
    // 0x001E8B28: every view that follows Link given 0.0 at its +0x108.
    void clear108();
    // 0x001E8A78: every view that follows Link turned as he goes flat on a wall, or off it.
    void turnFlat();
    // 0x00530780: the pose and StereoLook kept last; false with none.
    bool last(CameraPose& pose, StereoLook& look) const;

    sead::IDisposer disposer;       // +0x000
    int32_t nextId = 1;             // +0x010
    Slot slots[kMost] = {};         // +0x014: 0x2D0 bytes each
    Ring<Slot> views;               // +0xE24
    CameraState* current = nullptr; // +0xE34
    CameraPose poses[4];            // +0xE38
    Ring<CameraPose> poseRing;      // +0xEA8
    StereoLook looks[4];            // +0xEB8
    Ring<StereoLook> lookRing;      // +0xEE8
    uint8_t mEF8 = 0;               // +0xEF8: the place is of the kind 7 or 0x25
    int32_t fromLeft = 0;           // +0xEFC: the frames `from` is still given to the current view; -1 once started
    float from[3] = {};             // +0xF00: what the camera looked at when a view was left
};

// What the picture is taken with (vtable 0x006C57FC over 0x006C57EC; 0x1F8 bytes on the 3DS).
struct CameraView {
    static constexpr uint32_t k3dsSize = 0x1F8;
    explicit CameraView(uint32_t address3ds);   // 0x001222A0, over 0x00121C24
    CameraView(const CameraView&) = delete;
    CameraView& operator=(const CameraView&) = delete;

    // 0x00121DF8: started for a stage with its numbers, and given to the top screen's camera set.
    void place(const CameraSubject& subject, uint32_t yaw, const CameraRow* row);
    // 0x001214F4: the shakes stopped, the states started over, the eye and target where they put them.
    void start(const CameraSubject& subject, uint32_t yaw);
    void setFlat(int32_t flat);   // 0x0012217C
    // 0x0012219C: a frame: the depth of its 3D on its way to the row's, the view moved, and all that given to the picture.
    void step(const CameraSubject& subject);

    // 0x00120FBC: `place` looked at from here on, the camera on its way there for `frames` in the way `mode` (+0x108);
    // `handle` is given the view's number. False when no more views can be laid over each other. `limits`: how far in x and
    // in z the room's camera area may move the camera before the place is moved as far; with both below 0 it isn't asked.
    bool lookTo(int32_t& handle, const float place[3], const PlacedLook& look, int32_t frames, int32_t mode, const float limits[3]);
    // 0x001E8268, which runs on into the states' change: that view now looks at `place`.
    bool lookOn(int32_t handle, const float place[3], const PlacedLook& look);
    void turnFlat();         // 0x001E8A70: CameraStates::turnFlat
    void clearStates108();   // 0x001E8B20: CameraStates::clear108
    // 0x001E8C44 (falling into 0x001E8C4C; place_request.cpp): the current view's CameraState::flatLook.
    void flatLook(float place[3], int32_t& turn) const;
    // 0x001212EC: that view let go of, the camera on its way back for `frames`, or there at once with 0.
    bool lookAway(int32_t& handle, int32_t frames, int32_t mode);

    sead::IDisposer disposer;                    // +0x000
    display::PerspectiveProjection projection;   // +0x010
    CameraPose pose;                             // +0x0C8
    float distance = 0.0f;                       // +0x0E4: from the eye to the target, without the shakes
    float fov = 0.0f;                            // +0x0E8: degrees
    CameraPose from;                             // +0x0EC
    // The change from one view to another: 0 for a slow start and end from wherever it is, 1 for a straight line from
    // `from`; the frames left of it, below 0 when there is none; and how many it takes.
    int32_t m108 = 0;                            // +0x108
    int32_t m10C = -1;                           // +0x10C
    int32_t m110 = 0;                            // +0x110
    display::LookAtCamera lookAt;                // +0x114
    float eye[3];                                // +0x16C: with the shakes
    float target[3];                             // +0x178
    CameraShakes* shakes;                        // +0x184
    int32_t keep = 0;                            // +0x188: bit 0: the pose's eye stays; else bit 1: its target
    StereoLook fromLook;                         // +0x18C: with `from`
    StereoLook used;                             // +0x198: what the picture has of `wanted`
    uint32_t pitch = 0, yaw = 0;                 // +0x1A4: where the eye is from the target
    uint8_t started = 0;                         // +0x1AC: until a stage's fade in is over
    float poseEye[3];                            // +0x1B0: the eye and target on their way to the pose's, without
    float poseTarget[3];                         // +0x1BC: the shakes
    CameraStates* states;                        // +0x1C8
    StereoLook wanted;                           // +0x1CC
    const CameraRow* row = nullptr;              // +0x1D8
    float m1DC = 0.0f;                           // +0x1DC: the row's +0x14, where `wanted`'s depth goes
    int32_t m1E0 = 0;                            // +0x1E0: in how many frames
    float m1E4[2] = {}, m1EC[2] = {};            // +0x1E4, +0x1EC
    int32_t flat = 0;                            // +0x1F4: 2 while Link is flat, 1 once he no longer is, 0 before

private:
    CameraView(uint32_t address3ds, float aspect);   // 0x00121C24 on
    void move(const CameraSubject& subject);   // 0x00121634
    void keepBehind(const float before[3]);    // its part from 0x00121680
    void change();                             // its part from 0x00121798
    void shake();                              // its part from 0x00121AF0
    void measure();       // 0x001215C0
    void takePose();      // inlined: the eye and target the pose has
    void leaveFrom();     // inlined: `from` is where the camera now is
    void show() const;    // 0x0013080C and 0x0012FD38 on the render singleton
};

// The object at 0x00708998 (0x100 bytes on the 3DS).
class PlayCamera {
public:
    static constexpr uint32_t k3dsSize = 0x100;

    static PlayCamera* createInstance(sead::Heap* heap);   // 0x004ED408
    static void deleteSingleton_();                        // 0x004ED47C, past the disposer's check

    PlayCamera(sead::Heap* heap, uint32_t address3ds);   // 0x004ED898
    PlayCamera(const PlayCamera&) = delete;
    PlayCamera& operator=(const PlayCamera&) = delete;

    void placeForStage();   // 0x004ED2F4: for the stage Link has just come into
    void setBack();         // 0x004ED394: what is laid on the stage's own numbers taken off
    void step();            // 0x004ED740: a frame, with the picture and the sound told
    // 0x004ED868: the place is of the kind 0, 1 or 0x20 (Object00709DF8's +0x18).
    static bool outdoors();
    // 0x00589050 (camera_tags.cpp): the offset of the first area of mC0's that `at` is in; false and none when it is in none.
    bool areaOffset(float out[3], const float at[3]) const;
    // 0x00588F20, which runs on into 0x00588F28 (follow_lead.cpp): the sides `at` is past in the picture, 1 being its edge:
    // bit 0 over `up`, 1 under it, 2 left of `across`, 3 right of it.
    static uint32_t sidesPast(const float at[3], float across, float up);
    static uint32_t sidesPast(const float at[3], float both) { return sidesPast(at, both, both); }
    // 0x00588FD4 (place_request.cpp): how the camera looks now, as a look at a place: its offset and last words left. FIX (A): with
    // no camera or no view the original reads through null.
    static void tellLook(const PlayCamera* camera, PlacedLook& look);

    sead::SingletonDisposer<PlayCamera> singletonDisposer;   // +0x00
    const CameraRow* row = nullptr;   // +0x10
    CameraView* view;                 // +0x18
    float m1C[12], m4C[12];           // +0x1C: where it stands and how it is turned; +0x4C
    int32_t m7C = 0;                  // +0x7C
    float distanceMore = 0.0f;        // +0x80: added to the row's distance
    // What is laid on for one frame, and beside each what it was in the last and whether it was in either.
    float m84 = 0.0f;                 // +0x84: the last distanceMore
    uint8_t m88 = 0;                  // +0x88
    int32_t m8C = 0, m90 = 0;         // +0x8C, the last +0x90
    uint8_t m94 = 0;                  // +0x94
    uint8_t free95 = 0;               // +0x95: not 0: the row's `steady` does not count
    uint8_t m96 = 0, m97 = 0;         // +0x96: the last, +0x97
    uint8_t m98 = 0, m99 = 0;         // +0x98
    int32_t m9C = 0;                  // +0x9C
    uint32_t mA0[8] = {};             // +0xA0
    uint32_t mC0[8] = {};             // +0xC0: the numbers of the AreaCameraOffset actors, up to the first 0
    uint8_t mE1 = 0, mE2 = 0;         // +0xE1
    CameraPose poseE4;                // +0xE4

    static PlayCamera* sInstance;                                        // 0x00708998
    static sead::SingletonDisposer<PlayCamera>* sSingletonDisposer_;     // 0x0070899C
};

}  // namespace albw

#endif
