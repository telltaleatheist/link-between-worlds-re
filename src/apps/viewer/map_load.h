// Reads one world's map from the player's own files for the map page (docs/map.md): the stage list of the course, each stage's Maiamai and heart
// pieces placed in the world, those in the rooms behind its doors, and the map texture. Everything is read at run time; nothing here holds game data.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "layout_raster.h"
#include "map_view.h"

namespace albw_viewer {

// What the map takes from a world's course file, as the game reads it (game_side.h, game_course).
struct MapCourse {
    struct Stage {
        std::string name;
        float origin[3] = {0, 0, 0};   // added to the place of everything in the stage
    };
    std::vector<Stage> stages;   // in the order of their names, each once
    int maiamai = 0;             // how many Maiamai the course has
    std::map<std::pair<int32_t, int32_t>, std::string> rooms;   // every room's stage in the game's list (Mapdata.byaml), by its kind and its number in the kind
};
// Reads a world's course; false with *why when it cannot.
using CourseReader = std::function<bool(albw_ui::MapWorld world, MapCourse* out, std::string* why)>;

struct MapWorldData {
    std::vector<albw_ui::MapMarker> markers;   // the Maiamai, by number
    std::vector<albw_ui::MapMarker> hearts;    // the heart pieces lying in the stages (they have no numbers)
    albw_ui::RasterImage art;              // the 512 x 512 map texture; empty when it could not be read
    int stages_listed = 0, stages_read = 0;   // of the course; the rooms behind doors are not counted
    int total = 0;                         // how many Maiamai the course says the world has (its KST table); some may live where no door of the field leads
    std::vector<std::string> notes;        // what could not be read, in plain words
};

// `read_all` reads a file of the player's copy by path ("World/Byaml/FieldLight1_stage.byaml"). Always fills what it could.
void load_map_world(const std::function<bool(const std::string&, std::vector<uint8_t>*)>& read_all, const CourseReader& read_course, albw_ui::MapWorld world,
                    MapWorldData* out);

}  // namespace albw_viewer
