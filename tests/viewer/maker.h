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

// The map page's files, all made up: a light course (SET: StageA at origin 10 0 20, StageB at -30 0 5, StageMissing with no stage file; KST: three Maiamai, numbers
// 1 to 3), StageA (number 2 at 1 0 2, number 3 at 3 0 -4 and another actor), StageB (number 1 at 4 0 6). No dark course.
Blob make_map_course();
Blob make_map_stage_a();
Blob make_map_stage_b();

// A Mapdata.byaml with the scene list's rows [name, description, kind, number in kind, author, sound group]: RoomA (kind 0, group 4), RoomB (kind 2, group 1),
// RoomC (kind 3, group 0), RoomD (kind 7, group 0), RoomE (group 5), RoomGone (kind 0, group 4; the dump has no archive for it), and three rows the reader
// skips: one of three fields, one of seven, and one whose group is text.
Blob make_mapdata();
// The same without the "scene" list.
Blob make_mapdata_without_scenes();
