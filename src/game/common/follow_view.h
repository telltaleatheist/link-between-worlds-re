// The views the play camera goes through (docs/stages.md, "The play camera"): the one that follows Link, as far as
// putting it for a stage and taking it up again go (how it follows him each frame, 0x0034F96C, is not ported), and one
// that looks at one place. The binary has no type names; these names are ours.
#ifndef ALBW_GAME_COMMON_FOLLOW_VIEW_H
#define ALBW_GAME_COMMON_FOLLOW_VIEW_H

#include <cfloat>
#include <cstdint>

#include "game/sead/delegate.h"

namespace albw {

struct CameraContact;   // what 0x0034F760 and 0x003516F4 are given
struct CameraRow;
struct CameraSubject;

// Where a camera stands (0x1C bytes on the 3DS).
struct CameraPose {
    float eye[3] = {0.0f, 0.0f, 1.0f};      // +0x00
    float target[3] = {0.0f, 0.0f, 0.0f};   // +0x0C
    float fov = 25.0f;                      // +0x18: degrees
};

// How the 3D picture is made for a view.
struct StereoLook {
    float depth = 0.0f;      // +0x00: where the two eyes' pictures meet, from the camera
    float strength = 0.0f;   // +0x04
    int32_t m08 = 0;         // +0x08
};

// How one place is looked at (0x2C bytes on the 3DS).
struct PlacedLook {
    float fov = 0.0f;        // +0x00: degrees
    uint32_t pitch = 0;      // +0x04
    uint32_t yaw = 0;        // +0x08
    float distance = 0.0f;   // +0x0C
    StereoLook stereo;       // +0x10: with its m08 not 0, distance and depth are counted from the view before
    float offset[3] = {};    // +0x1C: added to the target, turned with the view
    uint16_t m28 = 0, m2A = 0;   // +0x28
};
static_assert(sizeof(PlacedLook) == 0x2C, "as on the 3DS");

// 0x004D7FBC: the place `distance` from `at`, up by `pitch` and round by `yaw` (a full turn is 2^32).
void placeAround(float out[3], const float at[3], uint32_t pitch, uint32_t yaw, float distance);
// 0x004D838C: `v` brought nearer to `goal` by `ratio` of the way, `least` at least and `most` at most; whether it is there.
bool approach(float v[3], const float goal[3], float ratio, float least, float most);

// A view (vtable 0x006D70D8, 0x20 bytes on the 3DS).
class CameraState {
public:
    explicit CameraState(int32_t id_) : id(id_) {}   // 0x00261574
    CameraState(const CameraState&) = delete;
    CameraState& operator=(const CameraState&) = delete;

    virtual void leave() {}      // slot +0x08: 0x002615B8 (0x00351BEC runs on into it)
    // Slot +0x10: where it stands this frame. The base's (0x00261564) forgets +0x1C.
    virtual void step(CameraPose& pose, const CameraSubject& subject) = 0;
    virtual void resume() = 0;   // slot +0x14
    // Slot +0x24: how far away it is, for a view after it that counts from that; below 0, as far as the camera now is.
    virtual float ownDistance() const { return -1.0f; }   // 0x0053A1D8

    int32_t id;             // +0x04
    uint32_t pitch = 0;     // +0x08
    uint32_t yaw = 0;       // +0x0C
    float from[3] = {};       // +0x10: what it comes from, a view just left
    float fromShare = 0.0f;   // +0x1C: how much of that counts, from 1 down to 0

protected:
    ~CameraState() = default;
};

// A view that looks at one place (vtable 0x006DDE40).
class PlacedView final : public CameraState {
public:
    // 0x002E1A5C: `away` is how far the view before it is, `more` what is laid on every distance, `depth` how deep the
    // picture is: it becomes the view's own when that counts from it. `pitchMore` is laid on the pitch, which is then kept
    // within 89.9 degrees up and down.
    PlacedView(int32_t id_, const float place[3], const PlacedLook& look, float& depth, int32_t pitchMore, float away, float more);
    void change(const float place[3], const PlacedLook& look);           // 0x002E1904
    void step(CameraPose& pose, const CameraSubject& subject) override;   // 0x002E19EC
    void resume() override {}                                             // 0x0026155C

    float target[3];         // +0x20
    PlacedLook seen;         // +0x2C
    float distanceMore;      // +0x58: what `seen`'s counts from
    float depthMore;         // +0x5C: the same for its depth

private:
    void countFrom(float distance, float depth);   // the same lines in both
};

// The view that follows Link (vtable 0x006E3450, 0x2D0 bytes on the 3DS).
class FollowView : public CameraState {
public:
    // How far ahead of what it follows the target is (+0x44, 0x4C bytes).
    struct Lead {
        void reset(uint8_t m15_);   // 0x0036FA1C
        // 0x005581D4: the offset alone, or with `held` what holds it too, x and z kept within `limit`, whose sides
        // `at` (may be null) tells: bit 0 for x, bit 1 for z.
        void offset(float out[3], bool held, uint8_t* at) const;
        const float* roomOffset() const;   // 0x005582E8: +0x28 in its own room, nothing in another

        float now[3] = {};                         // +0x00
        float m0C;                                 // +0x0C
        uint8_t m10 = 0, m11 = 0, m12 = 0, m13 = 0;
        uint8_t m14 = 0, m15 = 0, m16 = 1, m17 = 0;
        int16_t room = -1;                         // +0x18: below 0: every room
        int16_t m1A = 0;                           // +0x1A
        float m1C[3] = {}, m28[3] = {}, m34[3] = {};
        float limit[3] = {};                       // +0x40: 0: none

        Lead();   // 0x003704C8
    };

    // How far away it is and how wide it sees (+0x98, 0x20 bytes).
    struct Zoom {
        void reset();   // 0x0029F9D0

        uint8_t m00 = 0;                     // +0x00
        float m04 = 0.0f, distance = 0.0f;   // +0x04, +0x08
        float m0C = 0.0f, fov = 0.0f;        // +0x0C, +0x10
        int32_t m14 = 0, m18 = 0;            // +0x14
        const FollowView* owner = nullptr;   // +0x1C
    };

    // 0x002E1588 (0x24 bytes): a box of nothing.
    struct Bounds {
        float min[3] = {FLT_MAX, FLT_MAX, FLT_MAX};
        float max[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
        float m18 = 0.0f;
        int32_t m1C = 0;
        float m20 = 0.0f;
    };

    FollowView(int32_t id_, uint8_t cameraToo_);   // 0x00351964

    void step(CameraPose& pose, const CameraSubject& subject) override;   // 0x0034F96C: not ported, stops
    void resume() override;                        // 0x0034F534
    float ownDistance() const override { return flat ? m1BC : -1.0f; }   // 0x00554E74
    virtual void touched(const CameraContact&);    // slot +0x38, 0x0034F760: not ported, stops
    virtual void crossed(const CameraContact&);    // slot +0x3C, 0x003516F4: not ported, stops

    // 0x0034F5B8: `pose` for what `subject` tells, seen from `yaw`.
    void place(CameraPose& pose, uint32_t yaw, const CameraSubject& subject);
    void reset(uint32_t yaw);   // 0x0034CC9C
    void turnFlat();            // 0x0034E344: Link goes flat on a wall, or off it
    // 0x003517A4: `at` held in the room's camera area, as the camera that looks at it stands. With `last`, where it was
    // before, it goes from there as far as it may, and no more than a part of the way.
    void hold(float at[3], const float followed[3], const float last[3], float distance);
    // 0x0034DF14: the eye for the pose's target. Flat on a wall stops: 0x00670D14 with `first`, else 0x0066FA50.
    void putEye(CameraPose& pose, bool first, float distance);
    float heightMore(bool moving) const;   // 0x005548EC: added to a steady view's height

    uint8_t flat = 0;                    // +0x20
    uint8_t m21 = 0, m22 = 0;            // +0x21
    float height = 0.0f;                 // +0x24: of the target over the subject
    uint32_t firstYaw = 0;               // +0x28
    uint32_t m2C = 0, m30 = 0, m34 = 0, m38 = 0, m3C = 0, m40 = 0;   // +0x2C: angles
    Lead lead;                           // +0x44
    const CameraRow* row;                // +0x90
    const CameraRow* flatRow;            // +0x94
    Zoom zoom;                           // +0x98
    Bounds boundsB8, boundsDC;           // +0xB8, +0xDC
    float m100 = 0.0f;                   // +0x100
    float m104 = 0.0f;                   // +0x104: added to a steady view's height
    float m108 = 1.0f;                   // +0x108
    float m10C = 0.0f;                   // +0x10C: what +0x108 was when the view was taken up again
    int32_t heightStep = 0;              // +0x110: below 0: `heightMore` is there
    float heightFrom = 0.0f;             // +0x114
    float m118 = 0.0f, m11C = 0.0f;      // +0x118
    float heightSteps = 0.0f;            // +0x120
    int32_t m124[3] = {};                // +0x124
    uint8_t m131 = 0, m132 = 0;          // +0x131
    uint8_t cameraToo;                   // +0x133: the play camera's distanceMore and free95 count
    uint8_t m134 = 0, m135 = 0, m136 = 0, m137 = 0, m139 = 0;   // +0x134
    int32_t m13C = 0, m144 = 0;          // +0x13C, +0x144
    uint8_t m148 = 0;                    // +0x148
    float m158[3] = {};                  // +0x158
    uint8_t m164 = 0, m165 = 0, m166 = 0, m167 = 0;   // +0x164
    int32_t m174 = 0, m180 = 0, m18C = 0, m190 = 0;   // +0x174, +0x180, +0x18C, +0x190
    float held[3] = {};                  // +0x198: what `hold` adds with no last place
    float m1BC = 20.0f;                  // +0x1BC
    // FIX (A): docs/fixes.md: +0x1C0 to +0x1D4, +0x29E, +0x2A0 and +0x2A1 are the memory's until they are set
    float flatDistance = 0.0f, flatHeight = 0.0f, flatFov = 0.0f;   // +0x1C0
    float m1CC[3] = {};                  // +0x1CC
    sead::Delegate1<FollowView, const CameraContact&> onTouched;    // +0x1D8
    sead::Delegate1<FollowView, const CameraContact&> onCrossed;    // +0x1E8
    uint8_t m220 = 0;                    // +0x220
    int32_t m224 = 0;                    // +0x224
    int16_t m228 = -1;                   // +0x228
    uint8_t m22A = 0, m22C = 0, m22D = 0, m22E = 0xFF;   // +0x22A
    uint8_t m248 = 0, m249 = 1;          // +0x248
    uint8_t aboveTarget = 1;             // +0x24A: a steady eye is only raised over the target, not lowered to its height
    float m24C = 0.0f;                   // +0x24C
    uint8_t m250 = 0;                    // +0x250
    float m254 = 1.0f;                   // +0x254
    int32_t m258 = 0;                    // +0x258
    float m25C = 0.0f;                   // +0x25C
    int32_t m260 = 0, m264 = 0;          // +0x260
    int16_t m268 = 0;                    // +0x268
    uint8_t m26A = 2;                    // +0x26A
    float moved[3] = {};                 // +0x290: what `hold` adds with one
    uint8_t m29C = 0;                    // +0x29C
    int16_t m29E = 0;                    // +0x29E
    uint8_t m2A0 = 0, m2A1 = 0;          // +0x2A0
    int32_t m2B0 = 0, m2B4 = 0;          // +0x2B0
    uint8_t m2B8 = 0;                    // +0x2B8
    float m2C8 = 0.0f, m2CC = 0.0f;      // +0x2C8
};

}  // namespace albw

#endif
