// The viewer's command line, its settings, the headless run (for tests) and the window loop. docs/viewer.md.
#pragma once
#include <string>
#include <vector>

namespace albw_viewer {

struct Args {
    std::string dump, code_bin, write_dir, strings, script, png_dir;
    bool headless = false;
    long frames = 0;          // headless: how many 1/60 s steps to run
    bool help = false;
    std::string error;        // a bad command line, in plain words
};

Args parse_args(int argc, const char* const* argv);

// One scripted press: at `frame` the pad's `button` goes down for that one step. The button is a name: L R UP DOWN LEFT RIGHT A B X Y START
// SELECT; "shot" writes a picture of that frame instead.
struct ScriptEvent { long frame = 0; std::string action; };
bool parse_script(const std::string& text, std::vector<ScriptEvent>* out, std::string* why);

struct HeadlessResult {
    long frames = 0;
    unsigned long long steps = 0;
    int page = 0, pages = 0, focus = -1;
    std::string page_name, focus_name, shown_name, music;
    unsigned long long audio_frames = 0;
    int audio_peak = 0;
    int pictures = 0;
    std::vector<std::string> notes;
};

// Runs the viewer without a window: the 1/60 clock drives `frames` steps with the script's presses, pictures go to args.png_dir. Returns 0, or
// a nonzero exit code with *why set.
int run_headless(const Args& args, HeadlessResult* result, std::string* why);

// The whole program: the window, the pad, the clock, the audio. Returns the exit code.
int run_viewer(int argc, const char* const* argv);

}  // namespace albw_viewer
