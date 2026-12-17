// A made-up model file for the scene tests, from the model reader's own builder (tests/assets/model_tests.cpp): no game bytes.
// The builder's types share names with the BYAML tests' (byaml_maker.cpp), so it is put in a namespace of its own; its headers come first, outside it.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../../src/platform/assets/bch_model.h"

namespace model_maker {
#define main model_tests_main
#include "../assets/model_tests.cpp"
#undef main
}  // namespace model_maker
using namespace model_maker;

// (maker.h is not included: its Blob is another type here; the declaration is the same as there)

// A room piece of twelve vertices, 6 bytes each (three s16 at scale 1): vertices 0 to 3 a square 10 by 10 at height 2, 4 to 7 the same at height 6, 8 to 11 the
// same at height 4. Three sub-meshes: the floor (height 2, facing up), a ceiling (height 6, facing down) and a shelf (height 4, facing up).
std::vector<uint8_t> make_room_model(const char* name) {
    FileSpec fs;
    Bytes d(12 * 6, 0);
    for (int v = 0; v < 12; v++) {
        const int16_t y = v < 4 ? 2 : v < 8 ? 6 : 4;
        const int16_t pos[3] = {(int16_t)((v & 1) ? 10 : 0), y, (int16_t)((v & 2) ? 10 : 0)};
        for (int k = 0; k < 3; k++) { d[(size_t)v * 6 + 2 * k] = (uint8_t)pos[k]; d[(size_t)v * 6 + 2 * k + 1] = (uint8_t)((uint16_t)pos[k] >> 8); }
    }
    fs.raw_prefix = d;
    ModelSpec ms;
    ms.name = name;
    MeshSpec m;
    m.attrs = {{kAttrPosition, kTypeS16, 3, false, {}}};
    VBuf b;
    b.data_offset = 0;
    b.stride = 6;
    b.comps = {0};
    m.buffers = {b};
    auto sub = [](std::vector<uint32_t> idx) { SubSpec s; s.primitive = kPrimTriangles; s.idx16 = true; s.indices = idx; return s; };
    m.subs = {sub({0, 2, 1, 1, 2, 3}), sub({4, 5, 6, 5, 7, 6}), sub({8, 10, 9, 9, 10, 11})};
    ms.meshes = {m};
    fs.models = {ms};
    return build(fs);
}
