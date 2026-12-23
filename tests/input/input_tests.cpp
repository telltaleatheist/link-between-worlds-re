// Headless tests of src/platform/input: SDL's virtual joystick stands in for a pad, a key array for the keyboard.
// Prints one line per failed check and "input_tests: N checks, M failed". Exit status 1 when any failed.
// Run through tests/differential/test_input.py (and so tools/test_ledger.py); needs SDL_VIDEO_DRIVER=dummy and
// SDL_AUDIO_DRIVER=dummy in the environment, and opens no window and no audio device.
#include <SDL3/SDL.h>

#include <cstdio>
#include <new>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "../../src/platform/input/pad_input.h"
#include "../../src/platform/input/stick_repeat.h"
#include "../../src/platform/input/game_input_library.h"
#include "../native/quiet_faults.h"

using namespace albw_input;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                          \
    do {                                                                           \
        g_checks++;                                                                \
        if (!(cond)) {                                                             \
            g_failed++;                                                            \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);                \
        }                                                                          \
    } while (0)

static void pump(PadInput& in) {
    SDL_PumpEvents();
    SDL_Event e;
    while (SDL_PollEvent(&e)) in.handle_event(e);
}

struct VirtualPad {
    SDL_JoystickID id = 0;
    SDL_Joystick* joy = nullptr;
    VirtualPad() {
        SDL_VirtualJoystickDesc d;
        SDL_INIT_INTERFACE(&d);
        d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        d.naxes = SDL_GAMEPAD_AXIS_COUNT;
        d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        d.name = "test pad";
        id = SDL_AttachVirtualJoystick(&d);
        joy = id ? SDL_OpenJoystick(id) : nullptr;
    }
    ~VirtualPad() {
        if (joy) SDL_CloseJoystick(joy);
        if (id) SDL_DetachVirtualJoystick(id);
    }
    void button(SDL_GamepadButton b, bool down) { SDL_SetJoystickVirtualButton(joy, b, down); }
    void axis(SDL_GamepadAxis a, int v) { SDL_SetJoystickVirtualAxis(joy, a, (Sint16)v); }
    void release_all() {
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; b++) button((SDL_GamepadButton)b, false);
        for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT; a++)   // a trigger at rest is its range's minimum
            axis((SDL_GamepadAxis)a, (a == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || a == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) ? -32768 : 0);
    }
};

static const bool* no_keys() {
    static bool keys[SDL_SCANCODE_COUNT];
    memset(keys, 0, sizeof keys);
    return keys;
}

static void test_bit_layout() {
    CHECK(kA == 0x1 && kB == 0x2 && kSelect == 0x4 && kStart == 0x8, "A B Select Start bits 0 to 3");
    CHECK(kDpadRight == 0x10 && kDpadLeft == 0x20 && kDpadUp == 0x40 && kDpadDown == 0x80, "D-pad bits 4 to 7");
    CHECK(kR == 0x100 && kL == 0x200 && kX == 0x400 && kY == 0x800, "R L X Y bits 8 to 11");
    CHECK(kZL == 0x4000 && kZR == 0x8000, "ZL ZR bits 14 and 15");
    CHECK(kCpadRight == 0x10000000u && kCpadLeft == 0x20000000u && kCpadUp == 0x40000000u && kCpadDown == 0x80000000u,
          "Circle Pad direction bits 28 to 31");
    CHECK(kClearedBit == 0x2000, "bit 13 is the one the game's reader clears");
}

static void test_cpad_directions() {
    // A direction bit needs the position more than 40 from the center (Azahar's HID service, docs/input.md).
    CHECK(cpad_direction_bits(40, 0) == 0 && cpad_direction_bits(41, 0) == kCpadRight, "past 40 on an axis, not at it");
    CHECK(cpad_direction_bits(28, 28) == 0, "a diagonal of length 39.6 sets nothing");
    CHECK(cpad_direction_bits(29, 29) == (kCpadRight | kCpadUp), "a diagonal of length 41 sets both its bits");
    // Within 30 degrees of an axis only that axis's bit; between 30 and 60, both.
    CHECK(cpad_direction_bits(100, 50) == kCpadRight, "26.6 degrees above the axis: right only");
    CHECK(cpad_direction_bits(100, 60) == (kCpadRight | kCpadUp), "31 degrees: right and up");
    CHECK(cpad_direction_bits(-50, -100) == kCpadDown, "63.4 degrees below: down only");
    CHECK(cpad_direction_bits(-60, -100) == (kCpadLeft | kCpadDown), "59 degrees: left and down");
    CHECK(cpad_direction_bits(100, 57) == kCpadRight && cpad_direction_bits(100, 58) == (kCpadRight | kCpadUp),
          "29.7 degrees right only, 30.1 both: the boundary is tan 30");
    CHECK(cpad_direction_bits(-57, -100) == kCpadDown && cpad_direction_bits(-58, -100) == (kCpadLeft | kCpadDown),
          "60.3 degrees down only, 59.9 both: the boundary is tan 60");
    CHECK(cpad_direction_bits(0, -154) == kCpadDown && cpad_direction_bits(-154, 0) == kCpadLeft, "straight down and left");
}

static void test_keyboard_buttons_and_edges() {
    PadInput in;
    struct Case { const char* key; uint32_t bit; };
    const Case cases[] = {{"X", kA}, {"Z", kB}, {"S", kX}, {"A", kY}, {"Q", kL}, {"W", kR}, {"E", kZL}, {"R", kZR},
                          {"Return", kStart}, {"Right Shift", kSelect}, {"I", kDpadUp}, {"K", kDpadDown},
                          {"J", kDpadLeft}, {"L", kDpadRight}};
    for (const Case& c : cases) {
        bool keys[SDL_SCANCODE_COUNT];
        memset(keys, 0, sizeof keys);
        PadState s0 = in.update(keys, SDL_SCANCODE_COUNT);
        CHECK(s0.held == 0, "nothing held at rest");
        keys[SDL_GetScancodeFromName(c.key)] = true;
        PadState s1 = in.update(keys, SDL_SCANCODE_COUNT);
        CHECK(s1.held == c.bit, c.key);
        CHECK(s1.pressed == c.bit && s1.released == 0, "pressed on the first step it is down");
        PadState s2 = in.update(keys, SDL_SCANCODE_COUNT);
        CHECK(s2.held == c.bit && s2.pressed == 0 && s2.released == 0, "held, not pressed again");
        keys[SDL_GetScancodeFromName(c.key)] = false;
        PadState s3 = in.update(keys, SDL_SCANCODE_COUNT);
        CHECK(s3.held == 0 && s3.released == c.bit && s3.pressed == 0, "released on the step it comes up");
    }
}

static void test_keyboard_circle_pad() {
    PadInput in;
    bool keys[SDL_SCANCODE_COUNT];
    memset(keys, 0, sizeof keys);
    keys[SDL_SCANCODE_RIGHT] = true;
    PadState s = in.update(keys, SDL_SCANCODE_COUNT);
    CHECK(s.cpad_x == 154 && s.cpad_y == 0 && (s.held & kCpadRight), "right arrow: full Circle Pad right");
    keys[SDL_SCANCODE_UP] = true;
    s = in.update(keys, SDL_SCANCODE_COUNT);
    CHECK(s.cpad_x == 109 && s.cpad_y == 109, "a key diagonal has the length of one direction (154 / sqrt 2)");
    CHECK((s.held & kCpadRight) && (s.held & kCpadUp) && !(s.held & kCpadLeft), "both direction bits set");
    memset(keys, 0, sizeof keys);
    keys[SDL_SCANCODE_LEFT] = keys[SDL_SCANCODE_DOWN] = true;
    s = in.update(keys, SDL_SCANCODE_COUNT);
    CHECK(s.cpad_x == -109 && s.cpad_y == -109 && (s.held & kCpadLeft) && (s.held & kCpadDown), "left and down");
}

static void test_stick_scaling_and_dead_zone() {
    int x, y;
    stick_to_cpad(0, 0, 15, 95, &x, &y);
    CHECK(x == 0 && y == 0, "centered");
    stick_to_cpad(0.10f, 0.0f, 15, 95, &x, &y);
    CHECK(x == 0 && y == 0, "inside the dead zone reads as centered");
    stick_to_cpad(0.20f, 0.0f, 15, 95, &x, &y);
    CHECK(x > 0 && x < 40 && y == 0, "just outside the dead zone is a small value, not a jump");
    stick_to_cpad(1.0f, 0.0f, 15, 95, &x, &y);
    CHECK(x == 154 && y == 0, "full right is 154");
    stick_to_cpad(-1.0f, 0.0f, 15, 95, &x, &y);
    CHECK(x == -154, "full left is -154");
    stick_to_cpad(0.0f, 1.0f, 15, 95, &x, &y);
    CHECK(x == 0 && y == 154, "full up is +154 (y up)");
    stick_to_cpad(0.95f, 0.0f, 15, 95, &x, &y);
    CHECK(x == 154, "the outer limit counts as full");
    stick_to_cpad(0.7071f, 0.7071f, 15, 95, &x, &y);
    CHECK(x == y && x >= 105 && x <= 112, "a diagonal keeps its direction and length 154 at 70.7 percent each axis");
    stick_to_cpad(1.0f, 1.0f, 15, 95, &x, &y);
    CHECK(x == y && x > 105 && x < 115, "a corner is clamped to the circle (length 154)");
    stick_to_cpad(0.5f, 0.0f, 0, 100, &x, &y);
    CHECK(x == 77, "no dead zone, outer 100: half travel is half of 154");
}

static void test_gamepad_buttons_by_position() {
    PadInput in;
    VirtualPad pad;
    CHECK(pad.id != 0 && SDL_IsGamepad(pad.id), "the virtual pad is a gamepad");
    in.scan_connected();
    CHECK(in.gamepad_count() == 1, "one pad opened");
    struct Case { SDL_GamepadButton b; uint32_t bit; const char* what; };
    const Case cases[] = {
        {SDL_GAMEPAD_BUTTON_EAST, kA, "east (right face button) is the 3DS A"},
        {SDL_GAMEPAD_BUTTON_SOUTH, kB, "south (bottom) is B"},
        {SDL_GAMEPAD_BUTTON_NORTH, kX, "north (top) is X"},
        {SDL_GAMEPAD_BUTTON_WEST, kY, "west (left) is Y"},
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, kL, "left shoulder is L"},
        {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, kR, "right shoulder is R"},
        {SDL_GAMEPAD_BUTTON_START, kStart, "start is Start"},
        {SDL_GAMEPAD_BUTTON_BACK, kSelect, "back is Select"},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, kDpadUp, "D-pad up"},
        {SDL_GAMEPAD_BUTTON_DPAD_DOWN, kDpadDown, "D-pad down"},
        {SDL_GAMEPAD_BUTTON_DPAD_LEFT, kDpadLeft, "D-pad left"},
        {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, kDpadRight, "D-pad right"},
    };
    for (const Case& c : cases) {
        pad.release_all();
        SDL_UpdateJoysticks();
        in.update(no_keys(), SDL_SCANCODE_COUNT);
        pad.button(c.b, true);
        SDL_UpdateJoysticks();
        PadState s = in.update(no_keys(), SDL_SCANCODE_COUNT);
        CHECK(s.held == c.bit, c.what);
        CHECK(s.pressed == c.bit, "pressed edge from a pad");
    }
    // Triggers press ZL and ZR past the threshold, not before.
    pad.release_all();
    pad.axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -12000);   // about 31 percent of the travel
    SDL_UpdateJoysticks();
    PadState s = in.update(no_keys(), SDL_SCANCODE_COUNT);
    CHECK((s.held & kZL) == 0, "a light trigger pull (31 percent) does not press ZL");
    pad.axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 20000);   // about 81 percent
    pad.axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767);
    SDL_UpdateJoysticks();
    s = in.update(no_keys(), SDL_SCANCODE_COUNT);
    CHECK((s.held & kZL) && (s.held & kZR), "a deep pull (81 and 100 percent) presses ZL and ZR");
    pad.release_all();
}

static void test_gamepad_circle_pad() {
    PadInput in;
    VirtualPad pad;
    in.scan_connected();
    pad.release_all();
    pad.axis(SDL_GAMEPAD_AXIS_LEFTX, 32767);
    SDL_UpdateJoysticks();
    PadState s = in.update(no_keys(), SDL_SCANCODE_COUNT);
    CHECK(s.cpad_x == 154 && s.cpad_y == 0 && (s.held & kCpadRight), "left stick full right");
    pad.axis(SDL_GAMEPAD_AXIS_LEFTX, 0);
    pad.axis(SDL_GAMEPAD_AXIS_LEFTY, -32768);   // SDL: up is negative
    SDL_UpdateJoysticks();
    s = in.update(no_keys(), SDL_SCANCODE_COUNT);
    CHECK(s.cpad_y == 154 && s.cpad_x == 0 && (s.held & kCpadUp), "left stick up gives +y");
    pad.axis(SDL_GAMEPAD_AXIS_LEFTY, 32767);
    SDL_UpdateJoysticks();
    s = in.update(no_keys(), SDL_SCANCODE_COUNT);
    CHECK(s.cpad_y == -154 && (s.held & kCpadDown), "left stick down gives -y");
    pad.axis(SDL_GAMEPAD_AXIS_LEFTY, 0);
    pad.axis(SDL_GAMEPAD_AXIS_LEFTX, 3000);   // 9 percent: inside the dead zone
    SDL_UpdateJoysticks();
    s = in.update(no_keys(), SDL_SCANCODE_COUNT);
    CHECK(s.cpad_x == 0 && s.cpad_y == 0 && (s.held & (kCpadRight | kCpadLeft | kCpadUp | kCpadDown)) == 0,
          "a stick resting off center inside the dead zone is centered");
    pad.axis(SDL_GAMEPAD_AXIS_LEFTX, 11000);   // 34 percent: past the 40 threshold? scaled value decides
    SDL_UpdateJoysticks();
    s = in.update(no_keys(), SDL_SCANCODE_COUNT);
    CHECK(s.cpad_x > 0 && s.cpad_x <= 40 ? !(s.held & kCpadRight) : (s.held & kCpadRight) != 0,
          "the direction bit follows the value: set only past 40");
    // The right stick is not the Circle Pad by default.
    pad.release_all();
    pad.axis(SDL_GAMEPAD_AXIS_RIGHTX, 32767);
    SDL_UpdateJoysticks();
    s = in.update(no_keys(), SDL_SCANCODE_COUNT);
    CHECK(s.cpad_x == 0 && s.held == 0, "the right stick stays unbound");
    InputConfig c = default_config();
    c.circle_pad = "right";
    in.set_config(c);
    s = in.update(no_keys(), SDL_SCANCODE_COUNT);
    CHECK(s.cpad_x == 154, "circle_pad = right moves the Circle Pad to the right stick");
    c.circle_pad = "none";
    in.set_config(c);
    s = in.update(no_keys(), SDL_SCANCODE_COUNT);
    CHECK(s.cpad_x == 0, "circle_pad = none leaves it centered");
    pad.release_all();
}

static void test_hot_plug_and_several_pads() {
    PadInput in;
    CHECK(in.gamepad_count() == 0 && in.active_gamepad() == 0, "no pad at the start");
    {
        VirtualPad first;
        pump(in);
        CHECK(in.gamepad_count() == 1 && in.active_gamepad() == first.id, "a pad plugged in later is picked up");
        VirtualPad second;
        pump(in);
        CHECK(in.gamepad_count() == 2 && in.active_gamepad() == first.id, "the first connected pad keeps playing");
        first.release_all();
        second.release_all();
        second.button(SDL_GAMEPAD_BUTTON_EAST, true);
        SDL_UpdateJoysticks();
        PadState s = in.update(no_keys(), SDL_SCANCODE_COUNT);
        CHECK(s.held == 0, "the second pad is ignored while the first is connected");
        first.button(SDL_GAMEPAD_BUTTON_EAST, true);
        SDL_UpdateJoysticks();
        s = in.update(no_keys(), SDL_SCANCODE_COUNT);
        CHECK(s.held == kA, "the first pad plays");
        SDL_JoystickID second_id = second.id;
        first.~VirtualPad();   // unplug the first
        new (&first) VirtualPad();   // (a new first-in-line later, below)
        pump(in);
        // order is now: second, then the newly attached one
        CHECK(in.gamepad_count() == 2 && in.active_gamepad() == second_id, "when the first is unplugged the next takes over");
        s = in.update(no_keys(), SDL_SCANCODE_COUNT);
        CHECK(s.held == kA, "the second pad (its A still down) now plays");
    }
    pump(in);
    CHECK(in.gamepad_count() == 0, "all pads gone: none left and no crash");
    PadState s = in.update(no_keys(), SDL_SCANCODE_COUNT);
    CHECK(s.held == 0, "keyboard-only state with no pad");
}

static void test_both_sticks() {
    PadInput in;
    VirtualPad pad;
    in.scan_connected();
    pad.release_all();
    pad.axis(SDL_GAMEPAD_AXIS_RIGHTX, 32767);
    SDL_UpdateJoysticks();
    PadState s = in.update(no_keys(), SDL_SCANCODE_COUNT);
    CHECK(s.rstick_x == kStickMax && s.rstick_y == 0, "right stick full right reads +32767");
    CHECK(s.lstick_x == 0 && s.lstick_y == 0 && s.cpad_x == 0, "the left stick and the Circle Pad stay centered");
    pad.axis(SDL_GAMEPAD_AXIS_RIGHTX, 0);
    pad.axis(SDL_GAMEPAD_AXIS_RIGHTY, -32768);   // SDL: up is negative
    pad.axis(SDL_GAMEPAD_AXIS_LEFTX, -32768);
    SDL_UpdateJoysticks();
    s = in.update(no_keys(), SDL_SCANCODE_COUNT);
    CHECK(s.rstick_y == kStickMax && s.rstick_x == 0, "right stick up gives +y");
    CHECK(s.lstick_x == -kStickMax && s.cpad_x == -154, "left stick full left reads -32767 and is also the Circle Pad");
    pad.release_all();
    pad.axis(SDL_GAMEPAD_AXIS_RIGHTX, 3000);   // 9 percent: inside the dead zone
    pad.axis(SDL_GAMEPAD_AXIS_LEFTY, 3000);
    SDL_UpdateJoysticks();
    s = in.update(no_keys(), SDL_SCANCODE_COUNT);
    CHECK(s.rstick_x == 0 && s.lstick_y == 0, "a stick resting off center inside the dead zone reads centered");
    InputConfig c = default_config();
    c.circle_pad = "right";
    in.set_config(c);
    pad.release_all();
    pad.axis(SDL_GAMEPAD_AXIS_LEFTX, 32767);
    SDL_UpdateJoysticks();
    s = in.update(no_keys(), SDL_SCANCODE_COUNT);
    CHECK(s.lstick_x == kStickMax && s.cpad_x == 0, "with the Circle Pad on the right stick the left stick still reads");
    // keys: cpad_* move the left stick, rstick_* the right
    in.set_config(default_config());
    pad.release_all();
    SDL_UpdateJoysticks();
    bool keys[SDL_SCANCODE_COUNT];
    memset(keys, 0, sizeof keys);
    keys[SDL_SCANCODE_KP_6] = true;
    s = in.update(keys, SDL_SCANCODE_COUNT);
    CHECK(s.rstick_x == kStickMax && s.lstick_x == 0, "Keypad 6 is the right stick right");
    keys[SDL_SCANCODE_KP_8] = true;
    s = in.update(keys, SDL_SCANCODE_COUNT);
    CHECK(s.rstick_x == 23170 && s.rstick_y == 23170, "two keys make a diagonal of one direction's length");
    memset(keys, 0, sizeof keys);
    keys[SDL_SCANCODE_LEFT] = true;
    s = in.update(keys, SDL_SCANCODE_COUNT);
    CHECK(s.lstick_x == -kStickMax && s.rstick_x == 0, "the left arrow is the left stick left");
}

static void test_stick_repeat() {
    StickRepeat r(50, 5, 2);
    CHECK(r.step(0) == 0 && r.step(10000) == 0, "below the threshold nothing fires");
    CHECK(r.step(20000) == 1, "fires the step the axis passes the threshold");
    int fired = 0, first = -1, second = -1;
    for (int i = 1; i <= 12; i++) {
        if (r.step(20000)) {
            fired++;
            if (first < 0) first = i; else if (second < 0) second = i;
        }
    }
    CHECK(first == 5, "the first repeat comes `delay` steps after the first fire");
    CHECK(second == 7, "then one every `interval` steps");
    CHECK(fired == 4, "4 repeats in the next 12 steps (5, 7, 9, 11)");
    CHECK(r.step(0) == 0 && r.step(20000) == 1, "releasing starts over: the next push fires at once");
    CHECK(r.step(-20000) == -1, "pushing the other way fires at once, with the other sign");
    StickRepeat t(50, 5, 2);
    CHECK(t.step(16384) == 1 && t.step(16000) == 0, "50 percent of 32767 is 16383: 16384 is past it, 16000 is not");
    StickRepeat bad(0, 0, 0);
    CHECK(bad.step(100) == 0 && bad.step(1000) == 1 && bad.step(1000) == 1 && bad.step(1000) == 1, "out-of-range settings are held to 1: a threshold of 1 percent, a delay and interval of 1 step");
}

static void test_config() {
    std::vector<std::string> problems;
    InputConfig d = default_config();

    // The written default file reads back as the defaults, with no problem.
    InputConfig back = parse_config(default_settings_section(), &problems);
    CHECK(problems.empty(), "the default file has no problems");
    CHECK(back.stick_threshold == 50 && back.repeat_delay == 24 && back.repeat_interval == 6, "the stick settings read back");
    CHECK(back.keyboard == d.keyboard && back.gamepad == d.gamepad && back.circle_pad == d.circle_pad &&
              back.deadzone == d.deadzone && back.outer == d.outer && back.trigger_threshold == d.trigger_threshold,
          "the default file reads back as the defaults");
    CHECK(d.gamepad["a"] == std::vector<std::string>{"east"} && d.gamepad["b"] == std::vector<std::string>{"south"},
          "the default A is the east face button");

    // An empty file, and a missing file, give the defaults.
    InputConfig e = parse_config("", &problems);
    CHECK(problems.empty() && e.gamepad == d.gamepad && e.deadzone == 15, "an empty file gives the defaults");

    // Overrides, comments, a list, a missing key.
    InputConfig o = parse_config(
        "# my bindings\n[keyboard]\na = [\"Space\", \"X\"]  # two keys\nb = []\n[gamepad]\ndeadzone = 25\ncircle_pad = \"right\"\n"
        "x = \"leftshoulder\"\n",
        &problems);
    CHECK(problems.empty(), "a good file has no problems");
    CHECK(o.keyboard["a"] == std::vector<std::string>({"Space", "X"}), "a list of two keys");
    CHECK(o.keyboard["b"].empty(), "an empty list unbinds");
    CHECK(o.keyboard["x"] == d.keyboard["x"], "a key left out keeps its default");
    CHECK(o.deadzone == 25 && o.circle_pad == "right" && o.outer == 95, "numbers and the stick choice; the rest default");
    CHECK(o.gamepad["x"] == std::vector<std::string>{"leftshoulder"}, "a gamepad rebind");

    InputConfig sc = parse_config("[gamepad]\nstick_threshold = 70\nrepeat_delay = 30\nrepeat_interval = 3\n[keyboard]\nrstick_left = \"J\"\n", &problems);
    CHECK(problems.empty() && sc.stick_threshold == 70 && sc.repeat_delay == 30 && sc.repeat_interval == 3 && sc.keyboard["rstick_left"] == std::vector<std::string>{"J"},
          "the stick settings and a right-stick key rebind apply");
    parse_config("[gamepad]\nrepeat_delay = 0\nstick_threshold = 200\n", &problems);
    CHECK(problems.size() == 2, "a delay of 0 and a threshold of 200 are each refused");

    // An unknown key is reported and ignored; the file still works.
    InputConfig u = parse_config("[keyboard]\nturbo = \"T\"\na = \"Space\"\n[extras]\nfoo = 1\n", &problems);
    CHECK(problems.size() == 1, "the unknown key is reported (the unowned [extras] table is the settings layer's to report)");
    CHECK(u.keyboard["a"] == std::vector<std::string>{"Space"} && u.keyboard.count("turbo") == 0,
          "the known key applies, the unknown one is dropped");

    // Another module's table is not this module's to judge; this module's own table still is.
    parse_config("[clock]\nstall_cap_ms = 5\nturbo = 1\n[video]\nfull = true\n", &problems);
    CHECK(problems.empty(), "keys in other modules' tables are left alone");
    parse_config("[keyboard]\nstall_cap_ms = 5\n", &problems);
    CHECK(problems.size() == 1, "another module's key inside this module's table is unknown");

    // A bad value keeps that key's default and says so.
    InputConfig b = parse_config("[gamepad]\ndeadzone = 250\nouter = \"wide\"\na = \"fireball\"\ncircle_pad = \"middle\"\n"
                                 "[keyboard]\na = \"No Such Key\"\ntrigger = 3\n",
                                 &problems);
    CHECK(problems.size() >= 5, "each bad value is reported");
    CHECK(b.deadzone == 15 && b.outer == 95 && b.circle_pad == "left", "bad numbers and choices keep the defaults");
    CHECK(b.gamepad["a"] == d.gamepad["a"] && b.keyboard["a"] == d.keyboard["a"], "a bad name keeps the default binding");

    // Broken syntax: the good lines still apply.
    InputConfig s = parse_config("[gamepad\ndeadzone = 30\n[keyboard]\nthis is not toml\nb = \"Space\"\n", &problems);
    CHECK(!problems.empty() && s.keyboard["b"] == std::vector<std::string>{"Space"}, "a broken line is reported, the rest read");
}

// More events than SDL's queue holds, over several steps: a quit and a gamepad plugged in are still seen.
static void test_events_never_fill() {
    GameInputLibrary lib;
    lib.initialize();
    lib.pumpEvents();
    const Uint32 kinds[] = {SDL_EVENT_MOUSE_MOTION, SDL_EVENT_WINDOW_MOVED, SDL_EVENT_KEY_DOWN, SDL_EVENT_GAMEPAD_AXIS_MOTION, SDL_EVENT_JOYSTICK_AXIS_MOTION,
                            SDL_EVENT_GAMEPAD_UPDATE_COMPLETE, SDL_EVENT_LOCALE_CHANGED, SDL_EVENT_USER, SDL_EVENT_FIRST + 1, SDL_EVENT_LAST};
    int refused = 0;
    const auto flood = [&] {
        for (int i = 0; i < 40000; i++) {
            SDL_Event e;
            SDL_zero(e);
            e.type = kinds[i % 10];
            refused += !SDL_PushEvent(&e);
        }
    };
    for (int step = 0; step < 3; step++) {
        flood();
        lib.pumpEvents();
        CHECK(SDL_PeepEvents(nullptr, 0, SDL_PEEKEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST) == 0, "nothing is left waiting after a step");
    }
    CHECK(refused == 0, "SDL took every event");
    SDL_Event quit;
    SDL_zero(quit);
    quit.type = SDL_EVENT_QUIT;
    CHECK(SDL_PushEvent(&quit), "a quit is taken");
    VirtualPad pad;
    pad.release_all();
    pad.button(SDL_GAMEPAD_BUTTON_EAST, true);
    for (int step = 0; step < 2; step++) {
        flood();
        lib.pumpEvents();
        CHECK(SDL_HasEvent(SDL_EVENT_QUIT), "the quit waits for the program");
    }
    albw::PadStatus s{};
    CHECK(lib.readPadEntries(lib.padDevice(), &s, 1) == 1 && (s.hold & kA), "the gamepad plugged in is read");
    SDL_FlushEvent(SDL_EVENT_QUIT);
}

// The game's nn::hid on the PC: what it answers where the 3DS reads the HID layer's shared state (0x003CD750), the
// touch panel and the accelerometer, and the pad read from the step's kept state.
static void test_game_library() {
    albw_input::GameInputLibrary lib;
    const albw::PadSystemState state = lib.padSystemState();
    CHECK(state.at7258EB == 0 && state.at71483A == 0 && state.at714859 == 0,
          "the system state stops nothing: the pad read goes on and keeps its status");
    albw::TouchPanelStatus touch = {1, 2, 3};
    CHECK(lib.readTouchPanel(nullptr, &touch) && touch.x == 0 && touch.y == 0 && touch.touch == 0,
          "the touch panel reads untouched");
    CHECK(!lib.readAccelerometer(nullptr, nullptr), "the accelerometer gives nothing");
    albw::PadStatus pad = {};
    pad.hold = 0xFFFF;
    CHECK(lib.readPadEntries(nullptr, &pad, 0) == 0 && pad.hold == 0xFFFF, "no entries asked: none read");
    CHECK(lib.readPadEntries(nullptr, &pad, 1) == 1 && pad.hold == 0 && pad.stickX == 0,
          "before a pump: one entry, nothing held");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {
        {"bit_layout", test_bit_layout},
        {"cpad_directions", test_cpad_directions},
        {"keyboard_buttons_and_edges", test_keyboard_buttons_and_edges},
        {"keyboard_circle_pad", test_keyboard_circle_pad},
        {"stick_scaling_and_dead_zone", test_stick_scaling_and_dead_zone},
        {"gamepad_buttons_by_position", test_gamepad_buttons_by_position},
        {"gamepad_circle_pad", test_gamepad_circle_pad},
        {"hot_plug_and_several_pads", test_hot_plug_and_several_pads},
        {"config", test_config},
        {"both_sticks", test_both_sticks},
        {"stick_repeat", test_stick_repeat},
        {"game_library", test_game_library},
        {"events_never_fill", test_events_never_fill},
    };
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
    if (!SDL_Init(SDL_INIT_GAMEPAD)) {
        printf("FAILED SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    for (const T& t : tests) {
        bool want = argc < 2;   // no names: every test
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    SDL_Quit();
    printf("input_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
