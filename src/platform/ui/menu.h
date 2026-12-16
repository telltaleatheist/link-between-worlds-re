// The one-screen menu's model (our presentation, not game code): which pages the menu holds and in what order, whether it is open, which
// page is up and the slide between two pages. It knows nothing of layouts or pictures; the viewer draws it. shared/menu.toml is its data and
// docs/menu.md says what the player sees.
#pragma once
#include <string>
#include <vector>

namespace albw_ui {

struct MenuPage {
    std::string id;      // the table's name in the file
    std::string layout;  // the page's layout, as the viewer names it ("Gm_FieldMap")
    std::string label;   // the key of the header's text in strings.csv
};

struct MenuConfig {
    int slide_frames = 8;                  // steps one slide between pages takes; 0 turns the slide off
    std::string skip_page;                 // the layout that is the cutscene skip page; empty: no skip prompt
    std::string skip_button;               // the 3DS button the prompt names: a b x y l r start select
    std::vector<MenuPage> pages;           // in file order
    std::vector<std::string> errors;       // one line each; a page with an error is left out
};

constexpr int kMenuMaxSlideFrames = 60;

// Reads shared/menu.toml's text. Always fills what it could read.
void parse_menu(const std::string& text, MenuConfig* out);

class MenuState {
public:
    explicit MenuState(const MenuConfig& config) : config_(config) {}
    const MenuConfig& config() const { return config_; }
    int count() const { return (int)config_.pages.size(); }
    bool is_open() const { return open_; }
    int page() const { return page_; }                    // the page the menu is on (kept while it is closed)
    void toggle() { if (count() > 0) open_ = !open_; slide_left_ = 0; }
    void close() { open_ = false; slide_left_ = 0; }
    // L is -1 and R is +1; wraps at both ends. Starts the slide. False (and nothing changes) when the menu is closed or holds fewer than two pages.
    bool turn(int dir);
    // One 1/60 s step.
    void step() { if (slide_left_ > 0) slide_left_--; }
    bool sliding() const { return slide_left_ > 0; }
    int slide_dir() const { return slide_dir_; }          // +1: the new page comes in from the right
    // How far the slide has gone, 0 (just started) to 1 (done); 1 when not sliding.
    float slide_progress() const;

private:
    MenuConfig config_;
    bool open_ = false;
    int page_ = 0;
    int slide_left_ = 0, slide_dir_ = 1;
};

// Where the top left of a `tw` x `th` label goes to sit in the bottom right corner of a `cw` x `ch` picture, `margin` pixels in.
void corner_origin(int cw, int ch, int tw, int th, int margin, int* x, int* y);

// The 3DS button a menu.toml name stands for as the label shows it ("x" gives "X", "start" gives "Start"); empty for a name that is not a button.
std::string button_label(const std::string& name);

// The largest whole number by which a `w` x `h` picture fits inside `cw` x `ch` (at least 1).
int largest_scale(int w, int h, int cw, int ch);

}  // namespace albw_ui
