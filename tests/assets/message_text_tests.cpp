// Tests of message_display_text (src/platform/assets/message_text): a made-up Message in, the text a box shows out.
#include <cstdio>
#include <cstring>
#include <string>

#include "../../src/platform/assets/message_text.h"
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

static MsgRun text(const char* s) { MsgRun r; r.text = s; return r; }
static MsgRun tag(uint16_t group, uint16_t type, std::vector<uint8_t> params = {}, bool closing = false) {
    MsgRun r;
    r.is_tag = true;
    r.tag.group = group;
    r.tag.type = type;
    r.tag.params = std::move(params);
    r.tag.closing = closing;
    return r;
}
static Message msg(std::vector<MsgRun> runs) { Message m; m.runs = std::move(runs); return m; }

static void test_mt_plain() {
    MessageTextReport rep;
    CHECK(message_display_text(msg({text("Hello\nworld")}), &rep) == "Hello\nworld" && rep.markers == 0 && rep.dropped == 0 && !rep.only_markers, "text and line breaks as they stand");
    CHECK(message_display_text(msg({}), &rep) == "" && !rep.only_markers, "an empty message");
}

static void test_mt_tags() {
    MessageTextReport rep;
    // a color around a word: the tags draw nothing, the word stays
    CHECK(message_display_text(msg({text("A"), tag(0, 3, {9, 0}), text("B"), tag(0, 3, {0xFF, 0xFF}), text("C")}), &rep) == "ABC" && rep.dropped == 2 && rep.markers == 0, "color tags are dropped");
    // flow, wait and sound marks and closing tags are dropped too
    CHECK(message_display_text(msg({text("x"), tag(1, 7, {1, 0}), tag(1, 15), tag(0, 2, {100, 0}), tag(1, 3, {}, true)}), &rep) == "x" && rep.dropped == 4 && rep.markers == 0,
          "flow marks, a size and a closing tag are dropped");
    // a value tag becomes a marker; group 2 adds its first parameter byte
    CHECK(message_display_text(msg({text("User "), tag(1, 3)}), &rep) == "User {1.3}" && rep.markers == 1 && !rep.only_markers, "a name placeholder is a marker");
    CHECK(message_display_text(msg({text("in "), tag(2, 1, {13, 0, 0, 0xCD}), text("!")}), &rep) == "in {2.1:13}!", "a place placeholder carries its id");
    CHECK(message_display_text(msg({tag(1, 5, {0, 0, 0xFF, 0xFF, 0, 0xCD})}), &rep) == "{1.5}" && rep.only_markers, "a message of only a marker is set by game code");
    CHECK(message_display_text(msg({text("+"), tag(1, 5)}), &rep) == "+{1.5}" && !rep.only_markers, "a marker beside text is not only a marker");
    CHECK(message_display_text(msg({tag(1, 2), text("  \n"), tag(1, 4)}), &rep) == "{1.2}  \n{1.4}" && rep.markers == 2 && rep.only_markers, "spaces do not count as text");
    CHECK(message_display_text(msg({tag(7, 7), text("t")}), &rep) == "t" && rep.dropped == 1, "an unknown tag draws nothing");
}

// Color marks (only when asked for): a color tag with a number becomes kMsgColorBase + the number, the end value 0xFFFF becomes kMsgColorEnd.
static void test_mt_colors() {
    MessageTextReport rep;
    const std::string m9 = "\xF4\x8F\x80\x89", end = "\xF4\x8F\x84\x80";   // U+10F009, U+10F100
    const Message m = msg({text("A"), tag(0, 3, {9, 0}), text("B"), tag(0, 3, {0xFF, 0xFF}), text("C")});
    CHECK(message_display_text(m, &rep, true) == "A" + m9 + "B" + end + "C" && rep.colored == 2 && rep.dropped == 0, "a color tag and its end become marks");
    CHECK(message_display_text(m, &rep) == "ABC" && rep.colored == 0 && rep.dropped == 2, "without the flag the color tags are dropped as before");
    CHECK(message_display_text(msg({tag(0, 3, {0xFF, 0, 0, 0})}), &rep, true) == "" && rep.colored == 0 && rep.dropped == 1, "a color tag with four parameter bytes is dropped");
    CHECK(message_display_text(msg({tag(0, 3, {0x00, 0x01})}), &rep, true) == "" && rep.dropped == 1, "a color number past the marks' range is dropped");
    CHECK(message_display_text(msg({tag(0, 3, {0xFF, 0}), tag(0, 3, {0, 0})}), &rep, true).size() == 8 && rep.colored == 2, "numbers 255 and 0 are in range");
    CHECK(message_display_text(msg({tag(0, 3, {9, 0}, true)}), &rep, true) == "" && rep.dropped == 1, "a closing color tag is dropped");
    CHECK(message_display_text(msg({tag(0, 2, {9, 0})}), &rep, true) == "" && rep.dropped == 1, "a size tag is not a color");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {{"mt_plain", test_mt_plain}, {"mt_tags", test_mt_tags}, {"mt_colors", test_mt_colors}};
    int ran = 0;
    for (const T& t : tests)
        if (argc < 2 || strcmp(argv[1], t.name) == 0) { t.fn(); ran++; }
    if (!ran) { printf("FAILED no test named %s\n", argc > 1 ? argv[1] : "?"); return 1; }
    printf("message_text_tests: %d tests, %d checks, %d failed\n", ran, g_checks, g_failed);
    return g_failed ? 1 : 0;
}
