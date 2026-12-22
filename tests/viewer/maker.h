// Made-up dump pieces for the viewer's tests: no game bytes anywhere (docs/viewer.md). Built in two places because the helpers they use clash.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

typedef std::vector<uint8_t> Blob;

// A dump image (a bare .cxi holding a made-up RomFS) with the given files, each by its full path ("Archive/Lyt_Test.arc"); false if it could not be written.
bool write_dump(const std::string& path, const std::vector<std::pair<std::string, Blob>>& files);
// A plain SARC archive of the given files.
Blob make_sarc(const std::vector<std::pair<std::string, Blob>>& files);
// A page layout 320 x 240 named `name`: three touch targets B_A_00 and B_B_00 side by side, B_C_00 apart from them.
Blob make_page(const std::string& name);

// A sound archive with a stream "SE_STREAM", a wave "SE_WAVE" and a sequence "SE_SEQ", and the stream's file (the constant left 8000, right -4000 stereo
// loop of tests/audio/sound_tests.cpp).
void make_sound(Blob* csar, Blob* stream);

// A message file (MsgStdBn) with labels T_Title_00 "Hello", L_Btn_00_T_Name_00 "Part text", T_Name_00 "Plain name", T_Value_00 "User " and a name tag, and
// T_Color_00 "A" "B" around color tags.
Blob make_msbt();
// A made-up message project file ("MsgPrjBn") whose color list holds three colors; the second is (11, 22, 33, 44).
Blob make_msbp();
// A Message.byaml: set "Boot" holds Gm_AppleB, set "FieldLight" holds Gm_ZooB.
Blob make_message_map();

// A model file with one model, called `name`: a floor at height 2 facing up, a ceiling at height 6 facing down and a shelf at height 4 facing up, each a
// square 10 by 10 over x 0 to 10 and z 0 to 10 (the model has no materials of its own that the renderer could draw).
Blob make_room_model(const char* name = "room_floor");
// A stage file: Objs "room_floor" (scale 2, translation 100 0 0), "Invalid", one with no name, "gone_model" and "room_floor" again (rotation 0.5 about y,
// translation 0 0 -30); System "room_floor" (scale 1, translation 5 0 0).
Blob make_scene_stage();

// The map page's stage files, made up: StageA (Maiamai number 2 at 1 0 2, number 3 at 3 0 -4, a heart piece at -20 0 -30, another actor, an entry with the
// ID -1, and in `System` an entry with the heart piece's ID), StageB (number 1 at 4 0 6, a heart piece at 8 0 40). `maiamai_id`, `heart_id`: the IDs stage
// files give the two, which the tests take from the game's own table.
Blob make_map_stage_a(int maiamai_id, int heart_id);
Blob make_map_stage_b(int maiamai_id, int heart_id);
// A stage of these entries: `arg0`, `kind` and `number` are the "ARG" numbers 0, 10 and 11, an exit's entrance and room.
struct MapEntry {
    int id = 0, arg0 = 0, kind = 0, number = 0;
    float x = 0, y = 0, z = 0;
};
Blob make_map_stage(const std::vector<MapEntry>& objs, const std::vector<MapEntry>& system);
// Files that are no stage file: too short, no BYAML, no "Objs" or "System" list, an entry that is no hash or lacks its kind, place or numbers.
std::vector<Blob> make_bad_stages();

