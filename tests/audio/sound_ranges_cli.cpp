// tests/differential/test_sound_ranges.py's side of src/game/sound/sound_ranges.cpp: each line on stdin is one call,
// each answer line what it gave. Numbers are hex; texts are hex bytes ('-' for none). The 3DS's float mode is set.
//
//   draw <fn> <mode> <given> <r0..r3> <d0..d3> <a: m0C m14 f20 f24 f28 f2C f30 f34 r38 r3A w42> <b: f1C f20 f24 f28 f2C f30 r34 r36>
//     fn 30, 28, 20 or 38; given 0 passes no generator (the default one, d0..d3, is used). Answers: the result's bits,
//     the given generator's state, the default's state.
//   find <name> <key0> <key1> <count> <n> [<m00> <name> <first> <last>]*n <e> [<m0C> <m14> <w42>]*e
//     Answers: the index of the entry found (-1 for none) and the system tick the next call would read.
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "../native/quiet_faults.h"
#include "../../src/crt/arm_float.h"
#include "../../src/game/sdk/ctr_host.h"
#include "../../src/game/sead/random.h"
#include "../../src/game/sound/sound_ranges.h"

using namespace albw::sound;

namespace {

uint32_t hexWord(std::istream& in) {
    std::string w;
    in >> w;
    return static_cast<uint32_t>(std::stoul(w, nullptr, 16));
}

float hexFloat(std::istream& in) { return albw_f32_from_bits(hexWord(in)); }

std::string hexText(std::istream& in) {
    std::string w;
    in >> w;
    std::string out;
    if (w == "-")
        return out;
    for (size_t i = 0; i + 1 < w.size(); i += 2)
        out += static_cast<char>(std::stoul(w.substr(i, 2), nullptr, 16));
    return out;
}

void readState(std::istream& in, sead::Random& r) {
    for (uint32_t& s : r.state)
        s = hexWord(in);
}

void printState(const sead::Random& r) {
    for (uint32_t s : r.state)
        std::printf(" %x", s);
}

}  // namespace

int main() {
    albw_test::installQuietFaults();
    albw_float_mode_set();
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string op;
        in >> op;
        if (op == "draw") {
            const uint32_t fn = hexWord(in);
            RangePair pair;
            pair.mode = static_cast<uint8_t>(hexWord(in));
            const bool given = hexWord(in) != 0;
            sead::Random random;
            readState(in, random);
            readState(in, defaultRandom());
            RangeEntry a;
            RangeEntryB b;
            a.m0C = hexWord(in);
            a.m14 = hexWord(in);
            for (float* f : {&a.range20[0], &a.range20[1], &a.range28[0], &a.range28[1], &a.range30[0], &a.range30[1]})
                *f = hexFloat(in);
            a.range38[0] = static_cast<int16_t>(hexWord(in));
            a.range38[1] = static_cast<int16_t>(hexWord(in));
            a.weighted = static_cast<uint8_t>(hexWord(in));
            for (float* f : {&b.range1C[0], &b.range1C[1], &b.range24[0], &b.range24[1], &b.range2C[0], &b.range2C[1]})
                *f = hexFloat(in);
            b.range34[0] = static_cast<int16_t>(hexWord(in));
            b.range34[1] = static_cast<int16_t>(hexWord(in));
            pair.a = &a;
            pair.b = &b;
            sead::Random* r = given ? &random : nullptr;
            uint32_t result = 0;
            if (fn == 0x30)
                result = albw_f32_bits(drawRange30(pair, r));
            else if (fn == 0x28)
                result = albw_f32_bits(drawRange28(pair, r));
            else if (fn == 0x20)
                result = albw_f32_bits(drawRange20(pair, r));
            else
                result = static_cast<uint32_t>(drawRange38(pair, r));
            std::printf("%x", result);
            printState(random);
            printState(defaultRandom());
            std::printf("\n");
        } else if (op == "find") {
            const std::string name = hexText(in);
            const uint32_t key0 = hexWord(in);
            const uint32_t key1 = hexWord(in);
            RangeTableHeader header;
            header.count = static_cast<int32_t>(hexWord(in));
            const uint32_t n = hexWord(in);
            std::vector<std::string> texts(n);
            std::vector<RangeName> names(n);
            for (uint32_t i = 0; i < n; ++i) {
                names[i].m00 = hexWord(in);
                texts[i] = hexText(in);
                names[i].first = static_cast<int16_t>(hexWord(in));
                names[i].last = static_cast<int16_t>(hexWord(in));
            }
            for (uint32_t i = 0; i < n; ++i)
                names[i].name = texts[i].c_str();
            const uint32_t e = hexWord(in);
            std::vector<RangeEntry> entries(e);
            for (RangeEntry& x : entries) {
                x.m0C = hexWord(in);
                x.m14 = hexWord(in);
                x.weighted = static_cast<uint8_t>(hexWord(in));
            }
            RangeTable table;
            table.header = &header;
            table.names = names.data();
            table.entries = entries.data();
            albw::sdk::resetStandIns();
            const RangeEntry* got = findRange(table, name.c_str(), key0, key1);
            const long index = got ? static_cast<long>(got - entries.data()) : -1;
            std::printf("%ld %llx\n", index, static_cast<unsigned long long>(nn::os::GetSystemTick()));
        } else {
            std::printf("?\n");
        }
        std::fflush(stdout);
    }
    return 0;
}
