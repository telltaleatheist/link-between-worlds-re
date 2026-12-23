// The clips: actors that are only a box Link walks into (docs/stages.md, "What an actor is made of").
#ifndef ALBW_GAME_ACTOR_AREA_CHANGE_CLIP_H
#define ALBW_GAME_ACTOR_AREA_CHANGE_CLIP_H

#include "game/common/actors.h"
#include "game/common/object_00709df8.h"

namespace albw {

class Collider;

// The class a clip is built on (vtable 0x006C7E28, the part's 0x006C7E80).
class ActorClip : public Actor006F64F4 {
public:
    explicit ActorClip(const Placement& record_);   // 0x001515F8

    void calc() override;     // 0x00151558: `inside` when its shape touches what it looks for
    bool inView() override;   // 0x001514FC: and its collider is on only in view
    virtual void inside() {}  // +0x4C, 0x001514C4

    // 0x001514C8: what `heldBy` says of it; false with none. Its second collider is on when that is so.
    bool held();

    Collider* collider = nullptr;    // +0x40C
    Collider* second = nullptr;      // +0x410: in the rooms of the kind 0x10 alone, from its profile's second shape
    Shape* shape = nullptr;          // +0x414
    uint16_t flags = 0x306;          // +0x418: its shape's, but while it looks
    const ActorPredicate* heldBy = nullptr;   // +0x41C: what puts one there is not traced
    uint8_t looks = 1;               // +0x420
};

// Where one part of a field goes over into the next: Link is moved to the entrance it names, when that is the way he is
// going (actor 360, vtable 0x006D6DA8, the part's 0x006D6E00).
class AreaChangeClip final : public ActorClip {
public:
    static constexpr uint32_t k3dsSize = 0x424;
    static Actor* make(const Placement& record);   // 0x00605758

    explicit AreaChangeClip(const Placement& record_) : ActorClip(record_) {}

    const char* effectsName() const override { return ""; }   // 0x00539BD4 (the part's 0x0058F2E8)
    void inside() override;                                   // 0x002611BC
};

// A strip along a field's edge: while Link stands in it the files of the field beyond are read ahead (actor 358, "AreaLoad",
// vtable 0x006EBAC4, the part's 0x006EBB1C). Nothing touches it: its collider is in no list.
class AreaLoad final : public ActorClip {
public:
    static constexpr uint32_t k3dsSize = 0x430;
    static Actor* make(const Placement& record);   // 0x0060A600

    explicit AreaLoad(const Placement& record_);

    const char* effectsName() const override { return ""; }   // 0x00584208 (the part's 0x0058F3F0)
    void inside() override;                                   // 0x004C5D28

    Room to;   // +0x424: the field its record names
};

}  // namespace albw

#endif
