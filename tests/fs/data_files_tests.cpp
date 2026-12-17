// The data-file finder (src/platform/fs/data_files): the search order and the lookup, in made-up folders.
#include <SDL3/SDL.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "../../src/platform/fs/data_files.h"
#include "../native/quiet_faults.h"

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

static void put(const std::string& path, const char* text) {
    SDL_IOStream* f = SDL_IOFromFile(path.c_str(), "wb");
    SDL_WriteIO(f, text, strlen(text));
    SDL_CloseIO(f);
}

static void test_order() {
    auto d = albw_fs::data_search_dirs("/p/", "/e");
    CHECK(d.size() == 6 && d[0] == "/e/" && d[1] == "/p/" && d[2] == "/p/shared/" && d[3] == "/p/../shared/" && d[4] == "/p/../../shared/" && d[5] == "/p/../share/albw/",
          "the env folder first, then the program's folder and the shared folders around it");
    CHECK(albw_fs::data_search_dirs("/p/", nullptr).size() == 5 && albw_fs::data_search_dirs("/p/", "").size() == 5, "no env folder when unset or empty");
    CHECK(albw_fs::data_search_dirs("", nullptr).empty(), "nothing is searched without a base or env");
}

// The scratch folder holds the files this test makes; a run starts from nothing and leaves nothing, so it passes again in the same folder.
static void clear_scratch() {
    for (const char* f : {"dft_scratch/prog/x.csv", "dft_scratch/shared/x.csv", "dft_scratch/env/x.csv", "dft_scratch/prog", "dft_scratch/shared",
                          "dft_scratch/env", "dft_scratch"})
        SDL_RemovePath(f);
}

static void test_find() {
    clear_scratch();
    SDL_CreateDirectory("dft_scratch");
    SDL_CreateDirectory("dft_scratch/prog");
    SDL_CreateDirectory("dft_scratch/shared");
    SDL_CreateDirectory("dft_scratch/env");
    std::string out;
    CHECK(!albw_fs::find_data_file("dft_scratch/prog/", nullptr, "x.csv", &out), "nothing found when no folder has it");
    put("dft_scratch/shared/x.csv", "shared");
    CHECK(albw_fs::find_data_file("dft_scratch/prog/", nullptr, "x.csv", &out) && out == "dft_scratch/prog/../shared/x.csv", "found in the shared folder beside the program's");
    put("dft_scratch/prog/x.csv", "beside");
    CHECK(albw_fs::find_data_file("dft_scratch/prog/", nullptr, "x.csv", &out) && out == "dft_scratch/prog/x.csv", "a file beside the program wins over the shared one");
    put("dft_scratch/env/x.csv", "env");
    CHECK(albw_fs::find_data_file("dft_scratch/prog/", "dft_scratch/env", "x.csv", &out) && out == "dft_scratch/env/x.csv", "the env folder wins over both");
    CHECK(!albw_fs::find_data_file("dft_scratch/prog/", nullptr, "dft_scratch", &out), "a folder is not a file");
    clear_scratch();
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {{"dft_order", test_order}, {"dft_find", test_find}};
    int ran = 0;
    for (const T& t : tests)
        if (argc < 2 || strcmp(argv[1], t.name) == 0) { t.fn(); ran++; }
    if (!ran) { printf("FAILED no test named %s\n", argc > 1 ? argv[1] : "?"); return 1; }
    printf("data_files_tests: %d tests, %d checks, %d failed\n", ran, g_checks, g_failed);
    return g_failed ? 1 : 0;
}
