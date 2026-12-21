// Four of the game's objects that the music code asks about, through the pointers at 0x0070B728, 0x0070C8E0,
// 0x0070D858 and 0x0070FB60. What each object is has not been traced beyond the members here, the only ones ported code reads.
#ifndef ALBW_GAME_COMMON_WORLD_OBJECTS_H
#define ALBW_GAME_COMMON_WORLD_OBJECTS_H

#include <cstdint>

#include "game/sead/safe_string.h"

namespace albw {

class Actor;
namespace display {
class BchResource;
}

// 0x00120B44: the bit an event flag's id has in the flag array, through the game's table at 0x0069BC52 (read from the
// player's code.bin; docs/saves.md, "The flag array"). Bit 0 is no flag.
uint32_t flagBit(uint32_t id);

// The object at 0x0070B728's +0x44 (what it is has not been traced).
class Object0070B728Part44 {
public:
    virtual ~Object0070B728Part44() = default;
    // The virtual +0x2C. Its class's function is not traced: it stops at the call (0x00584B8C).
    virtual bool checkActor(const Actor& actor);
};

// The object at 0x0070B728: the live copy of the save's flag array is its +0x48 (docs/saves.md).
struct Object0070B728 {
    // 0x00584B1C: false with no +0x44, no actor or an actor passed over (+0x2D7); true when the actor's +0x2E0 has
    // bit 2 or its +0x2CC is the word Link's object's +0x2C points to; otherwise +0x44's virtual +0x2C's answer.
    bool checkActor(const Actor* actor);

    Object0070B728Part44* m44 = nullptr;   // +0x44
    uint32_t flags[32] = {};   // +0x48: 1,024 bits

    // 0x004CDF40: the flag `id` set or cleared; nothing for an id whose bit is 0.
    void setFlag(uint32_t id, bool value);
    // 0x00584B94: whether the flag `id` is set (the array's bit 0 for an id whose bit is 0).
    bool flag(uint32_t id) const;

    static Object0070B728* sInstance;   // 0x0070B728
};

// A row of Mapdata.byaml as the object at 0x0070C8E0 keeps it (32 bytes on the 3DS; docs/sound.md, "Room music"), as
// 0x001BAABC makes it: no group, the three texts empty. The texts point into the file's bytes, which the resource root
// keeps.
struct MapRow {
    static constexpr uint32_t k3dsSize = 0x20;
    uint32_t group = 0;              // +0x00: the sound group
    sead::SafeString name;           // +0x04 (its text at +0x08)
    sead::SafeString description;    // +0x0C
    sead::SafeString author;         // +0x14
    uint32_t m1C = 0;                // +0x1C
};

// The rows of one room kind (0x16C bytes on the 3DS; made by 0x001BC1BC, whose body 0x001BC1E0 clears +0x10 to +0x18
// and +0xE8 to +0x16C). The object at 0x0070C8E0 keeps 0x40 of them and points at the current one (+0x40).
struct MapKind {
    // 0x001BAC90: `rows` rows made in the current heap (new[], its cookie the size 0x20 and the count) when it is above
    // 0 and the heap has room; +0x00 is set to `rows` either way.
    void allocate(int32_t rows);
    // 0x0052A07C: flag `id` of the current row's +0x1C, and 0x001BB754 sets or clears it. The set is the row's one word:
    // an id of 32 or more reaches the following rows of the block, each one's group and +0x1C; ours stops at a row's
    // strings and past the block (FIX (A), docs/fixes.md).
    bool flag(uint32_t id) const;
    void setFlag(uint32_t id, bool on);

    int32_t m00 = 0;          // +0x00: the count asked for
    MapRow* m10 = nullptr;    // +0x10: the current row (0x001BBF24: row n of the rows, the first past the count)
    uint32_t count = 0;       // +0xE8
    MapRow* rows = nullptr;   // +0xEC
    // +0x11C to +0x16C: three flag sets in one run, cleared together by 0x001BC1BC (0x001BC220 to 0x001BC26C): words 0
    // to 7 the set at +0x11C (0x0052A05C; 0x20 bytes, the length 0x001BBF84 copies to the save), 8 to 15 the one at
    // +0x13C (0x0052A1B4; up to the next), 16 to 19 the one at +0x15C (0x0052A01C; 0x10 bytes, copied by 0x001BC070).
    // A read past one set reads the next, as the original's does.
    uint32_t bits11C[20] = {};

private:
    // The word `id` reaches from the current row's +0x1C; `at` the instruction that reads it.
    uint32_t& flagWord(uint32_t id, uint32_t at) const;
};

// The object at 0x0070C8E0, which keeps Mapdata.byaml's rows by their kind (read in by 0x004AB7F0).
struct Object0070C8E0 {
    // 0x005822A0: flag `id` of the set `bank`: 0 its own (+0x76A4), 1 to 3 +0x40's (MapKind::flag, +0x13C, +0x11C),
    // 4 the save's (0x0070B728's flag, the id's low halfword; false with no save). False for the id 0 or another
    // bank. A flag past its set reads the next set of the run, up to +0x40's +0x16C (docs/fixes.md).
    bool flagOf(uint32_t id, uint32_t bank) const;

    MapKind* m40 = nullptr;    // +0x40: the current kind, one of `kinds` (0x004AC03C)
    MapKind kinds[0x40];       // +0x44
    uint32_t m76A4[2] = {};    // +0x76A4: 64 flag bits (both words cleared at 0x004ABB04; +0x76AC is a list)
    // +0x7728: a .bch resource the models' names are looked for in last, when 0x0070BC24 has none (0x00234610; what
    // sets it is not checked)
    display::BchResource* bch7728 = nullptr;

    // 0x00582260: the row `number` of the kind `kind`. A kind of 0x40 or more (unsigned) is read as 2, and a number
    // below 0 or not below the kind's +0x00 as 0; the first row when the number is not below the count. Null when
    // the kind has no rows.
    const MapRow* row(int32_t kind, int32_t number) const;
    // 0x004AB7F0: World/Byaml/Mapdata.byaml loaded through the resource root (0x001E1EDC) and read: its "numeric" list
    // gives each kind its count of rows (kind i the list's entry i), then each row of its "scene" list goes into its
    // kind's row of its number (the first row when the number is not below the count). A row the reader cannot get
    // ends the reading. docs/sound.md, "Room music".
    void readMapdata();

    static Object0070C8E0* sInstance;   // 0x0070C8E0
};

// The object at 0x0070D858 (the race's, by docs/sound.md's reading of the room music: not checked).
struct Object0070D858 {
    uint8_t m70 = 0;      // +0x70
    int64_t m2C0 = -1;    // +0x2C0
    uint32_t m2C8 = 0;    // +0x2C8

    // 0x00523958: +0x2C8 over +0x2C0 as floats, held to 0 to 1 (a NaN passed through); 0 when +0x70 is 9 or +0x2C0
    // is -1.
    float fraction() const;
    // 0x00523718: +0x2C0's low word less +0x2C8, in seconds (frames over 60, as a float from the unsigned count);
    // 0 when +0x70 is 9, +0x2C0 is -1 or the difference is negative as a signed word.
    float seconds() const;

    static Object0070D858* sInstance;   // 0x0070D858
};

// The object at 0x0070FB60 (Link, by docs/sound.md's reading: not checked).
struct Object0070FB60 {
    struct Part10 {
        struct Part40C {
            int32_t m28 = 0;   // +0x28
        };
        Part40C part40C;   // +0x40C
        uint8_t m598 = 0;  // +0x598
    };
    struct Part14 {
        int16_t m42 = 0;    // +0x42
    };
    struct Part1C {
        float m00 = 0.0f;   // +0x00
        float m04 = 0.0f;   // +0x04
        float m08 = 0.0f;   // +0x08
    };
    struct Part28 {
        float m04 = 1.0f;   // +0x04
    };
    struct Part2C {
        uint32_t m00 = 0;   // +0x00
    };
    Part10* m10 = nullptr;   // +0x10
    Part14* m14 = nullptr;   // +0x14
    Part1C* m1C = nullptr;   // +0x1C
    Part28* m28 = nullptr;   // +0x28
    Part2C* m2C = nullptr;   // +0x2C

    // 0x00537B38 (falling into 0x00537B48): +0x10's +0x40C's +0x28 as a kind: 2 to 5 give 0 to 3, any other 4.
    int32_t part10Kind() const;

    // 0x005568B0: +0x10's byte +0x598 (what it is in play is not traced: the second music machine's PlayerDownResurge
    // waits for it).
    uint8_t part10Byte598() const;

    // 0x00556E7C: whether +0x14's +0x42 (a signed halfword) is `value`.
    bool part14Is(int32_t value) const;

    // 0x00556E64: whether +0x28's +0x04 is not exactly 1.0 (its bits compared).
    bool part28Not1() const;

    static Object0070FB60* sInstance;   // 0x0070FB60
};

}  // namespace albw

#endif
