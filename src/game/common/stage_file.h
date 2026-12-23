// A stage file (World/Byaml/<stage>_stage.byaml) as the game reads it: its rails, and the parts of an entry of its lists
// "Objs" and "System" (docs/stages.md, "The game's stage loader"). What the entries make is in stage_object.h.
#ifndef ALBW_GAME_COMMON_STAGE_FILE_H
#define ALBW_GAME_COMMON_STAGE_FILE_H

#include <cstdint>

#include "game/sead/ptr_array.h"

namespace albw {

class ByamlIter;
struct ActorProfile;
struct HeapSafeString;
struct Object0070C8E0;

// 0x0027BA50: an entry's "SRT": its scale, its angles in degrees and its place. False, and nothing written, with no
// "SRT". Of the nine numbers one that is no float is 0 here (FIX (A), docs/fixes.md: the original gives what its stack
// held).
bool readPlace(float scale[3], float rotation[3], float position[3], const ByamlIter& entry);

// The record an entry is made into before its actor is (0x2C4 bytes on the 3DS). A new one (0x002DFFC0 makes one) is as
// 0x002DFF7C clears it:
// zeros, the four halfwords from +0x50 -1 and the scale 1, 1, 1. docs/stages.md, "What the loader does, in order".
struct Placement {
    static constexpr uint32_t k3dsSize = 0x2C4;
    static constexpr int32_t kMostLinks = 0x60;
    static constexpr int32_t kMostRails = 4;

    // An entry of "LNK": the first number names another entry by its "UNQ".
    struct Link {
        int16_t v[3] = {};
    };
    // An entry of "RIL": a rail's number (-1 ends the list), and a second number.
    struct RailUse {
        int32_t rail = 0;
        int32_t value = 0;
    };

    // 0x0027ACA4: the entry's "ARG" (thirteen ints and a float), then its "FLG" (four ints), each cut to its member's
    // width. False when a list lacks one or holds another type there: then none of that list's ints are kept.
    bool readNumbers(const ByamlIter& entry);
    // 0x0027B58C: the entry's "LNK", its first 0x60. A number a link leaves out is the one before it in the same link (0
    // for the first). False with no "LNK", or at a link that is no list, those before it kept and all of them counted.
    bool readLinks(const ByamlIter& entry);
    // 0x0027B680: the entry's "RIL", its first four, ended by a pair of -1 when there is room. False with no "RIL", at an
    // entry that is no list (the end marked there), or at one with no second number. One with no first number is passed
    // over, its pair left at 0, 0.
    bool readRails(const ByamlIter& entry);

    // What the loader asks of a whole record (stage_entries.cpp). `map` is the object at 0x0070C8E0, `profile` is there.
    // 0x00547578: whether the save's flags keep the entry out now: its fourth "FLG" is set, or its third is not. A "TYP"
    // of 3 is never kept out, and one of 7 with one of four actors only by the fourth.
    bool leftOut(const Object0070C8E0& map) const;
    // 0x005474CC: it has a serial, and that is marked in the stage's state row.
    bool taken(const Object0070C8E0& map) const;
    // 0x005474F0 (`how` 1) and 0x00547550 (`how` 2): it has a serial, and its profile's +0x21 is `how`.
    bool waitsAs(uint8_t how) const;

    // 0x005478B0: whether its actor belongs to the room `room_`: not with bit 0 of +0x2C0. One with a serial only when it is
    // that room's and its profile's +0x21 is 1; one without also when it has no room.
    bool isIn(int32_t room_) const;

    // What the making of its actor asks (actor_queue.cpp).
    // 0x00547AE8: it has a serial and its "TYP" is 9: scenery with a heap sized by its links.
    bool isMass() const;
    // 0x00547904: whether its actor's heap is one of the small ones: four actors' in any case; else one's with a serial and
    // a "TYP" of 5 or 6, but for one actor.
    bool isSmall() const;

    ActorProfile* profile = nullptr;   // +0x00: the actor's profile
    float position[3] = {};    // +0x04
    float scale[3] = {1.0f, 1.0f, 1.0f};   // +0x10
    uint32_t angles[3] = {};   // +0x1C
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
    uint32_t type = 0;      // +0x48: "TYP"
    uint32_t m4C = 0;       // +0x4C
    int16_t room = -1;      // +0x50
    int16_t m52 = -1;       // +0x52
    int16_t unique = -1;    // +0x54: "UNQ"
    int16_t serial = -1;    // +0x56: "SER"
    uint8_t linkCount = 0;  // +0x58
    uint8_t railCount = 0;  // +0x59
    Link links[kMostLinks];      // +0x5A: "LNK"
    RailUse rails[kMostRails];   // +0x29C: "RIL"
    HeapSafeString* name = nullptr;   // +0x2BC: "NME"
    uint32_t m2C0 = 0;      // +0x2C0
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
    bool readFile(const uint8_t* file, uint32_t size, const float origin[3]);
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
