// Our side of startup_scene_steps.py's ops: the steps around the scene's drawing.
#ifndef ALBW_TESTS_OBJECTS_SCENE_STEPS_OPS_H
#define ALBW_TESTS_OBJECTS_SCENE_STEPS_OPS_H

#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "frame_draw_ops.h"
#include "platform/ctr/le_bytes.h"
#include "game/common/object_0070bb18.h"
#include "game/graphics/holder_2c3034.h"
#include "game/graphics/render_cameras.h"

namespace objtest {
namespace scene_steps_ops {

using frame_draw_ops::bytes;
using frame_draw_ops::hx;
using albw::display::Holder2C3034;
using albw::display::RenderSingleton;

struct View : albw::display::FollowingView {
    uint32_t i = 0, pairs = 0, call = 0;
    std::vector<std::string>* calls = nullptr;
    void clear(bool on) override { calls->push_back("clear:" + hx(i) + "," + hx(on)); }
    void put(albw::gpu::CommandCursor& c, uint32_t n) const {
        for (uint32_t j = 0; j < n; ++j, c.at += 8) {
            uint32_t* const out = albw::gpu::commandSpace(c.at, 2, 0);
            out[0] = 0x100 * i + j;
            out[1] = 0x000F0000 | j;
        }
    }
    void draw(albw::gpu::CommandCursor& c) override {
        calls->push_back("draw:" + hx(i));
        put(c, pairs);
        if (call) {
            c.call(0x14000000 + 0x1000 * i, 0x40);
            put(c, 1);
        }
    }
};

inline void put(const std::string& what, const std::vector<uint32_t>& v) {
    RenderSingleton*& rs = RenderSingleton::sInstance;
    if (what == "flag") rs->m2C18[v.at(0)] = uint8_t(v.at(1));
    else if (what == "list") rs->lists[v.at(0)].count = int32_t(v.at(1));
    else if (what == "direct") rs->stereoSets[v.at(0)]->m2C8 = v.at(1);
    else if (what == "commands") Holder2C3034::sInstance->commands = nullptr;
    else if (what == "pool") rs->poolC.array.ptrNum = int32_t(v.at(0));
    else if (what == "pool1") rs->poolB.array.ptrNum = int32_t(v.at(0));
    else if (what == "skip") RenderSingleton::sNoMeshes = v.at(0);
    else if (what == "rs") rs = nullptr;
    else if (what == "holder") Holder2C3034::sInstance = nullptr;
    else std::abort();
}

// What the singleton keeps of the layer worked on, and the lights' answer.
inline std::string chosen() {
    const RenderSingleton& rs = *RenderSingleton::sInstance;
    const albw::Object70BB18* const lights = albw::Object70BB18::sInstance;
    const uint16_t shorts[2] = {rs.m18, rs.m1A};
    std::string out = hx(rs.m14) + "," + bytes(reinterpret_cast<const uint8_t*>(shorts), 4) + "," + (rs.lastMesh ? "last" : "-");
    std::string view = "-";
    for (uint32_t i = 0; i < 3; ++i) {
        const albw::display::StereoCameraSet& s = *rs.stereoSets[i];
        if (rs.layerView == s.lookAt.view)
            view = hx(i) + ":14";
        else if (rs.layerView == s.direct.view)
            view = hx(i) + ":194";
    }
    out += "," + view + "," + hx(!rs.lights ? 0 : rs.lights == &lights->buffers ? 0x10 : 1);
    uint8_t kept[8] = {};
    std::memcpy(kept, &rs.m28, 4);
    kept[4] = rs.m2C;
    kept[5] = rs.m2D;
    std::memcpy(kept + 6, &rs.m2E, 2);
    out += "," + bytes(kept, 8);
    out += "," + hx(!rs.layerMeshes ? 0 : rs.layerMeshes == &rs.poolC ? 0x207C : 0x1870);
    out += "," + hx(rs.layerList ? 0x288C + 0xC * uint32_t(rs.layerList - rs.lists) : 0);
    out += ",[";
    for (uint32_t i = 0; i < 3; ++i)
        if (rs.gpuMemory[i] == rs.list4C)
            out += hx(i);
    return out + "]," + hx(lights ? lights->mFAB : 0);
}

template <class Screens>
bool op(const std::string& line, albw::AppFramework& fw, std::vector<std::string>& calls, const Screens& screens, std::string& out) {
    std::istringstream in(line);
    std::string kind, what;
    in >> kind;
    if (kind.compare(0, 2, "ly") != 0)
        return false;
    if (kind == "lyput")
        in >> what;
    std::vector<uint32_t> v;
    for (std::string w; in >> w;)
        v.push_back(uint32_t(std::strtoul(w.c_str(), nullptr, 16)));
    RenderSingleton* const rs = RenderSingleton::sInstance;
    albw::display::StereoCameraSet* const first = rs ? rs->stereoSets[0] : nullptr;
    out = "-";
    if (kind == "lyviews") {
        static std::vector<std::unique_ptr<View>> views;
        for (size_t i = 0; i + 1 < v.size(); i += 2) {
            views.push_back(std::make_unique<View>());
            View& w = *views.back();
            w.i = uint32_t(i / 2);
            w.pairs = v[i];
            w.call = v[i + 1];
            w.calls = &calls;
            Holder2C3034::sInstance->list.pushBack(&w.node);
        }
    } else if (kind == "lyfog") {
        for (size_t i = 0; i < 5; ++i)
            first->m2CC[i] = uint8_t(v.at(i));
        for (uint32_t i = 0; i < sizeof first->cleared; ++i)
            first->cleared[i] = uint8_t(7 * i + 3);
        first->m524 = uint8_t(v.at(5));
    } else if (kind == "lywords") {
        albw::AppFramework::Pair16C& p = fw.m16C[v.at(0)];
        p.m00 = v.at(1);
        for (uint32_t j = 0; j < v[1]; ++j)
            p.buffer[j] = 0x1000 * (v[0] + 1) + j;
    } else if (kind == "lyput") {
        put(what, v);
    } else if (kind == "lyeye") {
        for (size_t i = 0; i < 12; ++i)
            rs->stereoSets[v.at(0)]->cameras[v.at(1)].view[i] = albw_f32_from_bits(v.at(2 + i));
    } else if (kind == "lydraw") {
        Holder2C3034::drawViews(Holder2C3034::sInstance, int(v.at(0)));
        out = frame_draw_ops::answer(fw, screens) + ";" + hx(uint32_t(rs->poolC.array.ptrNum)) + "," + hx(first->m524);
    } else if (kind == "lylayer") {
        v.at(0) == 0 ? RenderSingleton::recordLayer0(rs) : v[0] == 1 ? RenderSingleton::recordLayer1(rs) : RenderSingleton::recordLayer2(rs);
        out = chosen() + ";" + frame_draw_ops::kept(*rs->gpuMemory[v[0]], fw, screens);
    } else if (kind == "lychoose") {
        rs->chooseLayer(v.at(0));
        out = chosen();
    } else if (kind == "lymeshes") {
        rs->drawMeshes(rs->gpuMemory[0]->cursor, int(v.at(0)));
        out = chosen();
    } else if (kind == "lyturn") {
        uint8_t* const t = albw::Object70BB18::sInstance->buffers.table;
        const uint32_t at[6] = {0x18, 0x1C, 0x24, 0x38, 0x3C, 0x44};
        const auto isByte = [](uint32_t a) { return a == 0x24 || a == 0x44; };
        const auto word = [&](uint32_t a, uint32_t x) { std::memcpy(t + a, &x, 4); };
        for (uint32_t i = 0; i < 6; ++i)
            isByte(at[i]) ? void(t[at[i]] = 0x5A) : word(at[i], 0x100 + i);
        word(0x48, v.at(0));
        albw::Object70BB18::sInstance->turnTable();
        out.clear();
        for (const uint32_t a : at)
            out += hx(isByte(a) ? t[a] : albw_ctr::le32(t + a)) + ",";
        out += hx(albw_ctr::le32(t + 0x48));
    } else {
        std::abort();
    }
    return true;
}

}  // namespace scene_steps_ops
}  // namespace objtest

#endif
