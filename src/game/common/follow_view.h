// The views the play camera goes through (docs/stages.md, "The play camera"): the one that follows Link, as far as
// putting it for a stage and taking it up again go, with how it follows him each frame (follow_step.cpp, and its parts in
// follow_parts.cpp and follow_lead.cpp), and one that looks at one place. The binary has no type names; these names are ours.
#ifndef ALBW_GAME_COMMON_FOLLOW_VIEW_H
#define ALBW_GAME_COMMON_FOLLOW_VIEW_H

#include <cfloat>
#include <cstdint>

#include "game/common/world_objects.h"
#include "game/sead/delegate.h"

namespace albw {

struct CameraContact;   // what 0x0034F760 and 0x003516F4 are given
struct CameraRow;
struct CameraSubject;
class TowerCameraTag;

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
    // Slot +0x20: for a flat Link: what is to be looked at, and how far round from now.
    virtual void flatLook(float place[3], int32_t& turn) = 0;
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
    void flatLook(float[3], int32_t&) override {}                         // 0x002E19E8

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
        // 0x00558370: how far from the picture's middle Link may be, across and up, 1 being its edge; `give` (may be null):
        // how much sooner it counts below or above for each hundredth he moves that way in a frame.
        void pictureLimits(float limits[2], float* give) const;

        // These two are in follow_lead.cpp (docs/stages.md, "How far ahead the camera looks").
        // 0x0036FA58: a frame of it. `from`: where the target was, for a lead that starts over; `alone`: nothing but Link
        // is to be kept in the picture.
        void step(const CameraSubject& subject, const float from[3], bool alone);
        void settle();   // 0x0036F590: past the limit, what holds it is taken out of `now`; then no limit

        float now[3] = {};                         // +0x00
        float m0C;                                 // +0x0C: how much of the way to its goal it goes in a frame
        uint8_t m10 = 0;                           // +0x10: the last frame's CameraSubject::m00
        uint8_t m11 = 0;                           // +0x11: it starts over from where the target was
        uint8_t m12 = 0;                           // +0x12: an aim put it farther out than walking does
        uint8_t m13 = 0;                           // +0x13: the last aim was of the kind 5
        uint8_t m14 = 0;                           // +0x14: it jumped this frame
        uint8_t m15 = 0;                           // +0x15: no aim counts this frame
        uint8_t m16 = 1;                           // +0x16: the sword's charge held it at nothing this frame
        uint8_t m17 = 0;                           // +0x17: the frames a tag was looked for, 0 or 1; else done
        int16_t room = -1;                         // +0x18: below 0: every room
        int16_t m1A = 0;                           // +0x1A: the frames m28 has grown, up to 45
        float m1C[3] = {};                         // +0x1C: the tag's offset
        float m28[3] = {};                         // +0x28: how much of it is there
        float m34[3] = {};                         // +0x34: the offset of the area Link is in, on its way
        float limit[3] = {};                       // +0x40: 0: none

        Lead();   // 0x003704C8
    };

    // How far away it is and how wide it sees (+0x98, 0x20 bytes).
    struct Zoom {
        void reset();   // 0x0029F9D0
        void step();    // 0x0029FA1C: a frame of a change, in follow_lead.cpp

        uint8_t m00 = 0;                     // +0x00
        float m04 = 0.0f, distance = 0.0f;   // +0x04: where it goes, +0x08
        float m0C = 0.0f, fov = 0.0f;        // +0x0C: the same, +0x10
        int32_t m14 = 0, m18 = 0;            // +0x14: the frames the change still takes; those before it starts
        const FollowView* owner = nullptr;   // +0x1C
    };

    // 0x002E1588 (0x24 bytes): a box of nothing. Places are added to it in a frame, and the target is drawn over to them.
    struct Bounds {
        bool empty() const;   // follow_step.cpp: a least above a most
        // 0x002E11AC: `at` in the box too. The target may be moved by `most`; the higher `rank`, the faster it starts.
        void add(const float at[3], float most, uint32_t rank);
        // 0x002E15CC: `target` drawn over to the middle of the box and itself, and `distance` made more when that is far.
        // `ease`: `share` goes on its way first. `whole`: all the way at once, to the box's least corner. `forget`: the box
        // is to be filled anew.
        void draw(float target[3], float& distance, bool ease, bool forget, bool whole);

        float min[3] = {FLT_MAX, FLT_MAX, FLT_MAX};
        float max[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
        float share = 0.0f;   // +0x18: how much of the way counts, from 0 to 1
        uint32_t rank = 0;    // +0x1C: the highest given; 0: nothing in the box
        float most = 0.0f;    // +0x20: the most given
    };

    FollowView(int32_t id_, uint8_t cameraToo_);   // 0x00351964

    void step(CameraPose& pose, const CameraSubject& subject) override;   // 0x0034F96C, in follow_step.cpp
    void resume() override;                        // 0x0034F534
    void flatLook(float place[3], int32_t& turn) override;   // 0x0034F08C: PlaceParts::flatLook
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
    // 0x00553E4C (follow_step.cpp): an angle added to the pitch, the play camera's own +0x8C. `moving`: on its way there.
    int32_t pitchMore(bool moving) const;

    // Parts of the frame (follow_parts.cpp; docs/stages.md, "The view that follows Link: which way it looks and what it keeps
    // in sight").
    void turn(const CameraSubject& subject, const float target[3]);   // 0x0034CE10: the yaw of this frame
    uint32_t flatWay(const CameraSubject& subject) const;             // 0x005549BC: the way it looks at a flat Link
    // 0x002E1424: the control pad held: the place that far from `at` put in `box`; false when it is not held or does not count.
    static bool lookAbout(Bounds& box, const float at[3]);
    // 0x002E12C0: in `out`, what to add to `target`, seen from `eye`, for Link, `up` over his feet, to stay in the picture.
    // True: nothing.
    static bool keepLinkSeen(float out[3], const float target[3], const float eye[3], float up, const Lead& lead);
    // 0x00588CFC: whether `at` is within `across` and `upward` of the picture's middle, looked at from `eye` toward `target`
    // (1 is the picture's edge); if not, in `share` what brings it there from the middle, 1 for a side it is within.
    // `moved` (may be null): how far it moved, which with `give` makes `upward` less while it goes out of the picture.
    static bool withinPicture(float share[2], const float eye[3], const float target[3], float across, float upward, float give,
                              const float at[3], const float* moved);

private:
    // What the parts of a frame tell each other.
    struct Frame {
        float at[3];         // where the target goes
        float distance;      // how far the eye is from there
        int32_t first;       // +0x21 as the frame began: he went flat or came off a wall
        bool from14C;        // the target goes to +0x14C instead
        float fov;           // the pose's as the frame began
        float ratio, least, most;   // how the target goes there
    };
    // The parts of `step`, in its order.
    bool steadyNow() const;
    void stepHeight();
    void stepFlatWay(CameraPose& pose, const CameraSubject& subject);
    void stepFloor(const CameraSubject& subject);
    void stepPitch(const CameraPose& pose);
    void stepLead(const CameraPose& pose, const CameraSubject& subject);
    void stepRatio(const CameraSubject& subject);
    void findTarget(Frame& frame, const CameraSubject& subject);
    void roundTower(float at[3], const CameraSubject& subject);
    void findDistance(Frame& frame);
    void lookAround(Frame& frame, const CameraSubject& subject);
    void stepTarget(CameraPose& pose, Frame& frame, const CameraSubject& subject);
    void stepEye(CameraPose& pose, const Frame& frame, const CameraSubject& subject);
    void eyeOfTower(CameraPose& pose) const;
    void eyeHeld(CameraPose& pose);
    void stepOver(CameraPose& pose, const Frame& frame, const CameraSubject& subject);
    // The parts of `turn`: for a Link flat on a wall, and round a tower.
    void turnFlatView(const Object0070FB60& link, const player::WallWay& wall, const CameraSubject& subject,
                      const float target[3], bool heldFrom);
    void turnRound(const Object0070FB60* link, const float target[3]);

public:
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
    int32_t m124[3] = {};                // +0x124: where the pitch's `more` started; `pitchMore` there, and on its way
    uint8_t m131 = 0, m132 = 0;          // +0x131
    uint8_t cameraToo;                   // +0x133: the play camera's distanceMore and free95 count
    uint8_t m134 = 0, m135 = 0, m136 = 0, m137 = 0;   // +0x134: a frame was done
    uint8_t m138 = 0, m139 = 0;          // +0x138
    int32_t m13C = 0, m144 = 0;          // +0x13C, +0x144
    uint8_t m148 = 0;                    // +0x148
    float m14C[3] = {};                  // +0x14C
    float m158[3] = {};                  // +0x158: a place a flat Link is seen from
    uint8_t m164 = 0, m165 = 0, m166 = 0, m167 = 0;   // +0x164
    float m168[3] = {};                  // +0x168
    int32_t m174 = 0;                    // +0x174: the pitch for a flat Link
    uint8_t m178[5] = {};                // +0x178
    // A change of that pitch: where it started; the frame it did, the one it ends in, by how much it changed in the last frame of the
    // one before and in this one's, and the frame now.
    int32_t m180 = 0;                    // +0x180
    float m184 = 0.0f, m188 = 0.0f;      // +0x184
    int32_t m18C = 0, m190 = 0;          // +0x18C
    float m194 = 0.0f;                   // +0x194
    float held[3] = {};                  // +0x198: what `hold` adds with no last place
    float m1A4[3] = {};                  // +0x1A4: where Link was
    float m1BC = 20.0f;                  // +0x1BC: the distance
    // FIX (A): docs/fixes.md: +0x168 to +0x170, +0x178 to +0x17C, +0x184, +0x188, +0x194, +0x1A4 to +0x1AC, +0x1C0 to +0x1D4, +0x22B,
    // +0x230 to +0x238, +0x29E, +0x2A0, +0x2A1 and +0x2BC to +0x2C4 are the memory's until they are set
    float flatDistance = 0.0f, flatHeight = 0.0f, flatFov = 0.0f;   // +0x1C0
    float m1CC[3] = {};                  // +0x1CC
    sead::Delegate1<FollowView, const CameraContact&> onTouched;    // +0x1D8
    sead::Delegate1<FollowView, const CameraContact&> onCrossed;    // +0x1E8
    uint8_t m220 = 0;                    // +0x220
    int32_t m224 = 0;                    // +0x224
    int16_t m228 = -1;                   // +0x228
    uint8_t m22A = 0, m22B = 0, m22C = 0, m22D = 0, m22E = 0xFF;   // +0x22A
    float m230[3] = {};                  // +0x230: the target of the last frame, with +0x22C and +0x22D
    float m23C[3] = {};                  // +0x23C: with a tower: a place its distance out from the middle
    uint8_t m248 = 0, m249 = 1;          // +0x248: +0x23C is set
    uint8_t aboveTarget = 1;             // +0x24A: a steady eye is only raised over the target, not lowered to its height
    float m24C = 0.0f;                   // +0x24C
    uint8_t m250 = 0;                    // +0x250: Link is high enough, and far enough from the tower's middle, for it to turn with him
    float m254 = 1.0f;                   // +0x254: how much of its turn it may make there
    int32_t m258 = 0;                    // +0x258
    float turnShare = 0.0f;              // +0x25C: how much of a tower's turn it makes, from -1 to 1, by the way it turns
    int32_t m260 = 0;                    // +0x260
    const TowerCameraTag* tower = nullptr;   // +0x264: the tower it goes round (0x0034E3E4 sets it)
    int16_t m268 = 0;                    // +0x268
    uint8_t m26A = 2;                    // +0x26A
    float moved[3] = {};                 // +0x290: what `hold` adds with one
    uint8_t m29C = 0;                    // +0x29C
    uint8_t m29D = 0;                    // +0x29D
    int16_t m29E = 0;                    // +0x29E: 0 for a view that is held (0x0034E460), below 0 for none
    uint8_t m2A0 = 0, m2A1 = 0;          // +0x2A0
    float m2A4[3] = {};                  // +0x2A4: with +0x29E: the place it is held from
    int32_t m2B0 = 0, m2B4 = 0;          // +0x2B0
    uint8_t m2B8 = 0;                    // +0x2B8
    float m2BC[3] = {};                  // +0x2BC: with +0x2B8: a place, seen from +0x2A4
    float m2C8 = 0.0f, m2CC = 0.0f;      // +0x2C8; +0x2CC: how far looking about moved the target
};

// For a view that is held (+0x29E, whose one number is 0): its row at 0x00708A18, set at start-up (0x005EBBFC).
struct HeldView {
    uint32_t pitch;    // +0x00: an angle: laid on the pitch
    float m04, m08;    // +0x04
    int32_t turn;      // +0x0C: an angle: by how much it turns in a frame at most
    uint32_t wide;     // +0x10: an angle: how far to the side it goes with him by half
};
constexpr HeldView kHeldViews[1] = {{0xF1C71C70u, 12.0f, 45.0f, 0x00A3D70A, 0x35555580u}};   // 20 degrees up; 0.9; 75

}  // namespace albw

#endif
