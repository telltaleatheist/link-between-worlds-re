// Reads one world's map from the player's own files for the map page (docs/map.md): the stage list of the course, each stage's Maiamai placed in
// the world, and the map texture. Everything is read at run time; nothing here holds game data.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "layout_raster.h"
#include "map_view.h"

namespace albw_viewer {

struct MapWorldData {
    std::vector<albw_ui::MapMarker> markers;
    albw_ui::RasterImage art;              // the 512 x 512 map texture; empty when it could not be read
    int stages_listed = 0, stages_read = 0;
    int total = 0;                         // how many Maiamai the course says the world has (its KST table); some live in stages the map cannot place
    std::vector<std::string> notes;        // what could not be read, in plain words
};

// `read_all` reads a file of the player's copy by path ("World/Byaml/FieldLight_course.byaml"). Always fills what it could.
void load_map_world(const std::function<bool(const std::string&, std::vector<uint8_t>*)>& read_all, albw_ui::MapWorld world, MapWorldData* out);

}  // namespace albw_viewer
