// A sound's parameter ranges (sound_ranges.h), decompiled by hand.
#include "game/sound/sound_ranges.h"

#include "game/sead/random.h"

namespace albw {
namespace sound {

namespace {

constexpr float kTwoToMinus32 = 2.3283064365386963e-10f;   // 0x2F800000
constexpr uint32_t kAnyKey = 0xFFFF;                         // 0x00110CF8

sead::Random& pick(sead::Random* random) { return random ? *random : defaultRandom(); }

// One range: its minimum when the maximum is 0 (or -0; a NaN maximum draws), else min + u * 2^-32 * (max - min).
float drawFloat(const float range[2], sead::Random& random) {
    const float max = range[1];
    const float min = range[0];
    if (max == 0.0f)
        return min;
    const float span = max - min;
    const float u = static_cast<float>(random.getU32());
    return u * kTwoToMinus32 * span + min;
}

// The high word of the unsigned product of the span and a draw, plus the minimum (all wrapping as the 3DS's do).
int32_t drawInt(const int16_t range[2], sead::Random& random) {
    const int32_t max = range[1];
    const int32_t min = range[0];
    if (max == 0)
        return min;
    const uint32_t span = static_cast<uint32_t>(max - min);
    const uint32_t high = static_cast<uint32_t>((uint64_t(random.getU32()) * span) >> 32);
    return static_cast<int32_t>(high + static_cast<uint32_t>(min));
}

// The C library's strcmp (0x0010FBAC): only its sign is used, the bytes compared unsigned.
int compareNames(const char* a, const char* b) {
    const unsigned char* x = reinterpret_cast<const unsigned char*>(a);
    const unsigned char* y = reinterpret_cast<const unsigned char*>(b);
    while (*x && *x == *y) {
        ++x;
        ++y;
    }
    return int(*x) - int(*y);
}

}  // namespace

sead::Random& defaultRandom() {
    // Seeded when first used, not at the program's start as 0x005B9704 does: our host's tick is not there before
    // main (FIX (A), docs/fixes.md). Either way the seed is the tick of a moment nothing else depends on.
    static sead::Random random;
    return random;
}

// 0x001114C0
float drawRange30(const RangePair& pair, sead::Random* random) {
    sead::Random& r = pick(random);
    switch (pair.mode) {
    case 1:
        return drawFloat(pair.a->range30, r);
    case 2:
        return drawFloat(pair.b->range2C, r);
    case 3: {
        const float first = drawFloat(pair.a->range30, r);
        return drawFloat(pair.b->range2C, r) + first;
    }
    default:
        return 0.0f;
    }
}

// 0x00111610
float drawRange28(const RangePair& pair, sead::Random* random) {
    sead::Random& r = pick(random);
    switch (pair.mode) {
    case 1:
        return drawFloat(pair.a->range28, r);
    case 2:
        return drawFloat(pair.b->range24, r);
    case 3: {
        const float first = drawFloat(pair.a->range28, r);
        return drawFloat(pair.b->range24, r) * first;
    }
    default:
        return 1.0f;
    }
}

// 0x00111764
float drawRange20(const RangePair& pair, sead::Random* random) {
    sead::Random& r = pick(random);
    switch (pair.mode) {
    case 1:
        return drawFloat(pair.a->range20, r);
    case 2:
        return drawFloat(pair.b->range1C, r);
    case 3: {
        const float first = drawFloat(pair.a->range20, r);
        return drawFloat(pair.b->range1C, r) * first;
    }
    default:
        return 1.0f;
    }
}

// 0x001118F8
int32_t drawRange38(const RangePair& pair, sead::Random* random) {
    sead::Random& r = pick(random);
    switch (pair.mode) {
    case 1:
        return drawInt(pair.a->range38, r);
    case 2:
        return drawInt(pair.b->range34, r);
    case 3: {
        const int32_t first = drawInt(pair.a->range38, r);
        const int32_t sum = static_cast<int32_t>(static_cast<uint32_t>(drawInt(pair.b->range34, r)) +
                                                 static_cast<uint32_t>(first));
        return sum < 0 ? 0 : sum;
    }
    default:
        return 0;
    }
}

// 0x00110B44
const RangeEntry* findRange(const RangeTable& table, const char* name, uint32_t key0, uint32_t key1) {
    int32_t low = 0;
    int32_t high = table.header->count - 1;
    if (high < 0)
        return nullptr;
    const RangeName* found = nullptr;
    do {
        const int32_t mid = (low + high) / 2;
        const RangeName& n = table.names[mid];
        const int c = compareNames(name, n.name);
        if (c < 0)
            high = mid - 1;
        if (c > 0)
            low = mid + 1;
        if (c == 0) {
            found = &n;
            break;
        }
    } while (low <= high);
    if (!found)
        return nullptr;

    const int32_t first = found->first;
    const int32_t last = found->last;
    int32_t total = 0;
    for (int32_t i = first; i <= last; ++i)
        if (table.entries[i].weighted)
            total = static_cast<int32_t>(static_cast<uint32_t>(total) + table.entries[i].m0C);

    if (total > 0) {
        sead::Random random;   // 0x0010FD28: from the system tick
        const int32_t draw = static_cast<int32_t>((uint64_t(random.getU32()) * uint32_t(total)) >> 32);
        int32_t sum = 0;
        // Every entry's weight counts here, those not marked included.
        for (int32_t i = first; i <= last; ++i) {
            sum = static_cast<int32_t>(static_cast<uint32_t>(sum) + table.entries[i].m0C);
            if (draw <= sum)
                return &table.entries[i];
        }
        return nullptr;
    }

    const RangeEntry* best = nullptr;
    int32_t bestScore = -1;
    for (int32_t i = first; i <= last; ++i) {
        const RangeEntry& e = table.entries[i];
        if (e.m0C == key0 && e.m14 == key1)
            return &e;
        int32_t score;
        if (e.m0C == kAnyKey) {
            if (e.m14 == kAnyKey)
                score = 1;
            else
                score = e.m14 == key1 ? 10 : 0;
        } else {
            if (e.m14 != kAnyKey)
                continue;
            score = e.m0C == key0 ? 10 : 0;
        }
        if (bestScore < score) {
            bestScore = score;
            best = &e;
        }
    }
    return best;
}

}  // namespace sound
}  // namespace albw
