// A stage file (World/Byaml/<stage>_stage.byaml) as the game reads it: its rails, and the numbers and place of an entry
// of its lists "Objs" and "System" (docs/stages.md, "The game's stage loader").
#ifndef ALBW_GAME_COMMON_STAGE_FILE_H
#define ALBW_GAME_COMMON_STAGE_FILE_H

#include <cstdint>

#include "game/sead/ptr_array.h"

namespace albw {

class ByamlIter;

// 0x0027BA50: an entry's "SRT": its scale, its angles in degrees and its place. False, and nothing written, with no
// "SRT". Of the nine numbers one that is no float is 0 here (FIX (A), docs/fixes.md: the original gives what its stack
// held).
bool readPlace(float scale[3], float rotation[3], float position[3], const ByamlIter& entry);

// The record an entry is made into before its actor is (0x2C4 bytes on the 3DS, cleared by 0x002DFF7C), with the members
// ported code reads or writes (docs/stages.md, "What the loader does, in order", has the others).
struct Placement {
    // 0x0027ACA4: the entry's "ARG" (thirteen ints and a float), then its "FLG" (four ints), each cut to its member's
    // width. False when a list lacks one or holds another type there: then none of that list's ints are kept.
    bool readNumbers(const ByamlIter& entry);

    uint16_t arg0 = 0;      // +0x28
    uint16_t arg1 = 0;      // +0x2A
    uint16_t arg2 = 0;      // +0x2C
    uint16_t arg3 = 0;      // +0x2E
    uint8_t arg4 = 0;       // +0x30
    uint8_t arg5 = 0;       // +0x31
    uint16_t arg6 = 0;      // +0x32
    uint16_t arg7 = 0;      // +0x34
    uint8_t onBank = 0;     // +0x36: "FLG" 0, the set of flags onFlag is in
    uint8_t offBank = 0;    // +0x37: "FLG" 1, the set offFlag is in
    uint16_t onFlag = 0;    // +0x38: "FLG" 2, a flag that must be set for the entry to be made; 0 for none
    uint16_t offFlag = 0;   // +0x3A: "FLG" 3, a flag that must not be
    uint8_t arg8 = 0;       // +0x3C
    uint8_t arg9 = 0;       // +0x3D
    uint16_t arg10 = 0;     // +0x3E
    uint16_t arg11 = 0;     // +0x40
    uint16_t arg12 = 0;     // +0x42
    float arg13 = 0.0f;     // +0x44
};

struct Rail;

// A point of a rail, by the rail's number and the point's place in it (8 bytes on the 3DS).
struct RailLink {
    static constexpr uint32_t k3dsSize = 8;
    int32_t rail = 0;    // +0x00
    int32_t point = 0;   // +0x04
};

// Up to four links, the room for them inside (0x1C bytes on the 3DS).
struct RailLinks : sead::PtrArray<RailLink> {
    static constexpr int32_t kMost = 4;
    RailLinks() : sead::PtrArray<RailLink>() { setBuffer(kMost, buffer); }
    RailLinks(const RailLinks&) = delete;
    RailLinks& operator=(const RailLinks&) = delete;

    void* buffer[kMost] = {};   // +0x0C
};

// A point of a rail (0xB4 bytes on the 3DS). What a file's entry has not given is as the heap had it in the original, 0
// here.
struct RailPoint {
    static constexpr uint32_t k3dsSize = 0xB4;
    // Inlined at 0x0027A8B8: the point `point` of the entry `rail` of the file's "Rails".
    RailPoint(int32_t rail_, int32_t point) : self{rail_, point} {}

    float scale[3] = {};        // +0x00: "SRT", its first three
    float rotation[3] = {};     // +0x0C: the next three, in degrees
    float position[3] = {};     // +0x18: the last three, moved by the stage's origin
    float handles[2][3] = {};   // +0x24: "CTL", the curve's two handles, moved by the origin too; the origin with none
    RailLink self;              // +0x3C: its own rail and place (its rail's number once "SRT" is read)
    int32_t args[4] = {};       // +0x44: "ARG"
    float floatArgs[2] = {};    // +0x54: its last two
    RailLinks links;            // +0x5C: the points after it
    RailLinks back;             // +0x78: the points before it
    sead::PtrArray<RailPoint> next{};   // +0x94: the points of `links`
    sead::PtrArray<RailPoint> prev{};   // +0xA0: the points of `back`
    Rail* rail = nullptr;       // +0xAC
    uint8_t first = 0;          // +0xB0
    uint8_t last = 0;           // +0xB1
};

// A rail: a path of points that platforms, guards and cameras follow (0x2C bytes on the 3DS).
struct Rail {
    static constexpr uint32_t k3dsSize = 0x2C;
    int32_t index = -1;         // +0x00: its place in the list, which is its "UNQ"
    uint8_t ring = 0;           // +0x04: "RNG": its last point goes on to its first
    int32_t args[4] = {};       // +0x08: "ARG" (as the heap had them in the original when not in the file)
    float floatArgs[2] = {};    // +0x18: its last two
    sead::PtrArray<RailPoint> points{};   // +0x20: "PNT"
};

// A stage's rails (the list at +0x15B4C of the stage object).
class StageRails : public sead::PtrArray<Rail> {
public:
    StageRails() : sead::PtrArray<Rail>() {}

    // 0x00279BDC: from the bytes of a stage file.
    bool readFile(const uint8_t* file, const float origin[3]);
    // 0x0027A604: the file's "Rails" from the current heap, each at the place its "UNQ" says (an empty one at a number
    // none has), then joined. True with no rails. False when an entry lacks what it must have, the rails before it then
    // read and not joined. A point that is no list ends its rail, which then has no points at all.
    bool read(const ByamlIter& stage, const float origin[3]);
    // 0x0027B0F0: each point linked to its neighbors both ways, a ring's last to its first, then the points found for
    // the links.
    void join();

private:
    // The point a link names, null when its rail has no such point. No such rail: the original reads through null at `at`.
    RailPoint* pointOf(const RailLink& link, uint32_t at) const;
    void findPoints(sead::PtrArray<RailPoint>& out, const RailLinks& links, uint32_t atLink, uint32_t atRail) const;
};

}  // namespace albw

#endif
