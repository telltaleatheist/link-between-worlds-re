// The differential tests' side of upstream's linked functions (shared/upstream_linked.tsv, docs/upstream-linked.md): loads the
// library tests/upstream/upstream_run.py links from upstream's sources, and runs one call per line of stdin:
//
//     symbol ret kinds i0 i1 i2 i3 f0 .. f7 b0 b1 b2 b3 [globals]
//
// `ret` is v (nothing), i (an integer of 32 bits or fewer, or a 64-bit one) or f (a float); `kinds` is one letter per integer
// argument in order, I (the value as given, already extended to its type by the runner) or P (a pointer: 0x100 + buffer +
// (offset << 12), 0 for null), or `-`; the integer registers and float bit patterns are hex; buffers are hex bytes or `-`.
// `globals`, when given, is `-` or `symbol:hex,...`: the game globals the call uses (our definitions in src/game/globals,
// by symbol), written before the call.
// Each answer line is `r0 r1 s0 b0 b1 b2 b3 g`: the result's low and high words, the float result's bits, the buffers after,
// and the globals after (hex, in the order given, comma-separated, or `-`); or `fault` when the call stopped on a memory fault.
//
// The call goes through one pointer type with four 64-bit integer and eight float parameters: on the hosts the tests run on
// (the AAPCS64 and System V conventions: macOS, Linux), integer arguments take the integer registers in their order among
// integers and floats the float registers in their order among floats, whatever the order they are declared in, which is
// also how the original's r0-r3 and s0-s7 are assigned; unused registers are ignored. Windows x64 shares positions between the
// two kinds, so this does not hold there. The 3DS's float mode (flush to zero, default NaN) is set around every call.
#include <dlfcn.h>
#include <setjmp.h>
#include <signal.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../../src/crt/arm_float.h"

typedef uint64_t (*IntCall)(uint64_t, uint64_t, uint64_t, uint64_t, float, float, float, float, float, float, float, float);
typedef float (*FloatCall)(uint64_t, uint64_t, uint64_t, uint64_t, float, float, float, float, float, float, float, float);

static sigjmp_buf on_fault;
static void fault(int) { siglongjmp(on_fault, 1); }

static std::vector<uint8_t> unhex(const char* s) {
    std::vector<uint8_t> v;
    if (!strcmp(s, "-")) return v;
    for (size_t k = 0; s[k] && s[k + 1]; k += 2) {
        char two[3] = {s[k], s[k + 1], 0};
        v.push_back((uint8_t)strtoul(two, nullptr, 16));
    }
    return v;
}

int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "usage: upstream_cli LIBRARY < calls\n"); return 2; }
    void* lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) { fprintf(stderr, "upstream_cli: %s\n", dlerror()); return 3; }
    setvbuf(stdout, nullptr, _IOLBF, 0);
    signal(SIGSEGV, fault);    // a call that faults answers `fault` and the next call runs (the runner reports it)
    signal(SIGBUS, fault);    // a call that crashes leaves the answers before it readable
    static char line[1 << 20];
    while (fgets(line, sizeof line, stdin)) {
        std::vector<char*> tok;
        for (char* p = strtok(line, " \n"); p; p = strtok(nullptr, " \n")) tok.push_back(p);
        if (tok.size() < 19) continue;
        void* fn = dlsym(lib, tok[0]);
        if (!fn) { fprintf(stderr, "upstream_cli: no symbol %s\n", tok[0]); return 4; }
        const char ret = tok[1][0];
        const char* kinds = strcmp(tok[2], "-") ? tok[2] : "";
        uint32_t in[4];
        uint32_t fb[8];
        float f[8];
        std::vector<uint8_t> b[4];
        for (int k = 0; k < 4; k++) in[k] = (uint32_t)strtoul(tok[3 + k], nullptr, 16);
        for (int k = 0; k < 8; k++) { fb[k] = (uint32_t)strtoul(tok[7 + k], nullptr, 16); memcpy(&f[k], &fb[k], 4); }
        for (int k = 0; k < 4; k++) b[k] = unhex(tok[15 + k]);
        std::vector<std::pair<uint8_t*, size_t>> globals;
        if (tok.size() > 19 && strcmp(tok[19], "-")) {
            for (char* g = strtok(tok[19], ","); g; g = strtok(nullptr, ",")) {
                char* colon = strchr(g, ':');
                if (!colon) { fprintf(stderr, "upstream_cli: bad global %s\n", g); return 5; }
                *colon = 0;
                uint8_t* at = (uint8_t*)dlsym(lib, g);
                if (!at) { fprintf(stderr, "upstream_cli: no global %s\n", g); return 4; }
                const std::vector<uint8_t> v = unhex(colon + 1);
                memcpy(at, v.data(), v.size());
                globals.push_back({at, v.size()});
            }
        }
        uint64_t a[4] = {0, 0, 0, 0};
        for (int k = 0; k < 4 && kinds[k]; k++) {
            if (kinds[k] == 'P') {
                const uint32_t v = in[k];
                a[k] = v == 0 ? 0 : (uint64_t)(uintptr_t)(b[(v - 0x100) & 0xFFF].data() + ((v - 0x100) >> 12));
            } else {
                a[k] = in[k];
            }
        }
        uint64_t r = 0;
        float s = 0;
        const uint64_t mode = albw_float_mode_set();
        if (sigsetjmp(on_fault, 1)) {
            albw_float_mode_put(mode);
            printf("fault\n");
            continue;
        }
        if (ret == 'f') s = ((FloatCall)fn)(a[0], a[1], a[2], a[3], f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7]);
        else r = ((IntCall)fn)(a[0], a[1], a[2], a[3], f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7]);
        albw_float_mode_put(mode);
        uint32_t sb;
        memcpy(&sb, &s, 4);
        printf("%x %x %x", (uint32_t)r, (uint32_t)(r >> 32), sb);
        for (int k = 0; k < 4; k++) {
            printf(" ");
            if (b[k].empty()) printf("-");
            for (uint8_t x : b[k]) printf("%02x", x);
        }
        printf(" ");
        if (globals.empty()) printf("-");
        for (size_t k = 0; k < globals.size(); k++) {
            if (k) printf(",");
            for (size_t j = 0; j < globals[k].second; j++) printf("%02x", globals[k].first[j]);
        }
        printf("\n");
    }
    return 0;
}
