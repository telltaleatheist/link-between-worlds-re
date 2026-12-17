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
