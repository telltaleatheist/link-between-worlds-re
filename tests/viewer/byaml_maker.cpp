// A made-up message map (Message.byaml: set name -> the layouts whose messages it holds), from the BYAML tests' own writer.
#define main byaml_tests_main
#include "../assets/byaml_tests.cpp"
#undef main

#include "maker.h"

Blob make_message_map() {
    return build(H({{"Boot", A({S("Gm_AppleB")})}, {"FieldLight", A({S("Gm_ZooB")})}}));
}
