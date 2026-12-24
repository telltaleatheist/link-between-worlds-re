// What the frame of the view that follows Link (follow_step.cpp; docs/stages.md, "The view that follows Link: its frame") calls,
// and what of that is not ported.
#ifndef ALBW_GAME_COMMON_FOLLOW_STEP_H
#define ALBW_GAME_COMMON_FOLLOW_STEP_H

#include <cstdint>

#include "game/common/follow_view.h"

namespace albw {

class PlayCamera;

// The first six are not ported and stop at their address. The tests put their own answers in the place of all of them.
struct FollowParts {
    // 0x0034D780, in the frame after he went flat or came off a wall (+0x21), which it clears.
    void (*call34D780)(FollowView& view, CameraPose& pose, const CameraSubject& subject);
    // 0x00589170 on the play camera, for a Link flat on a wall at `place`: 0 to 3. `out` (may be null): the way straight out of the wall.
    int32_t (*call589170)(const PlayCamera& camera, const float place[3], uint32_t way, const uint32_t* out, int32_t m00, float far);
    // 0x0034EFB0: the pitch on its way from +0x180 to +0x30, slow at both ends, by the frames from +0x184 through +0x194 to +0x188.
    uint32_t (*easedPitch)(FollowView& view);
    // 0x0036F874: whether Link, `up` over his feet, is in the picture; if not, the lead is moved by what is missing.
    bool (*leadToLink)(FollowView::Lead& lead, const float target[3], const float eye[3], float up);
    // 0x0034E038: the eye and more while +0x164 is set. `first`: he went flat or came off in this frame; `m00`: that, or bit 1 of the
    // subject's +0x1C.
    void (*call34E038)(FollowView& view, CameraPose& pose, const CameraSubject& subject, int32_t first, int32_t m00, float distance,
                       float ratio, float least, float most);
    // 0x0036F6C8: the lead of a flat Link taken back by as much as a wall is in the way from `place` to `target`.
    void (*leadBeforeWalls)(FollowView::Lead& lead, float target[3], const float place[3]);

    void (*turn)(FollowView& view, const CameraSubject& subject, const float target[3]);                      // 0x0034CE10
    void (*leadStep)(FollowView::Lead& lead, const CameraSubject& subject, const float from[3], bool alone);  // 0x0036FA58
    void (*leadReset)(FollowView::Lead& lead, uint8_t m15);                                                   // 0x0036FA1C
    void (*leadOffset)(const FollowView::Lead& lead, float out[3], bool held);                                // 0x005581D4
    void (*zoomStep)(FollowView::Zoom& zoom);                                                                 // 0x0029FA1C
    uint32_t (*sidesPast)(const float at[3], float both);                                                     // 0x00588F20
    void (*draw)(FollowView::Bounds& box, float target[3], float& distance, bool ease, bool forget, bool whole);   // 0x002E15CC
    bool (*lookAbout)(FollowView::Bounds& box, const float at[3]);                                            // 0x002E1424
    bool (*keepLinkSeen)(float out[3], const float target[3], const float eye[3], float up, const FollowView::Lead& lead);   // 0x002E12C0
    void (*hold)(FollowView& view, float at[3], const float followed[3], const float last[3], float distance);   // 0x003517A4
    void (*putEye)(FollowView& view, CameraPose& pose, bool first, float distance);                           // 0x0034DF14
    bool (*holdCamera)(float push[3], const float place[3], const float followed[3]);                         // 0x00581DF8
};
extern FollowParts gFollowParts;

}  // namespace albw

#endif
