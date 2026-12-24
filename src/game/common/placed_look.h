// How the camera looks at one place (follow_view.h, play_camera.h).
#ifndef ALBW_GAME_COMMON_PLACED_LOOK_H
#define ALBW_GAME_COMMON_PLACED_LOOK_H

#include <cstdint>

namespace albw {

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

}  // namespace albw

#endif
