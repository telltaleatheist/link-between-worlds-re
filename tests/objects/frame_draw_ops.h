// Our side of startup_frame_draw.py's ops: the frame's drawing, the framework's slot +0x68.
#ifndef ALBW_TESTS_OBJECTS_FRAME_DRAW_OPS_H
#define ALBW_TESTS_OBJECTS_FRAME_DRAW_OPS_H

#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_arith.h"
#include "game/app/app_framework.h"
#include "game/graphics/display.h"
#include "game/graphics/gpu_memory.h"
#include "game/sead/method_tree.h"

namespace objtest {
namespace frame_draw_ops {

inline std::string hx(uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "%x", v);
    return b;
}

inline std::string bytes(const uint8_t* p, size_t n) {
    static const char kDigits[] = "0123456789abcdef";
    std::string out;
    for (size_t i = 0; i < n; ++i) {
        out += kDigits[p[i] >> 4];
        out += kDigits[p[i] & 15];
    }
    return out;
}

// A tree's draw: its words put at the cursor.
struct Draw : sead::IDelegate {
    uint32_t tree = 0, pairs = 0;
    std::vector<std::string>* calls = nullptr;
    void invoke() override {
        albw::gpu::State& g = albw::gpu::State::instance();
        for (uint32_t i = 0; i < pairs; ++i) {
            const uint32_t words[2] = {tree + i, 0x000F0000 | i};
            std::memcpy(g.current->memory.data() + (g.cursor - g.current->base) + 8 * i, words, 8);
        }
        albw::gpu::advanceCursor(8 * pairs);
        calls->push_back("D" + hx(tree));
    }
};

// The current block and both targets' setups; `screens` prints a target's.
template <class Screens>
std::string answer(const albw::AppFramework& fw, const Screens& screens) {
    const albw::gpu::State& g = albw::gpu::State::instance();
    const albw::gpu::BlockNode* const b = g.current;
    if (!b)
        return "-";
    return hx(b->recordCount) + "," + hx(b->used) + "," + hx(b->m14) + ":" + bytes(b->memory.data(), g.cursor - b->base) + ":" +
           bytes(b->memory.data() + b->size, 28 * b->recordCount) + ";" + screens(*fw.m11C) + ";" + screens(*fw.m120);
}

template <class Screens>
bool op(const std::string& line, albw::AppFramework& fw, std::vector<std::string>& calls, const Screens& screens,
        std::string& out) {
    std::istringstream in(line);
    std::string kind;
    in >> kind;
    if (kind.compare(0, 2, "fd") != 0)
        return false;
    std::string what;
    if (kind == "fdput")
        in >> what;
    std::vector<uint32_t> v;
    for (std::string w; in >> w;)
        v.push_back(uint32_t(std::strtoul(w.c_str(), nullptr, 16)));
    const auto f = [&](size_t i) { return albw_f32_from_bits(v.at(i)); };
    out = "-";
    if (kind == "fdput") {
        if (what == "mask") fw.m168 = int32_t(v.at(0));
        else if (what == "nobottom") fw.m189 = uint8_t(v.at(0));
        else if (what == "frame") fw.m124 = v.at(0);
        else if (what == "tree") fw.methodTreeMgr = nullptr;
        else if (what == "color") {
            fw.createArg.m24 = f(0);
            fw.createArg.m28 = f(1);
            fw.createArg.m2C = f(2);
            fw.createArg.m30 = f(3);
        } else {
            fw.createArg.m10 = v.at(0);
            fw.createArg.m14 = v.at(1);
            fw.createArg.m18 = v.at(2);
            fw.createArg.m1C = v.at(3);
        }
        return true;
    }
    if (kind == "fdblock") {
        albw::gpu::selectBlock(v.at(0) < 2 ? fw.blocks128[v[0]] : 0);
        return true;
    }
    if (kind == "fdset") {
        sead::ScreenSetup& s = v.at(0) == 0 ? fw.screens : v[0] == 1 ? fw.m11C->setup : fw.m120->setup;
        switch (v.at(1)) {
        case 0x00: s.m00 = v.at(2); break;
        case 0x04: s.m04 = uint8_t(v.at(2)); break;
        case 0x05: s.m05 = uint8_t(v.at(2)); break;
        case 0x08: s.m08 = int32_t(v.at(2)); break;
        case 0x0C: s.m0C = int32_t(v.at(2)); break;
        case 0x28: s.m28 = uint8_t(v.at(2)); break;
        case 0x2C: s.m2C = int32_t(v.at(2)); break;
        case 0x30: s.m30 = int32_t(v.at(2)); break;
        default: std::abort();
        }
        return true;
    }
    if (kind == "fddraw") {
        auto* const trees = static_cast<sead::MethodTreeMgr49546C*>(fw.methodTreeMgr);
        Draw draws[3];
        sead::MethodTreeNode* const roots[3] = {trees ? &trees->topRootDraw : nullptr, trees ? &trees->rightRootDraw : nullptr,
                                                trees ? &trees->btmRootDraw : nullptr};
        const uint32_t at[3] = {0x110, 0x394, 0x250};
        sead::IDelegate* kept[3] = {};
        for (int i = 0; trees && i < 3; ++i) {
            draws[i].tree = at[i];
            draws[i].pairs = v.at(0);
            draws[i].calls = &calls;
            kept[i] = roots[i]->method;
            roots[i]->method = &draws[i];
        }
        fw.drawScreens();
        for (int i = 0; trees && i < 3; ++i)
            roots[i]->method = kept[i];
    } else if (kind == "fdlayer") {
        fw.clearLayer(int32_t(v.at(0)));
    } else if (kind == "fdclear") {
        const float color[4] = {f(3), f(4), f(5), f(6)};
        fw.m11C->clear(v.at(0), color, f(2), uint8_t(v.at(1)));
    } else if (kind == "fdout") {
        v.at(0) == 0 ? fw.copyTop() : v[0] == 1 ? fw.copyRight() : fw.copyBottom();
    } else if (kind == "fdfill") {
        albw::display::clearScreen(fw.m11C->setup, v.at(0), v.at(1) != 0);
    } else if (kind == "fdcopy") {
        albw::display::copyScreen(fw.buffers130[0], fw.screens, int32_t(v.at(0)), int32_t(v.at(1)), v.at(2), v.at(3));
    } else {
        return false;
    }
    out = answer(fw, screens);
    return true;
}

}  // namespace frame_draw_ops
}  // namespace objtest

#endif
