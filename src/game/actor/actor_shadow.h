// An actor's shadow (docs/link.md, "How he is made"): which of the shadows' shapes it is, and how big and where, by the four
// rows of its kind's profile. Shared by every kind with one. The binary has no type names; these names are ours.
#ifndef ALBW_GAME_ACTOR_ACTOR_SHADOW_H
#define ALBW_GAME_ACTOR_ACTOR_SHADOW_H

#include <cstdint>

namespace albw {

class Actor;
struct ActorProfile;
namespace display {
class Shadow;
}

// 0x20 bytes, no vtable.
struct ActorShadow {
    static constexpr uint32_t k3dsSize = 0x20;
    // 0x0015137C: of the shape `shape`, 0 to 7; of any other there is no `shadow`, and with no room for one neither.
    ActorShadow(Actor* actor_, uint32_t shape);
    // 0x0054D8B0: the actor's shadow by the row `i` of the four in `profile`; null past them, or when the row has none. FIX (A):
    // with no room for it, or for the shadow in it, it is used through null.
    static ActorShadow* make(const ActorProfile& profile, Actor* actor, uint32_t i);
    void giveSize();              // 0x00151358: `shadow` as big as the actor's entry says, times `scale`
    void setKind(int32_t kind);   // 0x002C3524: `shadow` put in the list `kind` of the two

    void setShown(int32_t shown);          // 0x00151148: `shadow` in its list and drawn, or out of it
    int32_t isShown() const;               // 0x00521380
    void giveSize(const float size[3]);    // 0x00151150: the same as giveSize, with a size of the asker's
    void moveTo(const float place[3]);     // 0x001512B4: `offset` from there
    void turn(const float to[9]);          // 0x0015133C: `shadow` turned as the 3x3 `to`

    Actor* actor;                           // +0x00
    float offset[3] = {0.0f, 0.0f, 0.0f};   // +0x04: from the actor
    float scale[3] = {1.0f, 1.0f, 1.0f};    // +0x10
    display::Shadow* shadow = nullptr;      // +0x1C
};

}  // namespace albw

#endif
