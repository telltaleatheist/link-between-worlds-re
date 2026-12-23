// The actors that move what the camera looks at (docs/stages.md, "How far ahead the camera looks"): nothing the player sees.
// As far as the camera asks them: their makers (0x006072C8, 0x00607354) and frames (0x002DF5E0, 0x002E0468), which take the
// offset from the entry's "ARG" 0 and 1 (hundredths, along x and z), are not ported.
#ifndef ALBW_GAME_COMMON_CAMERA_TAGS_H
#define ALBW_GAME_COMMON_CAMERA_TAGS_H

#include "game/common/actors.h"

namespace albw {

class Shape;

// "TagCameraOffset", the kind 0x99 (vtable 0x006DD840): for a whole room, or for all of them.
class TagCameraOffset : public Actor006F64F4 {
public:
    int32_t roomIndex() const;   // 0x0054729C: the room it stands in; -1 for every room, when its "ARG" 3 is 0

    uint8_t m40C = 0;         // +0x40C: `offset` is there
    float offset[3] = {};     // +0x410
};

// "AreaCameraOffset", the kind 0x9A (vtable 0x006DD9D8): while Link is in its box. Each puts its number in PlayCamera::mC0.
class AreaCameraOffset : public Actor006F64F4 {
public:
    bool offsetAt(float out[3], const float at[3]) const;   // 0x00547D48: false, `out` left alone, when `at` is not in its box

    Shape* shape = nullptr;   // +0x410
    float offset[3] = {};     // +0x414
};

}  // namespace albw

#endif
