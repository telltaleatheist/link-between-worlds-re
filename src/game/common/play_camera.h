// The camera the player sees a stage through (docs/stages.md, "The play camera"): made once for the play mode, put for a
// stage and for where Link comes in. The binary has no type names; these names are ours.
#ifndef ALBW_GAME_COMMON_PLAY_CAMERA_H
#define ALBW_GAME_COMMON_PLAY_CAMERA_H

#include <cstdint>

#include "game/common/follow_view.h"
#include "game/graphics/render_cameras.h"
#include "game/sead/disposer.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {

struct CameraSubject;

// The numbers a stage's camera goes by (0x28 bytes on the 3DS). The names are of what the ported code does with each.
struct CameraRow {
    float pitch = 0.0f;                                // +0x00: degrees down at what it looks at
    float m04 = 0.0f, m08 = 0.0f, m0C = 0.0f, m10 = 0.0f;
    float m14 = 0.0f;                                  // +0x14: the view's +0x1CC and +0x1DC
    float distance = 0.0f;                             // +0x18
    float m1C = 0.0f;                                  // +0x1C: the view's +0x1D0
    float fov = 0.0f;                                  // +0x20: degrees
    uint8_t steady = 0;                                // +0x24: its height is told from the room's floor, not from Link's
    uint8_t m25 = 0;                                   // +0x25
    int8_t m26 = 0;                                    // +0x26: not 0: a flat Link is seen by `flatOwn`
    uint8_t m27 = 0;                                   // +0x27
};

// The object at 0x00708A50 (0x5B0 bytes on the 3DS), as far as the camera reads it.
struct CameraValues {
    static CameraValues* createInstance(sead::Heap* heap);   // 0x00328114: not ported, stops

    CameraRow now;         // +0x10: the stage's
    CameraRow flatOwn;     // +0x538: for a flat Link, by the stage's own +0x26
    CameraRow flat;        // +0x560: the same in other places
    CameraRow flatField;   // +0x588: the same outdoors (PlayCamera::outdoors)

    static CameraValues* sInstance;   // 0x00708A50
};

// Two shakes laid on the view (vtable 0x006E3498; 0x44 bytes on the 3DS).
struct CameraShakes {
    static constexpr uint32_t k3dsSize = 0x44;
    struct Shake {                              // 0x18 bytes
        uint32_t m00 = 0, m04 = 0, m08 = 0, m0C = 0;
        uint16_t m10 = 0, m12 = 0;              // +0x10
        float m14 = 0.0f;                       // +0x14
    };
    explicit CameraShakes(uint32_t address3ds);   // 0x00351CF8
    void stop();                                  // 0x00351C7C

    sead::IDisposer disposer;   // +0x00
    uint8_t m10 = 0;            // +0x10
    Shake shakes[2];            // +0x14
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

    explicit CameraStates(uint32_t address3ds);   // 0x001E8DA8
    CameraStates(const CameraStates&) = delete;
    CameraStates& operator=(const CameraStates&) = delete;

    // 0x001E89AC: every view left, the one under it taken up again each time.
    void leaveAll();
    // 0x001E81A8: every view left, then a new one that follows Link, and `pose` where it stands.
    void restart(CameraPose& pose, uint32_t yaw, const CameraSubject& subject);

    sead::IDisposer disposer;       // +0x000
    int32_t nextId = 1;             // +0x010
    alignas(FollowView) unsigned char viewMemory[kMost][sizeof(FollowView)] = {};   // +0x014: 0x2D0 bytes each
    Ring<FollowView> views;         // +0xE24
    FollowView* current = nullptr;  // +0xE34
    CameraPose poses[4];            // +0xE38
    Ring<CameraPose> poseRing;      // +0xEA8
    float vectors[4][3] = {};       // +0xEB8
    Ring<float[3]> vectorRing;      // +0xEE8
    uint8_t mEF8 = 0;               // +0xEF8: the place is of the kind 7 or 0x25
    int32_t mEFC = 0;               // +0xEFC: -1 once started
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

    sead::IDisposer disposer;                    // +0x000
    display::PerspectiveProjection projection;   // +0x010
    CameraPose pose;                             // +0x0C8
    float distance = 0.0f;                       // +0x0E4: from the eye to the target
    float fov = 0.0f;                            // +0x0E8: degrees
    CameraPose from;                             // +0x0EC
    int32_t m108 = 0;                            // +0x108
    int32_t m10C = -1;                           // +0x10C
    int32_t m110 = 0;                            // +0x110
    display::LookAtCamera lookAt;                // +0x114
    float eye[3];                                // +0x16C
    float target[3];                             // +0x178
    CameraShakes* shakes;                        // +0x184
    uint32_t m188[4] = {};                       // +0x188
    struct Wanted {
        float m14 = 0.0f, m1C = 0.0f;            // the row's
        int32_t m26 = 0;                         // the row's
    };
    Wanted used;                                 // +0x198: `wanted`, as it was when last measured
    uint32_t m1A4[2] = {};                       // +0x1A4
    uint8_t started = 0;                         // +0x1AC
    float poseEye[3];                            // +0x1B0
    float poseTarget[3];                         // +0x1BC
    CameraStates* states;                        // +0x1C8
    Wanted wanted;                               // +0x1CC
    const CameraRow* row = nullptr;              // +0x1D8
    float m1DC = 0.0f;                           // +0x1DC: the row's +0x14
    int32_t m1E0 = 0;                            // +0x1E0
    float m1E4[2] = {}, m1EC[2] = {};            // +0x1E4, +0x1EC
    int32_t flat = 0;                            // +0x1F4: 2 while Link is flat, 1 once he no longer is, 0 before

private:
    CameraView(uint32_t address3ds, float aspect);   // 0x00121C24 on
    void measure();       // 0x001215C0
    void takePose();      // inlined: the eye and target the pose has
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
    // 0x004ED868: the place is of the kind 0, 1 or 0x20 (Object00709DF8's +0x18).
    static bool outdoors();

    sead::SingletonDisposer<PlayCamera> singletonDisposer;   // +0x00
    const CameraRow* row = nullptr;   // +0x10
    CameraView* view;                 // +0x18
    float m1C[12], m4C[12];           // +0x1C, +0x4C
    int32_t m7C = 0;                  // +0x7C
    float distanceMore = 0.0f;        // +0x80: added to the row's distance
    float m84 = 0.0f;                 // +0x84
    uint8_t m88 = 0;                  // +0x88: +0x84 is not 0
    int32_t m8C = 0, m90 = 0;         // +0x8C
    uint8_t m94 = 0;                  // +0x94
    uint8_t free95 = 0;               // +0x95: not 0: the row's `steady` does not count
    uint8_t m96 = 0, m97 = 0, m98 = 0, m99 = 0;   // +0x96
    int32_t m9C = 0;                  // +0x9C
    uint32_t mA0[8] = {}, mC0[8] = {};   // +0xA0, +0xC0
    uint8_t mE1 = 0, mE2 = 0;         // +0xE1
    CameraPose poseE4;                // +0xE4

    static PlayCamera* sInstance;                                        // 0x00708998
    static sead::SingletonDisposer<PlayCamera>* sSingletonDisposer_;     // 0x0070899C
};

}  // namespace albw

#endif
