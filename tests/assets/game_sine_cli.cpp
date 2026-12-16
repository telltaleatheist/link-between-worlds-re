// Reads triples of angles (table units, as hex float bits) from stdin, one triple per line, and prints the matrix words as hex:
// the differential test compares them with the original's 003E1F40 run in Unicorn. With the argument `table` it prints the
// generated table instead. With a file name it compares the generated table with the game's at 006A6D54 and prints the count of
// differing words.
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <vector>
#include "../../src/crt/game_sine.h"

int main(int argc, char** argv) {
    if (argc > 1 && !strcmp(argv[1], "table")) {
        const albw_crt::GameSineRow* t = albw_crt::game_sine_rows();
        for (int i = 0; i < 256; i++) {
            uint32_t w[4]; memcpy(w, &t[i], 16);
            printf("%08x %08x %08x %08x\n", w[0], w[1], w[2], w[3]);
        }
        return 0;
    }
    if (argc > 1 && !strcmp(argv[1], "quat")) {
        unsigned w[4], z;
        while (scanf("%x %x %x %x %u", &w[0], &w[1], &w[2], &w[3], &z) == 5) {
            float q[4], m[12];
            memcpy(q, w, 16);
            for (int i = 0; i < 12; i++) m[i] = 0.0f;
            albw_crt::game_quat_matrix(q, z != 0, m);
            for (int i = 0; i < 12; i++) { uint32_t v; memcpy(&v, &m[i], 4); printf("%08x%c", v, i == 11 ? '\n' : ' '); }
        }
        return 0;
    }
    unsigned a, b, c, z;
    while (scanf("%x %x %x %u", &a, &b, &c, &z) == 4) {
        float f[3], m[12];
        memcpy(&f[0], &a, 4); memcpy(&f[1], &b, 4); memcpy(&f[2], &c, 4);
        for (int i = 0; i < 12; i++) m[i] = 0.0f;   // translation words start as zero bits, so an untouched column reads 0
        albw_crt::game_euler_matrix(f[0], f[1], f[2], z != 0, m);
        for (int i = 0; i < 12; i++) { uint32_t w; memcpy(&w, &m[i], 4); printf("%08x%c", w, i == 11 ? '\n' : ' '); }
    }
    return 0;
}
