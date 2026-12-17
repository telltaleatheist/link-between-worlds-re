// Which music a room plays (docs/sound.md, "Room music"). The game picks it with code, not with a field of the stage file: a scene row of
// World/Byaml/Mapdata.byaml gives the room's kind, its number in the kind and its sound group, and the function at 0x005382AC chooses a sound name
// from those and from event flags. This is that choice, written from the code with its addresses; the names it chooses from are read from the
// player's own code.bin at run time (tables at fixed places of the US build), so no name is in this program. Presentation side: the viewer starts
// the chosen sound through the sound player; the game's own sound code is not here.
#pragma once
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "byaml.h"

namespace albw_viewer {

// One entry of Mapdata.byaml's "scene" list: [name, description, kind, number in kind, author, sound group] (docs/sound.md).
struct SceneRow {
    std::string name;
    int kind = 0;     // field 2: 0 Hyrule field, 1 Lorule field, 2 indoors, 4 cave, 9 and up dungeons, ...
    int sub = 0;      // field 3: the scene's number among those of its kind
    int group = 0;    // field 5: the sound group, 0 to 36 (0: none)
};

// The names the chooser picks from, read from code.bin. Addresses are the US build's, in the game's own address space (code.bin loads at 0x00100000).
struct RoomMusicTables {
    std::vector<std::string> field;     // 0x007121C0, 27 pointers (read as names by 0x005382AC through the offsets from 0x0 to 0x68)
    std::vector<std::string> dungeon;   // 0x00712390, 11 pointers; kind 9 uses entry 0, kind 10 and up entry kind - 9
    std::vector<std::string> group;     // 0x007122D4, 37 pointers, one per sound group
    std::vector<bool> dungeon_null;     // the entry is a null pointer (after the start-up code at 0x005C1AE4 has filled the ones it fills)
    std::vector<bool> group_null;
    std::string telepathy;              // 0x005385F4: the sound whose playing the chooser asks about
    std::string event_medium;           // 0x0053860C
    std::string demo_format;            // 0x00538940, one %d
    std::string rental_shop;            // 0x0053894C
    std::string hyrule_barrier;         // 0x00538960
    std::string level_format;           // 0x00538EF8, one %d, appended to a name
};

constexpr uint32_t kCodeBinBase = 0x00100000;
constexpr int kFieldNames = 27, kDungeonNames = 11, kGroupNames = 37;

// Reads the tables. False with *why when a pointer leaves code.bin or a name is not plain text.
bool read_room_music_tables(const uint8_t* code, size_t size, RoomMusicTables* out, std::string* why);

// What the choice reads besides the room: the event flags that are set (docs/sound.md names each) and which sounds are playing now. The default is
// the first visit: no flag set, nothing playing.
struct RoomMusicInput {
    SceneRow room;
    std::set<int> flags;
    std::set<std::string> playing;
    bool entry_check = false;    // the result of the function at 0x0058843C asked in the Lorule field case, which is not traced; false
};

enum class RoomMusicStatus {
    Chosen,        // a name was chosen
    Silent,        // the code chooses nothing for this room and these flags
    NullEntry      // the code would use a table entry that is still a null pointer; what the game then does is not traced
};

struct RoomMusic {
    RoomMusicStatus status = RoomMusicStatus::Silent;
    std::string name;
    std::vector<int> consulted;   // the event flags the code asked about on the way, in order, each once
};

RoomMusic choose_room_music(const RoomMusicTables& t, const RoomMusicInput& in);

// Mapdata.byaml's rows (false with *why when it is not the list the reader knows; rows that are not 6 fields are skipped and counted in *skipped).
bool scene_rows_from_byaml(const albw_assets::ByamlNode& root, std::vector<SceneRow>* out, int* skipped, std::string* why);

// shared/room_music.toml: [condition.<key>] with flag = "0x136" and viewer_value = true or false. Returns the flags whose value is true; errors one
// line each.
void parse_room_music_conditions(const std::string& text, std::set<int>* flags, std::vector<std::string>* errors);

}  // namespace albw_viewer
