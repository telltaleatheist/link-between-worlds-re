// Tests of the program's float modes (src/platform/system/float_mode.h, docs/arm-arithmetic.md "Our program's threads"): a
// thread that runs the game's code flushes denormals as the 3DS's VFP did, and a platform thread (SDL's audio device
// callback, on the dummy driver) keeps the host's default. Prints one line per failed check and a summary line.
#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

#include <SDL3/SDL.h>

#include "../../src/platform/audio/audio_output.h"
#include "../../src/platform/system/float_mode.h"
#include "../native/quiet_faults.h"

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                          \
    do {                                                                           \
        g_checks++;                                                                \
        if (!(cond)) {                                                             \
            g_failed++;                                                            \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);                \
        }                                                                          \
    } while (0)

// Half the smallest normal, as a result: the smallest normal times 0.5. Flushed to zero on a thread in the 3DS's mode.
static uint32_t half_smallest_normal() {
    volatile float n = albw_f32_from_bits(0x00800000u);
    volatile float h = 0.5f;
    volatile float r = n * h;
    return albw_f32_bits(r);
}

static void test_game_thread() {
    bool ok = false, in = false, before = true;
    uint32_t out = 1;
    std::string why = "unset";
    std::thread t([&] {
        albw::enter_platform_float_mode();        // whatever this thread inherited (Linux copies the creator's mode)
        before = albw::float_mode_flushes();
        why.clear();
        ok = albw::enter_game_float_mode(&why);
        in = albw::float_mode_flushes();
        out = half_smallest_normal();
    });
    t.join();
    CHECK(!before, "a thread in the host's default mode does not flush a denormal operand");
    CHECK(ok && why.empty(), "enter_game_float_mode reports the 3DS's mode as set");
    CHECK(in, "in the game's mode a denormal operand is read as zero");
    CHECK(out == 0, "in the game's mode a denormal result is written as zero");
}

static void test_platform_thread() {
    bool game = false, plat = true;
    uint32_t out = 0;
    std::thread t([&] {
        albw::enter_game_float_mode(nullptr);
        game = albw::float_mode_flushes();
        albw::enter_platform_float_mode();
        plat = albw::float_mode_flushes();
        out = half_smallest_normal();
    });
    t.join();
    CHECK(game, "the thread was in the game's mode first");
    CHECK(!plat, "enter_platform_float_mode stops the flushing of denormal operands");
    CHECK(out == 0x00400000u, "and a denormal result is kept");
}

static void test_audio_device_thread() {
    const char* drv = SDL_getenv("SDL_AUDIO_DRIVER");
    if (!drv || strcmp(drv, "dummy")) { CHECK(false, "SDL_AUDIO_DRIVER is not dummy: refusing to open a sound device"); return; }
    const uint64_t saved = albw_float_mode_get();
    CHECK(albw::enter_game_float_mode(nullptr), "this thread (the game loop's) is in the game's mode");
    SDL_InitSubSystem(SDL_INIT_AUDIO);
    {
        albw_audio::AudioOutput out;          // opened from the game thread, so a Linux device thread inherits the game's mode
        CHECK(out.open(), "the dummy device opens");
        int seen = -1;
        for (int i = 0; i < 300 && seen < 0; i++) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            seen = out.device_thread_flushes();
        }
        CHECK(seen == 0, "the device thread's callback runs in the host's default mode (no flushing)");
        out.close();
    }
    CHECK(albw::float_mode_flushes(), "the game thread is still in the game's mode");
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    albw_float_mode_put(saved);
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {
        {"game_thread", test_game_thread},
        {"platform_thread", test_platform_thread},
        {"audio_device_thread", test_audio_device_thread},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("float_mode_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
