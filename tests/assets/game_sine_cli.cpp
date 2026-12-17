// Reads triples of angles (table units, as hex float bits) from stdin, one triple per line, and prints the matrix words as hex:
// the differential test compares them with the original's 003E1F40 run in Unicorn. With the argument `table` it prints the
// generated table instead. With a file name it compares the generated table with the game's at 006A6D54 and prints the count of
// differing words.
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <vector>
#include <vector>
#include "../native/quiet_faults.h"
#include "../../src/crt/game_sine.h"

// SHA-256 of a byte string (for the table's hash, so a machine without a hashing tool can print it).
static void sha256(const uint8_t* d, size_t n, uint8_t out[32]) {
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::vector<uint8_t> m(d, d + n);
    m.push_back(0x80);
    while (m.size() % 64 != 56) m.push_back(0);
    const uint64_t bits = (uint64_t)n * 8;
    for (int i = 7; i >= 0; i--) m.push_back((uint8_t)(bits >> (8 * i)));
    for (size_t o = 0; o < m.size(); o += 64) {
        uint32_t w[64];
        for (int i = 0; i < 16; i++) w[i] = (uint32_t)m[o + 4 * i] << 24 | (uint32_t)m[o + 4 * i + 1] << 16 | (uint32_t)m[o + 4 * i + 2] << 8 | m[o + 4 * i + 3];
        auto rr = [](uint32_t x, int k) { return (x >> k) | (x << (32 - k)); };
        for (int i = 16; i < 64; i++) {
            const uint32_t s0 = rr(w[i - 15], 7) ^ rr(w[i - 15], 18) ^ (w[i - 15] >> 3), s1 = rr(w[i - 2], 17) ^ rr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], dd = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; i++) {
            const uint32_t t1 = hh + (rr(e, 6) ^ rr(e, 11) ^ rr(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
            const uint32_t t2 = (rr(a, 2) ^ rr(a, 13) ^ rr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            hh = g; g = f; f = e; e = dd + t1; dd = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += dd; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    for (int i = 0; i < 8; i++) for (int j = 0; j < 4; j++) out[4 * i + j] = (uint8_t)(h[i] >> (24 - 8 * j));
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    if (argc > 1 && !strcmp(argv[1], "hash")) {
        // the generated table as 4,096 little-endian bytes: its SHA-256
        const albw_crt::GameSineRow* t = albw_crt::game_sine_rows();
        uint8_t bytes[4096], dg[32];
        for (int i = 0; i < 256; i++) for (int k = 0; k < 4; k++) { uint32_t w; memcpy(&w, (const float*)&t[i] + k, 4); for (int j = 0; j < 4; j++) bytes[i * 16 + k * 4 + j] = (uint8_t)(w >> (8 * j)); }
        sha256(bytes, sizeof bytes, dg);
        for (int i = 0; i < 32; i++) printf("%02x", dg[i]);
        printf("\n");
        return 0;
    }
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
