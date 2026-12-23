// Our side of startup_own_draw.py's ops: a type 2 instance's mesh, and the shader holder's two draws.
#ifndef ALBW_TESTS_OBJECTS_OWN_DRAW_OPS_H
#define ALBW_TESTS_OBJECTS_OWN_DRAW_OPS_H

#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#include "game/graphics/model_instance2.h"
#include "game/graphics/shader_holder.h"
#include "mesh_draw_ops.h"

namespace objtest {
namespace own_draw_ops {

using namespace albw::display;
using frame_draw_ops::bytes;
using frame_draw_ops::hx;

inline std::vector<std::string>* gNotes;

struct Shown : ShaderDrawn {
    uint32_t i = 0, array = 3;
    int32_t then = 0;
    void show(uint32_t way, albw::gpu::CommandCursor& c) {
        gNotes->push_back("shown:" + hx(i) + "," + hx(8 + 4 * way) + "," + hx(c.at - c.start));
        uint32_t* const out = albw::gpu::commandSpace(c.at, 2, 0);
        out[0] = 0x900 + 0x10 * way + i;
        out[1] = 0x000F0000 + i;
        c.at += 8;
        if (array < 3)
            ShaderHolder::sInstance->arrays[array].array.ptrNum = then;
    }
    void drawSecond0(albw::gpu::CommandCursor& c) override { show(0, c); }
    void drawFirst0(albw::gpu::CommandCursor& c) override { show(1, c); }
    void drawSecond5(albw::gpu::CommandCursor& c) override { show(2, c); }
    void drawFirst1(albw::gpu::CommandCursor& c) override { show(3, c); }
};
inline Shown gShown[16];

inline bool op(const std::string& line, std::vector<std::string>& calls, std::string& out) {
    std::istringstream in(line);
    std::string kind;
    in >> kind;
    if (kind.compare(0, 2, "mz") != 0)
        return false;
    std::vector<std::string> words;
    for (std::string w; in >> w;)
        words.push_back(w);
    const auto x = [&](size_t i) { return uint32_t(std::strtoul(words.at(i).c_str(), nullptr, 16)); };
    auto* const inst = dynamic_cast<ModelInstance2*>(gInstance);
    ShaderHolder* const holder = ShaderHolder::sInstance;
    gNotes = &calls;
    out = "-";
    if (kind == "mztri") {
        inst->arrays->a[0].num = int32_t(x(0));
    } else if (kind == "mzuse") {
        inst->m1CC = x(0);
    } else if (kind == "mzat") {
        for (size_t k = 0; k < 12; ++k) {
            const uint32_t b = x(k);
            std::memcpy(inst->matrix1F0 + k, &b, 4);
        }
    } else if (kind == "mzbool") {
        const uint32_t v = x(0);
        const uint8_t b[4] = {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)};
        std::memcpy(const_cast<uint8_t*>(bchBytes(*inst->boolWord.file, inst->boolWord.at, 4, 0)), b, 4);
    } else if (kind == "mzbare") {
        inst->passes[x(0)].commands = nullptr;   // its two words stay where they are
    } else if (kind == "mzwords") {
        out = hx(*inst->passes[0].boolWord) + "," + hx(*inst->passes[0].drawCount) + ";" + hx(*inst->passes[1].boolWord) + "," +
              hx(*inst->passes[1].drawCount);
    } else if (kind == "mzitem") {
        Shown& s = gShown[x(0)];
        s.i = x(0);
        s.ways = uint8_t(x(1));
        s.array = x(2);
        s.then = int32_t(x(3));
    } else if (kind == "mzfill") {
        sead::PtrArrayImpl& a = holder->arrays[x(0)].array;
        a.ptrNum = int32_t(words.size()) - 1;
        for (size_t k = 1; k < words.size(); ++k)
            a.ptrs[k - 1] = words[k] == "-" ? nullptr : static_cast<ShaderDrawn*>(&gShown[x(k)]);
    } else if (kind == "mzpass") {
        holder->m37C88[6 * x(0) + x(1)] = uint8_t(x(2));
    } else if (kind == "mzout") {
        ShaderHolder::sLeftOut = x(0);
    } else if (kind == "mznolist") {
        (x(0) ? holder->shaderLists[x(0) - 1] : holder->fixedList).vram = 0;
    } else if (kind == "mzgone") {
        ShaderHolder::sInstance = nullptr;
    } else if (kind == "mzdraw") {
        static ShaderDraw1 first;
        static ShaderDraw2 second;
        albw::gpu::CommandCursor& c = RenderSingleton::sInstance->gpuMemory[0]->cursor;
        CursorCheck told(c, kMarks);
        const bool yes = (x(0) ? static_cast<DrawItem&>(second) : static_cast<DrawItem&>(first)).draw(x(1), c);
        const uint32_t n = c.at - c.start;
        out = hx(yes) + ";" + hx(c.at) + "," + hx(c.start) + "," + hx(c.piece) + "," + hx(c.lengthSlot) + "," + hx(c.firstBytes) + ";" +
              (n ? bytes(reinterpret_cast<const uint8_t*>(albw::gpu::commandSpace(c.start, n / 4, 0)), n) : "");
        told.finish(out);
    } else {
        std::abort();
    }
    return true;
}

}  // namespace own_draw_ops
}  // namespace objtest

#endif
