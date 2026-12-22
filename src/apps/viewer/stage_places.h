// Where a stage file (World/Byaml/<stage>_stage.byaml) puts things, read with the game's own code: its BYAML reader
// (src/game/common/byaml_iter.h), and an entry's place and numbers as the stage loader takes them
// (src/game/common/stage_file.h). docs/stages.md, "What the program reads".
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "game/common/object_00709df8.h"
#include "scene.h"

namespace albw_viewer {

// An entry of "Objs". Which actor it is comes from its ID by the game's own table (albw::actorOfEntryId, src/game/common/entry_actor.h).
struct StageObject {
    int32_t id = 0;
    int32_t number = 0;              // its first "ARG" number: a Maiamai's, 1 to 50 within a world
    float position[3] = {0, 0, 0};   // in the stage
    bool leads = false;              // what its numbers say if it is an exit (albw::exitRoom): whether it leads anywhere,
    albw::Room to;                   // and where
};

// Where Link comes in: a "System" entry the loader makes an entrance (0x0027BAFC).
struct StageEntrance {
    int32_t number = 0;
    float position[3] = {0, 0, 0};
};

struct StagePlaces {
    std::vector<albw_gfx::cpu::ScenePlacement> placed;   // every entry: "Objs", then "System", in file order; no name when it has none
    std::vector<StageObject> objects;                    // the "Objs" entries, in file order: the game reads "System" apart (0x0027BAFC)
    std::vector<StageEntrance> entrances;
};

// Reads a stage file. False with *why, and nothing in *out, when it is not one the game's reader takes, lacks a list, or an entry lacks its
// kind, place or numbers. The reader checks the file's header and string tables only.
bool read_stage(const std::vector<uint8_t>& file, StagePlaces* out, std::string* why);

}  // namespace albw_viewer
