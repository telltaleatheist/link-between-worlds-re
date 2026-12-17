// A made-up message map (Message.byaml: set name -> the layouts whose messages it holds), from the BYAML tests' own writer.
#define main byaml_tests_main
#include "../assets/byaml_tests.cpp"
#undef main

#include "maker.h"

Blob make_message_map() {
    return build(H({{"Boot", A({S("Gm_AppleB")})}, {"FieldLight", A({S("Gm_ZooB")})}}));
}

static ByamlNode placed(const char* name, double sx, double ry, double tx, double tz) {
    ByamlNode a = actor(7, 6, 1, {}, {I(0), I(0), I(0), I(0)}, name, -1);
    for (auto& f : a.fields)
        if (f.first == "SRT") f.second = A({F(sx), F(sx), F(sx), F(0), F(ry), F(0), F(tx), F(0), F(tz)});
    return a;
}

Blob make_scene_stage() {
    ByamlNode unnamed = placed("x", 1, 0, 0, 0);
    for (size_t i = 0; i < unnamed.fields.size(); i++)
        if (unnamed.fields[i].first == "NME") unnamed.fields.erase(unnamed.fields.begin() + (long)i);
    ByamlNode objs = A({placed("room_floor", 2, 0, 100, 0), placed("Invalid", 1, 0, 0, 0), unnamed, placed("gone_model", 1, 0, 0, 0), placed("room_floor", 1, 0.5, 0, -30)});
    return build(H({{"Objs", objs}, {"Rails", A({})}, {"System", A({placed("room_floor", 1, 0, 5, 0)})}}), false, 1);
}

static ByamlNode maiamai_at(int number, double tx, double tz) {
    ByamlNode a = actor(kMaiamaiActorId, 4, 35 + number, {I(number), I(4), I(0)}, {I(4), I(0), I(950), I(0)}, nullptr, 8);
    for (auto& f : a.fields)
        if (f.first == "SRT") f.second = A({F(1), F(1), F(1), F(0), F(0), F(0), F(tx), F(0), F(tz)});
    return a;
}

static Blob stage_of(std::vector<ByamlNode> objs) {
    return build(H({{"Objs", A(objs)}, {"Rails", A({})}, {"System", A({})}}), false, 1);
}

Blob make_map_course() {
    return build(H({{"FLR", A({})},
                    {"SET", A({H({{"NME", S("StageA")}, {"POS", A({F(10), F(0), F(20)})}}), H({{"NME", S("StageB")}, {"POS", A({F(-30), F(0), F(5)})}}),
                               H({{"NME", S("StageMissing")}, {"POS", A({F(0), F(0), F(0)})}})})},
                    {"KST", A({A({I(1), I(0)}), A({I(2), I(0)}), A({I(3), I(1)})})}}), false, 1);
}

Blob make_map_stage_a() { return stage_of({maiamai_at(2, 1, 2), placed("somewhere", 1, 0, 50, 50), maiamai_at(3, 3, -4)}); }
Blob make_map_stage_b() { return stage_of({maiamai_at(1, 4, 6)}); }

static ByamlNode scene_row(const char* name, int kind, int sub, int group) {
    return A({S(name), S("made up"), I(kind), I(sub), S("nobody"), I(group)});
}

Blob make_mapdata() {
    return build(H({{"numeric", A({I(1), I(1)})},
                    {"scene", A({scene_row("RoomA", 0, 0, 4), scene_row("RoomB", 2, 0, 1), scene_row("RoomC", 3, 0, 0), scene_row("RoomD", 7, 0, 0),
                                 scene_row("RoomE", 0, 1, 5), scene_row("RoomGone", 0, 2, 4), A({S("Short"), S("row"), I(1)}),
                                 A({S("Long"), S("row"), I(0), I(0), S("n"), I(0), I(9)}), A({S("Odd"), S("row"), I(0), I(0), S("n"), S("x")})})}}));
}

Blob make_mapdata_without_scenes() {
    return build(H({{"numeric", A({I(1)})}}));
}
