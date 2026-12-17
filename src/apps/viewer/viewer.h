// The viewer: the touch screen's pages drawn from the player's own dump, paged with the pad, with the game's music through the mixer.
// It ties the platform modules together (dump reader, layouts, focus navigation, the CPU layout renderer, the sound player, the
// 1/60 clock and the audio output) and has no window of its own: viewer_app.cpp puts it in an SDL3 window, or runs it headless.
// docs/viewer.md says how to build and run it.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "audio_output.h"
#include "focus_nav.h"
#include "game_files.h"
#include "hid_pad.h"
#include "layout_anim.h"
#include "byaml.h"
#include "layout_raster.h"
#include "message.h"
#include "hud_draw.h"
#include "map_load.h"
#include "map_view.h"
#include "menu.h"
#include "message_text.h"
#include "region.h"
#include "mixer.h"
#include "page_states.h"
#include "stick_repeat.h"
#include "page_targets.h"
#include "romfs.h"
#include "room_music.h"
#include "../../platform/assets/message_project.h"
#include "scene_load.h"
#include "sound_player.h"
#include "string_table.h"

namespace albw_viewer {

constexpr int kScreenWidth = 320, kScreenHeight = 240;   // the touch screen
// The menu's picture: the top screen's width (the stand-in game view), a header strip above it and the page's height below.
constexpr int kHudViewWidth = 400, kHudViewHeight = 240;   // the top screen: the stand-in game view the HUD is drawn on
constexpr int kMenuWidth = 400, kMenuHeader = 20, kMenuHeight = kMenuHeader + kScreenHeight;

struct Report {
    std::vector<std::string> notes;   // what could not be loaded and why, in plain words (never fatal ones)
};

class Viewer {
public:
    Viewer();
    ~Viewer();

    // Opens the dump and reads every layout. `strings_csv` is the string table (empty: the overlay shows the keys), `code_bin` the
    // player's code.bin for the sound tables (empty: no music). False with *why in plain words when the dump cannot be used.
    // The language to read the game's text in: "auto" (the system's), or a name such as "English", "fr". Before open().
    void set_language(const std::string& setting) { language_setting_ = setting; }
    const std::string& language_folder() const { return lang_folder_; }
    // What the last drawn page's text boxes came from (docs/touch-screen.md).
    // from_message: boxes whose text came from a message (including the next three); with_marker: of those, text holding a marker for a value the game
    // fills in; only_marker: of those, nothing but markers; empty: of those, a message with no text (game code fills it in); default_text: no message,
    // the layout's own text kept; no_text: no message and no text at all.
    struct TextCounts { int from_message = 0, with_marker = 0, only_marker = 0, empty = 0, default_text = 0, no_text = 0, colored = 0; };
    // The labels the last drawn page asked for that no message holds, as "layout|parts|label".
    const std::vector<std::string>& text_misses() { image(); return misses_; }
    TextCounts text_counts() { image(); return counts_; }
    // The text of a box: its label (with the names of the parts around it put in front, joined by '_', tried first) in the messages of the page, or of the layout
    // holding the box. False when there is none. This is what the renderer asks for.
    // The message project's color list as loaded (empty when the dump has none): what a color mark in a message draws.
    const std::vector<albw_assets::LayoutRgba>& message_colors() const { return res_.message_colors; }
    void load_message_colors();
    bool text_for(const std::string& layout, const std::string& parts, const std::string& label, std::string* out);

    // The table of what each page shows when it opens (shared/page_states.toml's text; docs/touch-screen.md). Before open(); without one,
    // every page opens by the by-name rule alone. Errors in it are put in notes().
    void set_page_states(const std::string& toml_text);

    // Turns the viewer into the one-screen menu (docs/menu.md): `toml_text` is shared/menu.toml. After open(). Pages the dump has no layout for are
    // left out (a note says which). False with *why when no page is left.
    bool set_menu(const std::string& toml_text, std::string* why);
    // The sticks' repeat in the menu: the percent of travel that is a push, the steps before the first repeat and between repeats ([gamepad] in the settings).
    void set_stick_repeat(int threshold_percent, int delay, int interval);
    // The cutscene skip prompt: on `page` the corner shows "[<button>] Skip", and that 3DS button (a b x y l r start select) shows the page's button's name. Empty page: off.
    void set_skip_prompt(const std::string& page, const std::string& button);
    bool menu_mode() const { return menu_ != nullptr; }
    bool menu_open() const { return menu_ && menu_->is_open(); }
    int menu_page() const { return menu_ ? menu_->page() : -1; }
    bool menu_sliding() const { return menu_ && menu_->sliding(); }
    // Turns on our HUD over a stand-in game view (docs/hud.md): `toml_text` is shared/hud.toml. After open(). With the menu, the HUD is under it (hidden
    // or dimmed while it is open, as the file says); without, the viewer shows the stand-in view alone and the pad changes the HUD's values.
    void set_hud(const std::string& toml_text);
    // The map page (docs/map.md): its view state, for tests and the app. Null until set_menu has run.
    albw_ui::MapView* map_view() { return map_.get(); }
    // Tests only: the map's files are read through `fn` instead of the player's copy.
    void use_map_reader(std::function<bool(const std::string&, std::vector<uint8_t>*)> fn) { map_read_ = std::move(fn); }
    // The Maiamai the map has for the shown world (loaded when first asked for), and what could not be read.
    const albw_viewer::MapWorldData& map_data();
    int map_markers_drawn() const { return map_markers_drawn_; }   // markers the last map picture showed
    bool hud_mode() const { return hud_ != nullptr; }
    albw_ui::HudState& hud_state() { return hud_state_; }
    // Draws a real room behind the HUD and the menu (docs/scene.md): `stage` is a stage name ("DungeonCastle1"), `room` which of its placed models the camera
    // and Link are put on. Drawn once, here, and kept; a scene that cannot be drawn falls back to the stand-in view with a note. Returns whether the room
    // was drawn. After open() and before the first image().
    bool set_scene(const std::string& stage, int room);
    bool scene_ready() const { return scene_ok_; }
    // Tests only: draws the room with `fn` instead of the player's files.
    typedef std::function<bool(const std::string& stage, int room, albw_gfx::cpu::SceneResult*, SceneReport*)> SceneRenderFn;
    void use_scene_renderer(SceneRenderFn fn) { scene_render_ = std::move(fn); }
    int scene_renders() const { return scene_cache_.renders(); }
    const albw_viewer::SceneReport& scene_report() const { return scene_report_; }
    // The size of image(): the touch screen's, the menu's, or the HUD view's.
    int view_width() const { return menu_ ? kMenuWidth : hud_ ? kHudViewWidth : kScreenWidth; }
    int view_height() const { return menu_ ? kMenuHeight : hud_ ? kHudViewHeight : kScreenHeight; }

    // True once code.bin was read from the dump and matched the supported release (not when a --code-bin file was used instead): the dump is worth remembering.
    bool code_checked() const { return code_checked_; }
    bool open(const std::string& dump_path, const std::string& code_bin, const std::string& strings_csv, std::string* why);
    // Tests only: sound tables to use instead of reading code.bin.
    void use_sequence_tables(const albw_audio::SeqTables& t);

    const std::vector<std::string>& notes() const { return notes_; }
    size_t page_count() const { return pages_.size(); }
    const std::string& page_name() const { return page_; }
    int page_index() const { return page_index_; }
    void set_page(int index);

    // One 1/60 s logic step with the pad's state (pressed edges drive everything).
    void step(const albw_input::PadState& pad);
    uint64_t steps() const { return steps_; }

    // The picture for this step: the page, the highlight, the overlay text. 320 x 240, RGBA.
    const albw_ui::RasterImage& image();

    // Focus.
    int focus() const { return focus_; }
    size_t target_count() const { return targets_.size(); }
    std::string focus_name() const;
    const std::string& shown_name() const { return shown_name_; }   // what A showed (empty: nothing)
    bool animation_playing() const { return playing_; }
    int animation_frame() const { return anim_frame_; }

    // Music.
    bool music_ready() const { return have_tables_ && player_ != nullptr; }
    size_t stream_count() const { return streams_.size(); }
    size_t sequence_count() const { return seqs_.size(); }
    const std::string& music_name() const { return music_name_; }
    const std::string& notice() const { return notice_; }
    size_t voices_playing() const { return player_ ? player_->playing() + player_->sequences_playing() : 0; }
    uint64_t audio_frames() const { return audio_frames_; }
    int audio_peak() const { return audio_peak_; }
    // Room music (docs/sound.md): --scene starts the sound the game's code chooses for the stage. The event flags that count as set come from
    // shared/room_music.toml (none by default: the first visit). `room_music()` is the name that was started ("" when nothing was).
    void set_music_flags(const std::set<int>& flags) { music_flags_ = flags; }
    void use_room_music_tables(const RoomMusicTables& t) { room_tables_ = t; have_room_tables_ = true; }
    const std::string& room_music() const { return room_music_name_; }
    // What the choice gives over every scene of Mapdata.byaml that has an archive in the dump, with the default flags: a count of each outcome
    // (docs/sound.md). False when the list cannot be read.
    struct RoomMusicCounts { int scenes = 0, found = 0, with_conditions = 0, not_found = 0, no_choice = 0, null_entry = 0, not_in_archive = 0; };
    bool room_music_counts(RoomMusicCounts* out);
    albw_audio::AudioOutput& audio() { return audio_; }
    void apply_audio_config(const albw_audio::AudioConfig& c) { audio_.apply_config(c); }

private:
    struct LayoutEntry {
        albw_assets::Layout layout;
        std::string archive;      // the Lyt_*.arc it came from
    };
    bool read_all(const std::string& path, std::vector<uint8_t>* out);
    void load_font();
    void load_messages();
    const albw_assets::MessageFile* message_file(const std::string& stem);
    void load_music(const std::string& code_bin);
    void start_room_music(const std::string& stage);
    void run_audio_step();
    bool mapdata_rows(std::vector<SceneRow>* rows, std::string* why);
    void load_page();
    void refresh_targets();
    void render_base();
    const albw_ui::RasterImage& page_image();                 // the page as the touch screen shows it, with the highlight and the corner text
    bool show_layout(const std::string& layout);
    void menu_keys(const albw_input::PadState& pad);
    bool on_map_page() const;
    void map_keys(const albw_input::PadState& pad);
    void map_press(const std::string& which);
    void draw_map(albw_ui::RasterImage* img);
    void draw_menu();
    void hud_keys(const albw_input::PadState& pad, int stick_x, int stick_y);
    void draw_hud_layer(albw_ui::RasterImage* canvas, int x, int y, int strength);
    const albw_ui::RasterImage& hud_view();
    std::string tr(const std::string& key, const std::map<std::string, std::string>& args = {}) const;
    void draw_text(albw_ui::RasterImage* img, const std::string& text, int x, int y);
    void move_focus(int dir);
    void play_music(bool stream);
    static bool give_stream(void* user, const std::string& path, std::vector<uint8_t>* out);

    std::string dump_path_;
    bool code_checked_ = false;
    albw_fs::RomFs romfs_;
    std::unique_ptr<albw_fs::GameFiles> files_;
    std::vector<std::string> notes_;
    albw_text::StringTable strings_;

    std::map<std::string, LayoutEntry> layouts_;
    std::vector<std::string> pages_;
    std::map<std::string, std::string> texture_archive_;      // "Gm_Foo.bflim" -> the archive that holds it
    std::map<std::string, albw_ui::RasterTexture> textures_;
    std::set<std::string> texture_missing_;
    albw_ui::RasterFont font_;
    bool have_font_ = false;

    int page_index_ = -1;
    std::string page_;
    std::vector<albw_assets::Anim> anims_;                    // the page's open animations, played by the by-name rule
    struct Hold { albw_assets::Anim anim; std::string group; bool at_last = false; };
    std::vector<Hold> holds_;                                 // the page's rows of the state table, rested on the frame they name
    albw_ui::PageStates states_;
    std::unique_ptr<albw_ui::MenuState> menu_;
    albw_input::StickRepeat rstick_x_, lstick_x_, lstick_y_;
    std::string skip_page_, skip_button_;
    albw_ui::RasterImage slide_old_, menu_canvas_;
    std::unique_ptr<albw_ui::MapView> map_;
    albw_viewer::MapWorldData map_data_[2];
    bool map_loaded_[2] = {false, false};
    int map_markers_drawn_ = 0;
    std::function<bool(const std::string&, std::vector<uint8_t>*)> map_read_;
    std::unique_ptr<albw_ui::HudConfig> hud_;
    albw_ui::HudState hud_state_;
    void draw_game_view(albw_ui::RasterImage* canvas, int y0, int strength);   // the scene, or the stand-in color, over 400 x 240 at y0
    albw_ui::RasterImage hud_layer_, hud_canvas_;
    bool render_scene_now(albw_gfx::cpu::SceneResult* out);
    std::string scene_key() const;
    SceneRenderFn scene_render_;
    std::unique_ptr<SceneLoader> scene_loader_;
    albw_gfx::cpu::SceneCache scene_cache_;
    albw_viewer::SceneReport scene_report_;
    std::string scene_stage_;
    int scene_room_ = 0;
    bool scene_ok_ = false;
    std::string hud_layer_key_;
    bool have_states_ = false;
    albw_assets::Layout posed_layout() const;                 // the page's layout with its animations and rows applied
    int anim_frame_ = 0, anim_end_ = 0;
    bool playing_ = false;
    std::vector<albw_ui::PageTarget> targets_;
    std::vector<albw_ui::NavLinks> links_;
    int focus_ = -1;
    std::string shown_name_;
    bool base_dirty_ = true;
    albw_ui::RasterImage base_, composed_;
    albw_ui::RasterResources res_;
    std::string language_setting_ = "auto", lang_folder_;
    std::map<std::string, std::string> stem_set_;                                // a layout's name -> the message set (Message.byaml) that holds its file
    std::map<std::string, std::unique_ptr<albw_assets::MessageFile>> msgfiles_;   // by layout name; null: no such file
    TextCounts counts_;
    std::vector<std::string> misses_;
    albw_assets::RegionInfo region_;
    albw_assets::LayoutResolver resolver_;

    // music
    std::vector<uint8_t> csar_bytes_;
    albw_audio::mixer::Mixer mixer_;
    std::unique_ptr<albw_audio::SoundPlayer> player_;
    albw_audio::AudioOutput audio_;
    bool have_tables_ = false;
    std::vector<std::string> streams_, seqs_;
    int stream_next_ = 0, seq_next_ = 0;
    std::string music_name_, notice_;
    RoomMusicTables room_tables_;
    bool have_room_tables_ = false;
    std::set<int> music_flags_;
    std::string room_music_name_;
    uint64_t audio_frames_ = 0, steps_ = 0;
    int audio_peak_ = 0;
};

}  // namespace albw_viewer
