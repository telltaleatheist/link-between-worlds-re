// The events that others are made of (docs/world-frame.md, "The events that others are made of"): one that some actors go on
// in, one that moves the camera to a place, and one that lasts some frames. The binary calls the second one "camera event"; the
// other names are ours.
#ifndef ALBW_GAME_COMMON_CAMERA_EVENT_H
#define ALBW_GAME_COMMON_CAMERA_EVENT_H

#include <cstdint>

#include "game/common/file_select.h"
#include "game/common/follow_view.h"
#include "game/common/world_objects.h"

namespace albw {

// An event that one actor, and up to eight more, go on in (0xAC bytes on the 3DS, vtable 0x006D3A94).
class ActorsEvent : public Object0070B728Part44 {
public:
    static constexpr int kListed = 8;

    // A place on the list of actors (12 bytes).
    struct Listed {
        Listed* nextFree = nullptr;         // +0x00 while it is free
        uint32_t number = 0;                // +0x00 while it is on the list: the actor's number (+0x2CC)
        sead::TListNode<Listed> node{this};   // +0x04
    };

    ActorsEvent(uint32_t address3ds, uint32_t actor_, int8_t rank, uint8_t leaves);   // 0x00230740
    // Its destructor (0x005027C0) runs on into the base's, its start (0x002306DC) is the base's lines over again.

    void end() override;                            // 0x00230674
    void withdrawn() override;                      // 0x002306F8
    bool checkActor(const Actor& actor) override;   // 0x00532984

    uint32_t actor;          // +0x30: the actor's number, 0 for none
    sead::ListImpl list;     // +0x34
    Listed* free;            // +0x40
    Listed* places;          // +0x44
    int32_t capacity;        // +0x48
    Listed storage[kListed];   // +0x4C

protected:
    void emptyList();   // inlined at each use
};

// An event with a camera of its own (0x108 bytes on the 3DS, vtable 0x006C88BC): the play camera goes to look at a place, and back
// once the event is asked to end. Its maker is given the name "camera event", which nothing keeps.
class CameraEvent : public ActorsEvent {
public:
    static constexpr uint32_t k3dsSize = 0x108;

    CameraEvent(uint32_t address3ds, uint32_t actor_, int8_t rank, uint8_t leaves);   // 0x001663BC
    // 0x00166460, and its copies 0x002312F4 and 0x001B6904
    ~CameraEvent() override { view.letGo(); }

    void start() override;        // 0x00166150
    bool step() override;         // 0x0016625C
    void end() override;          // 0x001660D0
    void withdrawn() override;    // 0x00166188
    void forgotten() override { view.letGo(); }   // 0x002E1B68

    // +0x34 (0x00165E7C): asked for, to look at `place` from the first. False when the events don't take it; nothing is kept then.
    virtual bool askLook(const float place_[3], const PlacedLook& look_);
    virtual bool askPlain();   // +0x38 (0x00165F3C): asked for with the camera left as it is until lookAt
    // +0x3C (0x00165D88): from the next frame on it looks at `place`; `limits` as CameraView::lookTo has them.
    virtual void lookAt(const float place_[3], const PlacedLook& look_, const float limits_[3]);

    ViewHandle view;          // +0xAC: the play camera's view it looks through
    float place[3] = {};      // +0xB4: FIX (A): the original leaves it unset until it is given
    PlacedLook look;          // +0xC0
    uint16_t frames = 0;      // +0xEC: in how many the camera is there, and back
    float moveX = 0.0f;       // +0xF0: laid on the place
    float moveZ = 0.0f;       // +0xF4
    uint8_t ending = 0;       // +0xF8: it is to be over once the camera is back
    uint8_t letViewGo = 0;    // +0xF9: and the camera is to start on its way
    uint8_t toLook = 0;       // +0xFA: the camera is to go and look
    uint8_t looksAtStart = 1;   // +0xFB: what toLook is as it starts
    float limits[3] = {-1.0f, 0.0f, -1.0f};   // +0xFC

private:
    void give(const float place_[3], const PlacedLook& look_);
};

// An event that lasts some frames (0xB0 bytes on the 3DS, vtable 0x006DE704).
class WaitEvent final : public ActorsEvent {
public:
    static constexpr uint32_t k3dsSize = 0xB0;

    WaitEvent(uint32_t address3ds, uint32_t actor_, int8_t rank) : ActorsEvent(address3ds, actor_, rank, 1) {}   // 0x002FCDA0
    // Its destructor (0x002FCDDC) is a branch to the base's.

    void start() override;   // 0x002FCD28
    bool step() override;    // 0x002FCD54
    void end() override;     // 0x002FCCB8

    uint16_t frames = 0;       // +0xAC: how many are left
    uint8_t needsCamera = 0;   // +0xAE: set, it is over at once when there is no play camera
};

}  // namespace albw

#endif
