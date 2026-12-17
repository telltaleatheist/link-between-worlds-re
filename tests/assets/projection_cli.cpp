// The differential test's side of src/game/engine/projection_math.cpp: the same line format as tests/assets/leaf_cli.cpp (`name i0 i1 i2 i3
// f0..f7 b0 b1 b2 b3` in, `r0 r1 r2 r3 s0 b0 b1 b2 b3` out), with only the projection builders in its table.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "../native/quiet_faults.h"
#include "../../src/crt/arm_float.h"
#include "../../src/game/engine/projection_math.h"

using namespace albw;

struct Call {
    uint32_t i[4];
    uint32_t f[8];
    std::vector<uint8_t> b[4];
    uint32_t r[4] = {0, 0, 0, 0};
    uint32_t s0 = 0;
    // the memory an integer register points at: buffer (i - 0x100) & 0xFFF, that many bytes in (i - 0x100) >> 12
    uint8_t* PB(int reg) { if (i[reg] == 0) return nullptr; const uint32_t v = i[reg] - 0x100; return b[v & 0xFFF].data() + (v >> 12); }
    float* P(int reg) { return reinterpret_cast<float*>(PB(reg)); }
};

static std::vector<uint8_t> unhex(const std::string& s) {
    std::vector<uint8_t> v;
    if (s == "-") return v;
    for (size_t k = 0; k + 1 < s.size(); k += 2) v.push_back((uint8_t)strtoul(s.substr(k, 2).c_str(), nullptr, 16));
    return v;
}

static std::map<std::string, std::function<void(Call&)>> table() {
    std::map<std::string, std::function<void(Call&)>> t;
    t["projection_perspective_matrix"] = [](Call& c) { projection_perspective_matrix(c.PB(0), c.P(1)); };
    t["projection_frustum_matrix"] = [](Call& c) { projection_frustum_matrix(c.PB(0), c.P(1)); };
    t["projection_ortho_matrix"] = [](Call& c) { projection_ortho_matrix(c.PB(0), c.P(1)); };
    t["projection_finish_matrix"] = [](Call& c) { projection_finish_matrix(c.PB(0), c.P(1), c.P(2), c.i[3]); };
    t["mtx44_swap_first_rows"] = [](Call& c) { mtx44_swap_first_rows(c.P(0)); };
    return t;
}

int main() {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    const auto fns = table();
    char line[1 << 16];
    while (fgets(line, sizeof line, stdin)) {
        std::vector<std::string> tok;
        for (char* p = strtok(line, " \n"); p; p = strtok(nullptr, " \n")) tok.push_back(p);
        if (tok.size() < 17) continue;
        Call c;
        for (int k = 0; k < 4; k++) c.i[k] = (uint32_t)strtoul(tok[1 + k].c_str(), nullptr, 16);
        for (int k = 0; k < 8; k++) c.f[k] = (uint32_t)strtoul(tok[5 + k].c_str(), nullptr, 16);
        for (int k = 0; k < 4 && 13 + k < (int)tok.size(); k++) c.b[k] = unhex(tok[13 + k]);
        const auto it = fns.find(tok[0]);
        if (it == fns.end()) { fprintf(stderr, "unknown function %s\n", tok[0].c_str()); return 4; }
        {
            const uint64_t mode = albw_float_mode_set();
            it->second(c);
            albw_float_mode_put(mode);
        }
        printf("%x %x %x %x %x", c.r[0], c.r[1], c.r[2], c.r[3], c.s0);
        for (int k = 0; k < 4; k++) {
            printf(" ");
            if (c.b[k].empty()) printf("-");
            for (uint8_t x : c.b[k]) printf("%02x", x);
        }
        printf("\n");
    }
    return 0;
}
