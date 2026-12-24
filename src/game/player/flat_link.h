// Link as a painting on a wall (docs/link-models.md, "The painting"): the object of 0x104 bytes at +0x28 of how he stands and moves,
// with the painting itself, the bow he has there, and room for the bodies the painting's picture is taken of. The binary has no type
// names; these names are ours.
#ifndef ALBW_GAME_PLAYER_FLAT_LINK_H
#define ALBW_GAME_PLAYER_FLAT_LINK_H

#include <cstdint>

#include "game/sdk/h3d_pose.h"

namespace sead {
class Heap;
}

namespace albw {

namespace display {
class ModelAnimator;
class ModelInstance;
class BchResource;
class ModelInstance2;
struct FollowingView;
}  // namespace display

namespace player {

class Player;

class FlatLink {
public:
    static constexpr uint32_t k3dsSize = 0x104;

    // What a body asks as its joints are placed (vtable 0x006EF744).
    struct JointCall final : display::H3dJointCall {
        explicit JointCall(FlatLink* of) : owner(of) {}
        int32_t placed(display::BchSkeleton& skeleton, int32_t joint) override;   // 0x002D1BB8, not ported
        FlatLink* owner;      // +0x04
        int32_t joint = -1;   // +0x08
    };
    // One of the bodies the picture is taken of (0x28 bytes), empty until its file is read (makeBodies). The 3DS leaves the
    // third animator and the numbers as the heap had them until then; ours are 0 (FIX (A)).
    struct Body {
        display::ModelInstance* instance = nullptr;      // +0x00
        display::ModelAnimator* animators[3] = {};       // +0x04: how he moves, his outline shivering, his eyes
        int32_t meshes[4] = {};                          // +0x10: the places of the hint glasses, a ring, the other, and the lamp
        int32_t joints[2] = {};                          // +0x20: the numbers of "kandelaar" and "armR"
    };

    // 0x002D34B4, in the current heap: the painting and the bow are made from their files, with their animations at their first
    // frame. FIX (A): what is not there, or has no room, is used through null.
    explicit FlatLink(Player* player);
    FlatLink() : player(nullptr) {}   // one the tests make, with nothing made

    void setShown(int32_t shown);   // 0x002D16D8: the painting, and each of the bodies there is
    // 0x002D2A74: he has the body `is`, or, in rooms of the kinds 0xE and 0x14 in two of his clothes, the second after it, which then
    // starts anew.
    void setBody(int32_t is);
    void setListed(bool on);        // 0x002D3110: the painting in the third list a model is drawn from, or out of it, as he comes through a crack
    // 0x002D175C, once Link's items are read again: the two bodies for `level` (0 to 3) read in `heap` (the current heap when null), the
    // picture taken of the one he has and of his bow, and the painting shown it; the bodies before it are out of the picture. Below 0
    // only mC8 is set. Without a picture nothing is taken or shown. FIX (A): what is not there is used through null, and a level past
    // the names of the files reads what lies after them as one.
    void readBody(int32_t level, sead::Heap* heap);
    // 0x002D3040, as each stage is made ready: in rooms of the kinds 0xE and 0x14, for the levels 0 and 1, the bodies of the next level
    // read too, in the current heap (setBody); else there are none. FIX (A): without a world its kind is read through null.
    void readStageBody();
    void startBody();               // 0x002D3428: its third animation at its first frame, standing still

    Player* player;                                     // +0x00
    int16_t motion = 0;                                 // +0x04
    display::ModelInstance2* painting = nullptr;        // +0x08: FrescoBase, whose texture is the picture of him
    display::ModelAnimator* paintingLight = nullptr;    // +0x0C: its "nrmMap", which stands still
    display::ModelInstance* bow = nullptr;              // +0x10: FlatLightBow, not shown
    display::ModelAnimator* bowShoots = nullptr;        // +0x14
    display::ModelAnimator* bowShivers = nullptr;       // +0x18
    int32_t arrowMesh = -1;                             // +0x1C: the place of the bow's arrow among its meshes, -1 for none
    display::FollowingView* picture = nullptr;          // +0x20: given as a stage is made ready (PlayerPart604::readFlat)
    uint8_t body = 1;                                   // +0x24: which of the bodies he has
    Body bodies[4];                                     // +0x28
    int8_t mC8 = -1;                                    // +0xC8: how good the item 0x1F is whose body is read, -1 for none
    int8_t mC9 = -1;                                    // +0xC9: the same of the stage's own body
    JointCall jointCall{this};                          // +0xCC
    uint32_t mD8[2] = {};                               // +0xD8
    float mE0[3] = {0.0f, 0.0f, 0.0f};                  // +0xE0
    float mEC[3] = {0.0f, 0.0f, 0.0f};                  // +0xEC
    uint32_t mF8 = 0;                                   // +0xF8: steps, for his blinking
    float mFC = 0.0f;                                   // +0xFC
    uint8_t m101 = 0;                                   // +0x101: he walks

private:
    // 0x002D1C78: the first two bodies made of `file`, or with `stage` the last two: seen from the side, then from the front.
    void makeBodies(const display::BchResource* file, bool stage);
};

}  // namespace player
}  // namespace albw

#endif
