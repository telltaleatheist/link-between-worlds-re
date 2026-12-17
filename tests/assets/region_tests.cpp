// Tests of find_region (src/platform/assets/region) on made-up RomFS file lists: no game files, only the folder names the game and
// another project's notes give (docs/regions.md). Every expectation is read off the list by hand.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../../src/platform/assets/message.h"
#include "../../src/platform/assets/region.h"
#include "../native/quiet_faults.h"

using namespace albw_assets;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

typedef std::vector<std::string> L;

static L common() { return {"/Common/a.szs", "/World/Shader/x.bsm", "/Sound/y.bcsar"}; }
static L add(L a, const L& b) { a.insert(a.end(), b.begin(), b.end()); return a; }

static void test_rg_us() {
    RegionInfo r = find_region(add(common(), {"/US/RegionBoot.szs", "/US/LanguageBoot.szs", "/US_French/m.szs", "/US_English/m.szs", "/US_Spanish/m.szs"}));
    CHECK(r.region == "US" && r.boot_archive == "/US/RegionBoot.szs", "the US release: region and boot archive");
    CHECK(r.language_folders == L({"US_English", "US_French", "US_Spanish"}), "three language folders, in name order");
    std::string chosen = choose_language(r.language_folders, "", "es_ES");
    CHECK(chosen == "US_Spanish", "the language choice reads them");
}

static void test_rg_eu() {
    // EU-shaped: the five languages of the European release
    RegionInfo r = find_region(add(common(), {"/EU/RegionBoot.szs", "/EU/LanguageBoot.szs", "/EU_Spanish/m.szs", "/EU_German/m.szs", "/EU_English/m.szs",
                                              "/EU_Italian/m.szs", "/EU_French/m.szs"}));
    CHECK(r.region == "EU" && r.boot_archive == "/EU/RegionBoot.szs", "the European release: the boot archive is found under EU");
    CHECK(r.language_folders == L({"EU_English", "EU_French", "EU_German", "EU_Italian", "EU_Spanish"}), "five language folders");
    CHECK(choose_language(r.language_folders, "", "de_AT") == "EU_German", "German is chosen from a European copy");
    // a region this code has never heard of works the same
    RegionInfo j = find_region(add(common(), {"/JP/RegionBoot.szs", "/JP_Japanese/m.szs"}));
    CHECK(j.region == "JP" && j.language_folders == L({"JP_Japanese"}), "any region name");
    RegionInfo k = find_region({"/XX/RegionBoot.szs", "/XX_Klingon/m.szs", "/XX_English/m.szs"});
    CHECK(k.region == "XX" && k.language_folders.size() == 2, "a made-up region");
}

static void test_rg_odd() {
    CHECK(find_region({}).region.empty() && find_region({}).language_folders.empty(), "nothing: empty");
    RegionInfo n = find_region(add(common(), {"/EU_English/m.szs", "/EU_French/m.szs"}));
    CHECK(n.region == "EU" && n.boot_archive.empty() && n.language_folders.size() == 2, "no boot archive: the region from the language folders' shared prefix");
    RegionInfo m = find_region({"/US_English/m.szs", "/EU_French/m.szs"});
    CHECK(m.region.empty() && m.language_folders.empty(), "two prefixes and no boot archive: no guess");
    RegionInfo o = find_region({"/EU/RegionBoot.szs", "/EU_English/m.szs", "/US_French/m.szs", "/US/RegionBoot.szs"});
    CHECK(o.region == "EU" && o.language_folders == L({"EU_English"}), "two boot archives: the first by name, and only its own languages");
    RegionInfo p = find_region({"/EU/RegionBoot.szs", "/EU/sub/RegionBoot.szs", "/EU_x/RegionBoot.szs", "/EU_German", "/EU_Italian/"});
    CHECK(p.region == "EU", "a region folder is not a language folder");
    CHECK(p.language_folders == L({"EU_x"}), "only folders that hold a file count (a bare name or a trailing slash holds none)");
    RegionInfo q = find_region({"/../EU/RegionBoot.szs", "//EU/RegionBoot.szs", "/./EU/RegionBoot.szs", "EU/RegionBoot.szs", "/", "", "/EU//RegionBoot.szs"});
    CHECK(q.region.empty(), "odd paths are ignored");
    RegionInfo s = find_region({"/_English/m.szs", "/EU_/m.szs", "/_/m.szs", "/EU/RegionBoot.szs"});
    CHECK(s.region == "EU" && s.language_folders.empty(), "names with an empty side of the underscore are not language folders");
    RegionInfo u = find_region({"/EU_x/RegionBoot.szs", "/EU_x/m.szs"});
    CHECK(u.region == "EU" && u.boot_archive.empty() && u.language_folders == L({"EU_x"}), "a folder with an underscore holding RegionBoot.szs is not the region folder");
    RegionInfo v = find_region({"/./RegionBoot.szs", "/../RegionBoot.szs", "/EU_English/m.szs"});
    CHECK(v.region == "EU" && v.boot_archive.empty(), "dot and dot-dot folders are not regions");
    RegionInfo t = find_region({"/eu/RegionBoot.szs", "/EU_English/m.szs"});
    CHECK(t.region == "eu" && t.language_folders.empty(), "names are case-sensitive, as the files are");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); } tests[] = {{"rg_us", test_rg_us}, {"rg_eu", test_rg_eu}, {"rg_odd", test_rg_odd}};
    int ran = 0;
    for (const T& t : tests)
        if (argc < 2 || strcmp(argv[1], t.name) == 0) { t.fn(); ran++; }
    printf("region_tests: %d tests, %d checks, %d failed\n", ran, g_checks, g_failed);
    return g_failed ? 1 : 0;
}
