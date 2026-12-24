// A sound's parameter ranges: the four evaluators that draw a value between a minimum and a maximum (0x001114C0,
// 0x00111610, 0x00111764, 0x001118F8) and the table lookup that picks a sound's entry by name (0x00110B44), with the
// random generator they draw from when given none (docs/sound.md, "Parameter ranges").
#ifndef ALBW_GAME_SOUND_SOUND_RANGES_H
#define ALBW_GAME_SOUND_SOUND_RANGES_H

#include <cstdint>

namespace sead {
class Random;
}

namespace albw {
namespace sound {

// An entry of a parameter table (0x44 bytes on the 3DS), the members the lookup and the evaluators read.
struct RangeEntry {
    uint32_t m0C = 0;            // +0x0C: the entry's weight, and the first key the lookup matches
    uint32_t m14 = 0;            // +0x14: the second key
    float range20[2] = {};       // +0x20: minimum, maximum (0x00111764)
    float range28[2] = {};       // +0x28: (0x00111610)
    float range30[2] = {};       // +0x30: (0x001114C0)
    int16_t range38[2] = {};     // +0x38: (0x001118F8)
    uint8_t weighted = 0;        // +0x42: its weight counts in a random pick
    // What the sounds' step reads of the same record (effect/sound_play.cpp).
    uint32_t number = 0;         // +0x00: which of its user's calls it is, as the places name them
    uint8_t held = 0;            // +0x40: held, not only started
    uint8_t follows = 0;         // +0x41: its place follows its owner each step
};

// The second kind of entry an evaluator reads, its ranges four bytes earlier.
struct RangeEntryB {
    float range1C[2] = {};       // +0x1C
    float range24[2] = {};       // +0x24
    float range2C[2] = {};       // +0x2C
    int16_t range34[2] = {};     // +0x34
    uint16_t flags = 0;          // +0x18: bit 2 follows, bit 3 held
    int16_t fade = 0;            // +0x1A: the frames it stops over
};

// What an evaluator is given (0x11 bytes copied by 0x00110EE8): one entry of each kind and which of them count.
struct RangePair {
    uint32_t m00 = 0;                    // +0x00
    const RangeEntry* a = nullptr;       // +0x04
    const RangeEntryB* b = nullptr;      // +0x08
    uint32_t m0C = 0;                    // +0x0C
    uint8_t mode = 0;                    // +0x10: 1 the first entry, 2 the second, 3 both combined
};

// A name's place in the table (12 bytes): its entries are first to last, both included.
struct RangeName {
    uint32_t m00 = 0;                    // +0x00
    const char* name = nullptr;          // +0x04
    int16_t first = 0;                   // +0x08
    int16_t last = 0;                    // +0x0A
};

struct RangeTableHeader {
    int32_t count = 0;                   // +0x0C: the names, sorted by strcmp
};

struct RangeTable {
    const RangeTableHeader* header = nullptr;   // +0x00
    uint32_t m04 = 0;                           // +0x04
    const RangeName* names = nullptr;           // +0x08
    uint32_t m0C = 0;                           // +0x0C
    const RangeEntry* entries = nullptr;        // +0x10
};

// 0x0079D770: the generator the evaluators draw from when given none, seeded from the system tick.
sead::Random& defaultRandom();

// 0x001114C0, 0x00111610, 0x00111764: a float drawn from the entries' ranges (`random` null: defaultRandom()). A
// maximum of 0 gives the minimum without a draw. Mode 3 adds (the first) or multiplies (the other two) the two draws;
// any other mode gives 0 (the first) or 1.
float drawRange30(const RangePair& pair, sead::Random* random);
float drawRange28(const RangePair& pair, sead::Random* random);
float drawRange20(const RangePair& pair, sead::Random* random);
// 0x001118F8: the same over the 16-bit ranges, an integer; mode 3 adds the two and keeps the sum at 0 or above.
int32_t drawRange38(const RangePair& pair, sead::Random* random);

// 0x00110B44: the entry for `name` (null when the table has no such name, or none fits). With weights among its
// entries one is drawn by weight from a generator seeded from the system tick; without, the best match of the two
// keys (0xFFFF in an entry matches anything).
const RangeEntry* findRange(const RangeTable& table, const char* name, uint32_t key0, uint32_t key1);

}  // namespace sound
}  // namespace albw

#endif
