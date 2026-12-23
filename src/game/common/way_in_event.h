// The event that runs while Link comes into a place, or goes over from one room or field into the next (docs/world-frame.md, "The
// event of a way in"). The binary has no name for it; its run-time type is Object006F650C's.
#ifndef ALBW_GAME_COMMON_WAY_IN_EVENT_H
#define ALBW_GAME_COMMON_WAY_IN_EVENT_H

#include <cstdint>

#include "game/common/file_select.h"
#include "game/common/follow_view.h"
#include "game/common/world_objects.h"

namespace albw {

namespace display {
class RenderSingleton;
}

// How the camera goes to the place such an event looks at: how it moves (CameraView::lookTo's `mode`), in how many frames it is
// there, and in how many it is back once the event ends.
struct WayInPace {
    uint8_t mode;
    uint16_t in;
    uint16_t back;
};
// A row each for the numbers at 0x0069C444 and 0x0069C448.
enum WayInPaceRow : int32_t { kPaceIndoors, kPaceOutdoors, kPaceNextRoom, kPaceOtherRoom, kWayInPaces };
extern const WayInPace kWayInPace[kWayInPaces];

// 0x84 bytes on the 3DS (vtable 0x006DE7F0), made with the machine of Link's states, which keeps it (Part14's +0x70).
class WayInEvent final : public Object006F650C {
public:
    static constexpr uint32_t k3dsSize = 0x84;

    // What +0x7C is, by who asks for the event.
    enum Kind : uint8_t {
        kNone = 0,
        kWayIn = 1,       // Link walks in at one of the place's ways in
        kNextRoom = 2,    // into another room of the same stage
        kNextField = 3,   // over the edge of a field into the next one: its end lets the old one go
        kFlatRoom = 4,    // into another room while he is flat on a wall: the camera is not this event's
        kCrack = 5,       // through a crack
    };

    explicit WayInEvent(uint32_t address3ds);   // 0x002FDFE8
    ~WayInEvent() override;                     // 0x002FE07C

    void start() override;         // 0x002FDCEC
    void interrupted() override {}   // 0x00502734
    void resumed() override {}       // 0x00502760
    bool step() override;          // 0x002FDE84
    void end() override;           // 0x002FDBC4
    void withdrawn() override;     // 0x002FDE24
    void forgotten() override;     // 0x002FDFDC
    bool checkActor(const Actor& actor) override { return hasPart(&actor); }

    // 0x00549BD0: whether `actor` goes on while it runs: its +0x2E0 has bit 3, or bit 0 and the event is of some kind.
    bool hasPart(const Actor* actor) const;

    // Who asks for it (place_request.cpp; docs/world-frame.md, "The event of a way in"): each is false when it was not taken.
    // 0x002FD784: Link walks in by `entrance`, whose way is `dir` (`wayIn`), or over the edge of the field there.
    bool askWalk(const StageEntrance& entrance, const float dir[3], bool wayIn);
    bool askCrack();   // 0x002FD59C
    // 0x002FD5E4: Link walks on into the room of `entrance`, the camera after him: at the quicker of the two paces for it when that
    // room's links name the one he is in. With `pictures` the other rooms are drawn beforehand (RenderSingleton::makeEyeViews).
    bool askRoom(const StageEntrance& entrance, bool pictures);
    bool askFlatRoom(const StageEntrance& entrance);   // 0x002FDB40: the same flat on a wall: the camera is not asked

    // 0x002FD2CC: `place` and `look` set for a camera that follows Link into the room `room`, held in its camera area.
    void aim();

    // 0x002FD11C: whoever walks Link in says he is there: the event may end and the camera start back (+0x7D and +0x7E; this alone
    // sets them, together and once), and the stage's other rooms go. False while the camera is still on its way there, which `now`
    // doesn't wait for, when it was said before, and when another event runs: `now` then withdraws this one, and it is true.
    bool arrived(bool now);

    ViewHandle view;              // +0x30: the play camera's view it looks through
    float place[3] = {};          // +0x38: what the camera looks at. FIX (A): the original leaves it unset until it is given
    PlacedLook look;              // +0x44: and from where
    int32_t room = -1;            // +0x70: the room gone into
    int32_t roomBefore = -1;      // +0x74: the one Link was in as it was first looked for
    int32_t frames = 0;           // +0x78: since it started
    uint8_t ending = 0;           // +0x7D: it is to be over once the camera is on its way back (`arrived`)
    uint8_t letViewGo = 0;        // +0x7E: and the camera is to start on it
    uint8_t eyeViewsMade = 0;     // +0x7F: the two eyes' views of the way were made before it (0x0012F914)
    uint8_t m80 = 0;              // +0x80: Link was flat (cleared, and read where it makes no difference)

    static const WayInPace* pace;   // the words at 0x0074F50C: set by who asks for the event, null before

private:
    bool cameraIsIts() const { return m7C >= kWayIn && m7C <= kNextField; }
};

// What the event calls of parts not ported here: it stops at the address. The tests put their own answer in its place.
struct WayInParts {
    void (*dropEyeViews)(display::RenderSingleton* render);   // 0x0012F62C: the two eyes' views made before let go
};
extern WayInParts gWayInParts;

}  // namespace albw

#endif
