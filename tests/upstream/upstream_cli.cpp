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
// two kinds, so there the call follows the declared parameter order (`order` on the line; call_by_position). The 3DS's float mode (flush to zero, default NaN) is set around every call.
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#include <setjmp.h>
#include <signal.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

#include "../../src/crt/arm_float.h"
#include "../native/quiet_faults.h"

typedef uint64_t (*IntCall)(uint64_t, uint64_t, uint64_t, uint64_t, float, float, float, float, float, float, float, float);
typedef float (*FloatCall)(uint64_t, uint64_t, uint64_t, uint64_t, float, float, float, float, float, float, float, float);

#ifdef _WIN32
// Windows has no sigsetjmp and no SIGBUS, and a handler runs once (each call sets it again).
typedef jmp_buf FaultJump;
#define FAULT_SET(b) setjmp(b)
#define FAULT_JUMP(b) longjmp(b, 1)
static void* load_library(const char* path) { return (void*)LoadLibraryA(path); }
static void* find_symbol(void* lib, const char* name) { return (void*)GetProcAddress((HMODULE)lib, name); }
static std::string load_error() { return "LoadLibrary failed (" + std::to_string(GetLastError()) + ")"; }
#else
typedef sigjmp_buf FaultJump;
#define FAULT_SET(b) sigsetjmp(b, 1)
#define FAULT_JUMP(b) siglongjmp(b, 1)
static void* load_library(const char* path) { return dlopen(path, RTLD_NOW | RTLD_LOCAL); }
static void* find_symbol(void* lib, const char* name) { return dlsym(lib, name); }
static std::string load_error() { return dlerror(); }
#endif

static FaultJump on_fault;
static void fault(int) { FAULT_JUMP(on_fault); }

#ifdef _WIN32
// Windows x64 gives each parameter the register of its position (the first four: RCX, RDX, R8, R9 for an integer, XMM0 to XMM3 for a
// float) and the rest the stack, so the call has to follow the function's declared parameter order, which the line gives as `order`
// (i or f for each parameter). The first four positions are a template over which of them are floats.
template <bool Fl> static typename std::conditional<Fl, float, uint64_t>::type slot(uint64_t v) {
    if (Fl) { float f; uint32_t b = (uint32_t)v; memcpy(&f, &b, 4); return (typename std::conditional<Fl, float, uint64_t>::type)f; }
    return (typename std::conditional<Fl, float, uint64_t>::type)v;
}
template <typename R, int M> static R call_pos(void* fn, const uint64_t* p) {
    typedef R (*F)(typename std::conditional<(M & 1) != 0, float, uint64_t>::type, typename std::conditional<(M & 2) != 0, float, uint64_t>::type,
                   typename std::conditional<(M & 4) != 0, float, uint64_t>::type, typename std::conditional<(M & 8) != 0, float, uint64_t>::type,
                   uint64_t, uint64_t, uint64_t, uint64_t);
    return ((F)fn)(slot<(M & 1) != 0>(p[0]), slot<(M & 2) != 0>(p[1]), slot<(M & 4) != 0>(p[2]), slot<(M & 8) != 0>(p[3]), p[4], p[5], p[6], p[7]);
}
template <typename R> static R call_by_position(void* fn, const uint64_t* p, int mask) {
    switch (mask) {
#define POS(m) case m: return call_pos<R, m>(fn, p);
    POS(0) POS(1) POS(2) POS(3) POS(4) POS(5) POS(6) POS(7) POS(8) POS(9) POS(10) POS(11) POS(12) POS(13) POS(14) POS(15)
#undef POS
    }
    return R();
}
#endif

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
    void* lib = load_library(argv[1]);
    if (!lib) { fprintf(stderr, "upstream_cli: %s\n", load_error().c_str()); return 3; }
#ifdef _WIN32
    static char out_buffer[1 << 16];   // the C runtime of Windows refuses a line-buffered stream with no buffer; each line is flushed below
    setvbuf(stdout, out_buffer, _IOFBF, sizeof out_buffer);
#else
    setvbuf(stdout, nullptr, _IOLBF, 0);
#endif
    albw_test::installQuietFaults();   // a fault outside a call ends the program with its code
    static char line[1 << 20];
    while (fgets(line, sizeof line, stdin)) {
        std::vector<char*> tok;
        for (char* p = strtok(line, " \n"); p; p = strtok(nullptr, " \n")) tok.push_back(p);
        if (tok.size() < 19) continue;
        void* fn = find_symbol(lib, tok[0]);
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
                uint8_t* at = (uint8_t*)find_symbol(lib, g);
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
        if (FAULT_SET(on_fault)) {
            albw_float_mode_put(mode);
            albw_test::installQuietFaults();
            printf("fault\n");
            fflush(stdout);
            continue;
        }
        signal(SIGSEGV, fault);   // a call that faults on memory answers `fault` and the next call runs (the runner reports it)
#ifdef SIGBUS
        signal(SIGBUS, fault);
#endif
#ifdef _WIN32
        uint64_t pos[8] = {0, 0, 0, 0, 0, 0, 0, 0};   // the arguments by position
        int mask = 0, ni = 0, nf = 0;
        const char* order = tok.size() > 20 && strcmp(tok[20], "-") ? tok[20] : "";
        for (int k = 0; k < 8 && order[k]; k++) {
            if (order[k] == 'f') { pos[k] = fb[nf++ & 7]; if (k < 4) mask |= 1 << k; }
            else pos[k] = a[ni++ & 3];
        }
        if (ret == 'f') s = call_by_position<float>(fn, pos, mask);
        else r = call_by_position<uint64_t>(fn, pos, mask);
#else
        if (ret == 'f') s = ((FloatCall)fn)(a[0], a[1], a[2], a[3], f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7]);
        else r = ((IntCall)fn)(a[0], a[1], a[2], a[3], f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7]);
#endif
        albw_float_mode_put(mode);
        albw_test::installQuietFaults();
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
        fflush(stdout);
    }
    return 0;
}
