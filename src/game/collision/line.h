// A line against what is in its way (docs/collision.md, "A line"). The binary has no names for these: they follow what the code does.
#ifndef ALBW_GAME_COLLISION_LINE_H
#define ALBW_GAME_COLLISION_LINE_H

#include <cstdint>

namespace albw {

struct ActorReaction;

// How a target hits what touches it (its +0x20 to +0x37): who is told of a touch reads it.
struct HitInfo {
    uint8_t m0 = 0;            // +0x00: the last list the target was put in, as asked for
    uint8_t m1 = 0;            // +0x01: what it hits as, one of the eighteen kinds of hit (hitWeaponName); 0x1F, as a target is made: none
    int8_t kind = 0;           // +0x02: how hard (-1 a push, 0 to 2 the three damage sizes, 3 to 9 the special ones)
    uint8_t m3 = 0;            // +0x03: of what element (ActorReaction::element)
    float way[3] = {};         // +0x04: which way it hits; 0, 0, 0 for none
    uint16_t m10 = 0;          // +0x10: the damage
    uint16_t groups = 0;       // +0x12: whom it may touch: a bit for each ActorReaction::targetList
    float m14 = 0;             // +0x14: the push when a shield took the hit
};

// Where a line, a ball or another shape meets something (0x48 bytes on the 3DS, vtable 0x006F0F80).
struct LineAnswer {
    float normal[3] = {};     // +0x04: the direction out of what is met
    float place[3] = {};      // +0x10
    float m1C = 0.0f;         // +0x1C: a ball's: how far it is pushed out along `normal`; 0 for a line
    uint16_t kind = 0x1F;     // +0x20: what may pass it, and what the ground is
    uint32_t m24 = 0;         // +0x24
    uint32_t number = 0;      // +0x28: whose it is
    const HitInfo* hit = nullptr;   // +0x2C: a target's; null of what isn't one
    // +0x30: which part of it; a line isn't told. Of a target its +0x38, a float; of a sword's its bits 28 to 31 say which blow it is
    uint32_t part = 0;
    const ActorReaction* reaction = nullptr;   // +0x34: the asker's, when a target is told
    uint8_t m38 = 0;          // +0x38: a target's: what asks may be pushed
    float at[3] = {};         // +0x3C: a target's: where the shape stands that is told of

    uint32_t type() const { return kind & 0x1Fu; }                // what may pass it
    uint32_t surface() const { return (kind & 0x7E0u) >> 5; }     // what the ground is
    // 0x005895C4: whether it is ground to stand on. The types 0 to 2 always are and 5 and 6 never; of the type 7 only the surfaces 6, 0xB, 0xC
    // and 0x10. Any other must be level or, `leaning`, only not upright; but the first three surfaces of the type 7 level even then.
    bool isGround(bool leaning) const;
};

// Told of each thing a line, a ball or a target meets.
class LineListener {
public:
    virtual bool met(const LineAnswer& answer) = 0;   // +0x00: whether it counts

protected:
    ~LineListener() = default;
};

// One to whom everything counts: a part of nine kinds of actor, at their +0x40C or +0x478.
class CountsAll final : public LineListener {
public:
    bool met(const LineAnswer&) override { return true; }   // 0x00433018
};

// One that asks a function of `object`'s: on the 3DS a sead delegate (0x10 bytes). With either null nothing counts.
template <class T>
class LineDelegate final : public LineListener {
public:
    using Method = int32_t (T::*)(const LineAnswer*);

    LineDelegate() = default;
    LineDelegate(T* object_, Method method_) : object(object_), method(method_) {}

    bool met(const LineAnswer& answer) override { return object && method && (object->*method)(&answer) != 0; }

    T* object = nullptr;        // +0x04
    Method method = nullptr;    // +0x08
};

// A line that is asked, or the way of a ball (0x004A7620): `m2C` is its radius and `m30` its middle, over the way. A file's shape takes
// over the first 0x2A bytes and sets the rest to 0.
struct LineQuery {
    float* place = nullptr;             // +0x00: what is moved back to where the line first meets something; null and nothing is
    LineListener* listener = nullptr;   // +0x04
    uint32_t m08 = 0;                   // +0x08
    uint32_t number = 0;                // +0x0C: whose it is: that actor's own are passed over
    uint16_t m10 = 0xFFFF;              // +0x10
    uint32_t mask = 0;                  // +0x14: a face whose kind's bit isn't in it isn't there
    const ActorReaction* m18 = nullptr; // +0x18: an actor's own reaction; nothing that is ported looks at it
    const float* to = nullptr;          // +0x1C
    const float* from = nullptr;        // +0x20
    float m24 = 0.0f;                   // +0x24
    uint8_t gathered = 0;               // +0x28: of a shape from a file, only the faces gathered before are asked, if both ends lie in their ball
    uint8_t m29 = 1;                    // +0x29
    float m2C = 0.0f;                   // +0x2C
    float m30[3] = {};                  // +0x30
};

// 0x0068B2DC: the box from one corner to the opposite one: its least x, y, z, then its largest. Of two that do not compare `b`'s is the least.
void boxBetween(float box[6], const float a[3], const float b[3]);

// 0x0049EE84: whether a line from `from` to `to` goes through the box, and how far along it goes in and out, 0 to 1; either may be null.
bool lineMeetsBox(const float from[3], const float to[3], const float box[6], float* in, float* out);

// 0x0049F090: the same for a way from `from` on, and only what is of it from `first` to `last`. On a miss nothing is written.
bool wayMeetsBox(const float from[3], const float way[3], const float low[3], const float high[3], float first, float last, float* in, float* out);

}  // namespace albw

#endif
