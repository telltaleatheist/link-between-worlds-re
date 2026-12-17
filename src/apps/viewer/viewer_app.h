// The viewer's command line, its settings, the headless run (for tests) and the window loop. docs/viewer.md.
#pragma once
#include <string>
#include <vector>

namespace albw_viewer {

struct Args {
    std::string dump, code_bin, write_dir, strings, script, png_dir;
    bool headless = false;
    bool menu = false;        // --menu: the one-screen menu instead of one page at a time
    bool hud = false;         // --hud: our HUD over a stand-in game view (with --menu, under the menu)
    std::string scene;        // --scene <stage> [room]: a real room behind the HUD and the menu (implies --hud)
    int scene_room = 0;
    bool music_counts = false;  // --music-counts (developers): headless, count what the room music gives over the dump's scenes (docs/sound.md)
    bool all_pages = false;   // headless: draw every page (after its open animation) to png_dir and report the text counts of each
    std::string language;     // --language: the language of the game's text (default: the setting, then the system's)
    long frames = 0;          // headless: how many 1/60 s steps to run
    bool help = false;
    std::string error;        // a bad command line, in plain words
};

Args parse_args(int argc, const char* const* argv);

// One scripted press: at `frame` the pad's `button` goes down for that one step. The button is a name: L R UP DOWN LEFT RIGHT A B X Y START
// SELECT; "shot" writes a picture of that frame instead.
struct ScriptEvent { long frame = 0; std::string action; long frames = 1; };   // frames: how long the button or stick is held
bool parse_script(const std::string& text, std::vector<ScriptEvent>* out, std::string* why);

struct HeadlessResult {
    long frames = 0;
    unsigned long long steps = 0;
    int page = 0, pages = 0, focus = -1;
    std::string page_name, focus_name, shown_name, music, room_music;   // room_music: what --scene's room started ("" none)
    bool have_music_counts = false;       // --music-counts: scenes, found, with_conditions, not_found, no_choice, null_entry, not_in_archive
    int music_counts[7] = {0, 0, 0, 0, 0, 0, 0};
    unsigned long long audio_frames = 0;
    int audio_peak = 0;
    int pictures = 0;
    bool game_float_mode = false;          // the game loop's thread flushed denormals at the end, as the 3DS's did
    std::vector<std::string> notes;
    std::vector<std::string> page_lines;   // --pages: one line per page
    int text_from_message = 0, text_with_marker = 0, text_only_marker = 0, text_default = 0, text_empty = 0, text_none = 0;   // --pages: the totals
};

// Runs the viewer without a window: the 1/60 clock drives `frames` steps with the script's presses, pictures go to args.png_dir. Returns 0, or
// a nonzero exit code with *why set.
int run_headless(const Args& args, HeadlessResult* result, std::string* why);

// The whole program: the window, the pad, the clock, the audio. Returns the exit code.
int run_viewer(int argc, const char* const* argv);

}  // namespace albw_viewer
