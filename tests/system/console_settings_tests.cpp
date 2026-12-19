// Tests of the console's settings (src/platform/system/console_settings): the [console] table read over the defaults,
// and the answers the game's nn::cfg reads get. Nothing is read from or written to disk.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../../src/platform/system/console_settings.h"
#include "../native/quiet_faults.h"

using namespace albw_system;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

// The answers with nothing set: what a US console gives this US copy.
static void test_console_defaults() {
    ConsoleSettings s;
    CHECK(s.region() == 1, "the region is the Americas (1)");
    CHECK(s.language() == 1, "the language is English (1)");
    CHECK(s.country() == 49, "the country is the United States (49)");
    CHECK(s.eulaAgreed(), "the user agreement is accepted");
    CHECK(!s.restrictionBit5(), "no parental restriction");
    uint8_t name[albw::SystemSettings::kUserNameSize];
    memset(name, 0xA5, sizeof(name));
    s.userName(name);
    const uint8_t link[] = {'L', 0, 'i', 0, 'n', 0, 'k', 0};
    bool rest = true;
    for (size_t i = sizeof(link); i < sizeof(name); ++i)
        rest = rest && name[i] == 0;
    CHECK(memcmp(name, link, sizeof(link)) == 0 && rest, "the user name is \"Link\" in UTF-16, the rest zero");
    std::vector<uint8_t> address(albw::SystemSettings::kSimpleAddressSize, 0xA5);
    s.simpleAddress(address.data());
    bool zero = true;
    for (size_t i = 0; i < address.size(); ++i)
        zero = zero && (i == 3 ? address[i] == 49 : address[i] == 0);
    CHECK(zero, "the address holds the country at +3 and zeros everywhere else");
    float stereo[8];
    s.stereoCamera(reinterpret_cast<uint8_t*>(stereo));
    CHECK(stereo[0] == 62.0f && stereo[4] == 10.0f && stereo[7] == 21.57f, "the stereo camera settings' defaults");
}

static void test_console_config() {
    std::vector<std::string> pr;
    ConsoleSettingsConfig c = parse_console_config(
        "[console]\nlanguage = \"spanish\"\nuser_name = \"Zelda\"\nregion = 2\ncountry = 110\nstate = 7\n"
        "eula_accepted = false\nparental_restriction = true\n",
        &pr);
    ConsoleSettings s(c);
    CHECK(pr.empty(), "every key is read without a problem");
    CHECK(s.language() == 5 && s.region() == 2 && s.country() == 110, "the language, region and country are read");
    CHECK(!s.eulaAgreed() && s.restrictionBit5(), "both flags are read");
    std::vector<uint8_t> address(albw::SystemSettings::kSimpleAddressSize, 0xA5);
    s.simpleAddress(address.data());
    CHECK(address[2] == 7 && address[3] == 110, "the state and country go in the address's first word");
    uint8_t name[albw::SystemSettings::kUserNameSize];
    s.userName(name);
    CHECK(name[0] == 'Z' && name[8] == 'a' && name[10] == 0 && name[11] == 0, "the name is read");

    for (int i = 0; i < 12; ++i) {
        c = parse_console_config(std::string("[console]\nlanguage = \"") + console_language_name(i) + "\"\n", &pr);
        CHECK(c.language == i && pr.empty(), "each language name gives its number");
    }
    c = parse_console_config("[console]\nlanguage = \"klingon\"\n", &pr);
    CHECK(c.language == 1 && pr.size() == 1, "an unknown language keeps English and is reported");
    c = parse_console_config("[console]\nregion = 7\ncountry = 256\nstate = -1\n", &pr);
    CHECK(c.region == 1 && c.country == 49 && c.state == 0 && pr.size() == 3, "values out of range keep the defaults");
    c = parse_console_config("[console]\neula_accepted = 1\nuser_name = 5\n", &pr);
    CHECK(c.eula_accepted && c.user_name == "Link" && pr.size() == 2, "values of the wrong kind keep the defaults");
    c = parse_console_config("[console]\nstereo_camera = \"1 2 3 4 5.5 6 7 -8e1\"\n", &pr);
    CHECK(pr.empty() && c.stereo_camera[4] == 5.5f && c.stereo_camera[7] == -80.0f, "eight numbers are read");
    for (const char* bad : {"\"1 2 3\"", "\"1 2 3 4 5 6 7 8 9\"", "\"1 2 x 4 5 6 7 8\"", "5"}) {
        c = parse_console_config(std::string("[console]\nstereo_camera = ") + bad + "\n", &pr);
        CHECK(pr.size() == 1 && c.stereo_camera[4] == 10.0f, "anything but eight numbers keeps the defaults");
    }
    c = parse_console_config("[console]\nnickname = \"x\"\n[clock]\nstall_cap_ms = 100\n", &pr);
    CHECK(pr.size() == 1 && pr[0].find("console.nickname") == 0,
          "an unknown key is ignored and reported; other tables are left alone");

    std::string sec = console_default_settings_section();
    c = parse_console_config(sec, &pr);
    ConsoleSettingsConfig d;
    CHECK(pr.empty() && c.language == d.language && c.user_name == d.user_name && c.region == d.region &&
              c.country == d.country && c.state == d.state && c.eula_accepted == d.eula_accepted &&
              c.parental_restriction == d.parental_restriction &&
              memcmp(c.stereo_camera, d.stereo_camera, sizeof d.stereo_camera) == 0,
          "the commented default section reads back as the defaults");
    CHECK(sec.find("[console]") != std::string::npos && sec.find('#') == 0, "and it starts with a comment");
}

// Names past ten characters are cut there; characters outside the BMP take two units; the 0x18 bytes are never passed.
static void test_console_names() {
    std::vector<std::string> pr;
    ConsoleSettingsConfig c = parse_console_config("[console]\nuser_name = \"ABCDEFGHIJKLMN\"\n", &pr);
    CHECK(pr.size() == 1, "a name past ten characters is reported");
    ConsoleSettings s(c);
    uint8_t name[albw::SystemSettings::kUserNameSize + 4];
    memset(name, 0xA5, sizeof(name));
    s.userName(name);
    CHECK(name[18] == 'J' && name[20] == 0 && name[22] == 0, "ten characters kept, the rest of the 0x18 bytes zero");
    CHECK(name[24] == 0xA5 && name[27] == 0xA5, "nothing written past 0x18 bytes");

    c = parse_console_config("[console]\nuser_name = \"\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80\"\n", &pr);   // é € 😀
    ConsoleSettings u(c);
    u.userName(name);
    CHECK(pr.empty(), "a name in UTF-8 is read");
    CHECK(name[0] == 0xE9 && name[1] == 0 && name[2] == 0xAC && name[3] == 0x20, "two- and three-byte characters");
    CHECK(name[4] == 0x3D && name[5] == 0xD8 && name[6] == 0x00 && name[7] == 0xDE, "a four-byte one as a surrogate pair");

    c = parse_console_config("[console]\nuser_name = \"\xFF" "A\"\n", &pr);
    ConsoleSettings m(c);
    m.userName(name);
    CHECK(name[0] == 0xFD && name[1] == 0xFF && name[2] == 'A', "a malformed byte becomes U+FFFD");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T {
        const char* name;
        void (*fn)();
    };
    static const T tests[] = {
        {"console_defaults", test_console_defaults}, {"console_config", test_console_config},
        {"console_names", test_console_names},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++)
            want = want || !strcmp(argv[i], t.name);
        if (!want)
            continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("console_settings_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
