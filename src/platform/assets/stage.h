// A stage file (Byaml/<Stage>_stage.byaml) read into its actors, and a course file (Byaml/<Course>_course.byaml)'s Maiamai table. Both come from the
// player's own copy at run time; this code holds no game data. docs/stages.md has the layout, which fields are traced to the game's code and
// which are not.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "byaml.h"

namespace albw_assets {

// One placed thing: an entry of a stage's `Objs` or `System` list.
struct StageActor {
    bool system = false;           // from `System` (the stage's own parts) rather than `Objs`
    int32_t id = 0;                // ID: the kind of actor (the number the stage files use; its name is not in the file)
    int32_t type = 0;              // TYP
    int32_t unique = 0;            // UNQ
    int32_t serial = -1;           // SER, or -1 when the entry has none
    int32_t clip = 0;              // CLP
    std::string name;              // NME, empty when there is none
    float scale[3] = {1, 1, 1};    // SRT: scale, rotation, translation
    float rotation[3] = {0, 0, 0};
    float position[3] = {0, 0, 0};
    std::vector<double> args;      // ARG (integers and floats alike)
    int32_t flags[4] = {0, 0, 0, 0};   // FLG: the game stores them as u8, u8, u16 (a save flag id: the third), u16 (0x0027ACA4)
    size_t link_count = 0;         // LNK
};

struct Stage {
    std::vector<StageActor> actors;   // Objs first, then System, in file order
    size_t object_count = 0;          // how many of them came from Objs
    size_t rail_count = 0;            // Rails
};

// Reads a parsed stage file. False with a message when it is not the shape the game's files have (a missing list, an entry that is not a hash, a
// field of the wrong kind). An entry without NME or SER is fine; one without ID, TYP, UNQ, SRT or ARG is not.
bool stage_from_byaml(const ByamlNode& root, Stage* out, std::string* error);

// A course file's Maiamai table (KST): one entry per Maiamai, its number and its region group.
struct CourseMaiamai {
    int32_t number = 0;
    int32_t group = 0;
};
bool course_maiamai_from_byaml(const ByamlNode& root, std::vector<CourseMaiamai>* out, std::string* error);

// A course file's stage list (SET): each stage in the course and the origin that is added to the positions of everything it places (the spawner's
// Vec3 add at 0x00279D34; docs/map.md). The map uses the origin's x and z.
struct CourseStage {
    std::string name;              // NME
    float origin[3] = {0, 0, 0};   // POS
};
bool course_stages_from_byaml(const ByamlNode& root, std::vector<CourseStage>* out, std::string* error);

// The actor kind the stage files place Maiamai as: found by data, not by a name (docs/stages.md has the evidence: 50 per world, numbered 1 to 50,
// each number in the stage its KST region group says).
constexpr int32_t kMaiamaiActorId = 308;

struct MaiamaiPlace {
    int32_t number = 0;            // ARG[0]: 1 to 50 within a world
    int32_t hiding = 0;            // ARG[1]: how it is hidden (not decoded)
    float position[3] = {0, 0, 0};
    int32_t appear_flag = 0;       // FLG[2]
};
// Every Maiamai the stage places, in file order.
std::vector<MaiamaiPlace> maiamai_in_stage(const Stage& s);

}  // namespace albw_assets
