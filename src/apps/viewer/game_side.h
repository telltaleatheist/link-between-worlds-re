// The game's own code in the viewer (docs/viewer.md, "The room's music"): the room's music is the game's choice
// (0x005382AC, src/game/sound/music_choice.cpp), asked of the game's own objects. Once per process the game's start-up
// runs as main runs it (src/game/app/app_framework.h, runStartUp) over the player's dump, then the audio task's prepare
// opens the sound archive, Mapdata.byaml is read into the game's Mapdata object (0x004AB7F0) and a save object stands
// with a new file's flags. The game's objects are the process's, so the start is the first viewer's, over its dump.
#pragma once
#include <string>

#include "game/common/object_00709df8.h"

namespace albw_viewer {

// Runs the start once, over the dump at `dump` (code.bin's tables already loaded: albw::loadGameTables); later calls
// give the first one's answer, and false for another dump. False with *why when it cannot run.
bool start_game_side(const std::string& dump, std::string* why);

// The room of the stage named `stage`: its kind and its number in the kind, from the row of the game's Mapdata object
// that has its name (+0x08 0). False when no row has it.
bool game_room(const std::string& stage, albw::Room* out);

// The game's choice for `room` with the flag 1, as 0x00539000 asks it: the name, or "" when it chooses none (or the
// archive has no sound by the name it made).
std::string game_room_music(const albw::Room& room);

}  // namespace albw_viewer
