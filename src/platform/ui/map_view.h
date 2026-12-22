// The map page's own view (our presentation, docs/map.md): the world map from the game's map texture, the Maiamai markers placed on it, the zoom
// levels and the pan between them, and the switch between Hyrule and Lorule. It knows no file: the viewer loads the art and the positions from the
// player's copy at run time and hands them in. shared/menu.toml's [map] table is its data.
#pragma once
#include <string>
#include <vector>

namespace albw_ui {

// Layout pixels the game's marker code puts one world unit at on the 512 x 512 map texture's scale: the float 0x3FF40000 loaded at 0x00454CC0 in the
// function at 0x00454CB8 (docs/map.md). The marker's offset from the map's center is this times the world coordinate times the map pane's scale.
constexpr float kMapPxPerUnit = 1.90625f;
constexpr int kMapTextureSize = 512;       // FieldLLight and FieldLDark, the large map textures
// The map pane's box on the touch screen: B_AreaMap_00's size in Gm_FieldMap, and the whole texture's scale inside it (N_AreaMap_00's 0.359).
constexpr int kMapBoxSize = 184;

enum class MapWorld { Hyrule, Lorule };

struct MapMarker {
    int number = 0;            // the Maiamai's number in its world, 1 to 50, as the stage data numbers it; 0 for a heart piece
    float x = 0, z = 0;        // its place in the world: its stage's origin plus its position in the stage; of a thing behind a door, the door's
    bool behind_door = false;  // it lies in a cave, a house or another room the map leaves out
    bool rescued = false;      // the save link is not found yet (docs/stages.md), so the loader leaves every one false
};

struct MapConfig {
    std::vector<int> zoom_percent{100, 200, 400};   // the levels: percent of the whole-world scale; the first is always 100
    int pan_speed = 6;                              // map texture pixels a stick push of full travel moves the view each step
    std::string maiamai_button = "y";               // a b x y l r zl zr start select; empty: no binding
    std::string world_button = "x";
    std::string zoom_in_button = "zr";
    std::string zoom_out_button = "zl";
    std::string bell_button;
    std::vector<std::string> errors;                // one line each; a bad value keeps its default
};

// Reads the [map] table of menu.toml's text. Always fills what it could read; unknown keys are ignored and missing ones keep the defaults.
void parse_map_config(const std::string& text, MapConfig* out);

// Pixels of the whole map texture's scale inside the box: kMapBoxSize / kMapTextureSize.
inline float map_whole_scale() { return (float)kMapBoxSize / (float)kMapTextureSize; }

// A world position's place on the map texture, in texture pixels from its center (x to the right, z down): the game's arithmetic.
inline void map_texture_offset(float x, float z, float* tx, float* ty) { *tx = kMapPxPerUnit * x; *ty = kMapPxPerUnit * z; }

class MapView {
public:
    explicit MapView(const MapConfig& c = MapConfig()) : config_(c) {}
    const MapConfig& config() const { return config_; }

    MapWorld world() const { return world_; }
    void switch_world() { world_ = world_ == MapWorld::Hyrule ? MapWorld::Lorule : MapWorld::Hyrule; pan_x_ = pan_y_ = 0; }
    bool maiamai_on() const { return maiamai_; }
    void toggle_maiamai() { maiamai_ = !maiamai_; }

    int zoom_level() const { return zoom_; }
    int zoom_count() const { return (int)config_.zoom_percent.size(); }
    // Screen pixels per map texture pixel at this level.
    float scale() const;
    void zoom_in();
    void zoom_out();

    // The texture pixel (from the texture's center) shown at the box's center. Whole-world view is always centered.
    float pan_x() const { return pan_x_; }
    float pan_y() const { return pan_y_; }
    // How far the center may move from the texture's center, each way: what keeps the view inside the texture.
    float pan_limit() const;
    void pan_by(float dx, float dy);
    void center_on(float world_x, float world_z);

    // Where a world position lands on the screen, with the box's center at (cx, cy).
    void to_screen(float world_x, float world_z, float cx, float cy, float* sx, float* sy) const;

private:
    MapConfig config_;
    MapWorld world_ = MapWorld::Hyrule;
    bool maiamai_ = false;
    int zoom_ = 0;
    float pan_x_ = 0, pan_y_ = 0;
};

}  // namespace albw_ui
