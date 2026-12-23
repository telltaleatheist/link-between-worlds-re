// Our side of startup_scene_steps.py's ops: the steps around the scene's drawing.
#ifndef ALBW_TESTS_OBJECTS_SCENE_STEPS_OPS_H
#define ALBW_TESTS_OBJECTS_SCENE_STEPS_OPS_H

#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "frame_draw_ops.h"
#include "game/graphics/display.h"
#include "game/sead/task_scene.h"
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
    else if (what == "viewport") {
        sead::TaskRender& task = *sead::TaskRender::sInstance;
        task.m1B8 = v.at(0) == 1 ? task.m1B0 : v[0] == 2 ? task.m1B4 : nullptr;
    }
    else if (what == "nolist") (v.at(0) ? rs->stateListVram : rs->fixedListVram) = 0;
    else if (what == "bare") {
        auto& viewport = const_cast<albw::display::RenderViewport&>(*sead::TaskRender::sInstance->m1B8);
        viewport.commandsVram = 0;
        viewport.commands = nullptr;
    }
    else if (what == "used") rs->cameraSets[v.at(0)]->m2C8 = v.at(1);
    else if (what == "near") rs->m2C10 = albw_f32_from_bits(v.at(0));
    else if (what == "far") rs->m2C14 = albw_f32_from_bits(v.at(0));
    else if (what == "depth") const_cast<albw::display::LastScreen&>(albw::display::lastScreen()).m34 = albw_f32_from_bits(v.at(0));
    else if (what == "light") albw::Object70BB18::sInstance = nullptr;
    else if (what == "task") sead::TaskRender::sInstance = nullptr;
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

// What the last draw drew with: its camera set, the camera and projection in it, and the frustum.
inline std::string drawn() {
    using namespace albw::display;
    const RenderSingleton& rs = *RenderSingleton::sInstance;
    std::string set = "-", camera = "-", projection = "-", view = "-";
    for (uint32_t i = 0; i < 3; ++i) {
        const StereoCameraSet& s = *rs.stereoSets[i];
        const CameraSet& p = *rs.cameraSets[i];
        if (rs.drawnSet == &s) {
            set = hx(i);
            for (uint32_t e = 0; e < 2; ++e)
                if (rs.drawnCamera == &s.cameras[e])
                    camera = hx(0x6D0 + 0x64 * e);
        } else if (rs.drawnSet == &p) {
            set = hx(3 + i);
            camera = rs.drawnCamera == &p.lookAt ? "10" : rs.drawnCamera == &p.direct ? "190" : "?";
            projection = rs.drawnProjection == &p.perspective ? "68" : rs.drawnProjection == &p.directProjection ? "1f4" : "?";
        }
        if (rs.layerView == p.lookAt.view || rs.layerView == p.direct.view)
            view = hx(3 + i) + (rs.layerView == p.lookAt.view ? ":14" : ":194");
    }
    const FrustumProjection& f = rs.frustum;
    if (rs.drawnProjection == &f)
        projection = "f";
    const uint8_t made[2] = {f.dirty, f.m05};
    std::string out = set + "," + camera + "," + projection + "," + bytes(made, 2) + "," + view + "," + hx(albw_f32_bits(lastScreen().m34)) + ";";
    const float sides[6] = {f.nearZ, f.farZ, f.top, f.bottom, f.left, f.right};
    std::string words;
    const auto add = [&](const float* v, int n) {
        for (int i = 0; i < n; ++i)
            words += (words.empty() ? "" : ",") + hx(albw_f32_bits(v[i]));
    };
    add(f.base, 16);
    add(f.finished, 16);
    add(sides, 6);
    return out + words;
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
    } else if (kind == "lycam") {
        albw::display::CameraSet& s = *rs->cameraSets[v.at(0)];
        for (size_t i = 0; i < 12; ++i) {
            s.lookAt.view[i] = albw_f32_from_bits(v.at(1 + i));
            s.direct.view[i] = albw_f32_from_bits(v.at(1 + i) ^ 0x80000000);
        }
    } else if (kind == "lyproj") {
        albw::display::DirectProjection& p = v.at(0) < 3 ? rs->stereoSets[v[0]]->projections[v.at(1)] : rs->cameraSets[v[0] - 3]->directProjection;
        for (size_t i = 0; i < 16; ++i)
            p.matrix[i] = albw_f32_from_bits(v.at(2 + i));
        p.dirty = 1;
    } else if (kind == "lyplay") {
        BlockCheck told(kMarks);
        (v.at(0) == 0 ? RenderSingleton::drawLayer0 : v[0] == 1 ? RenderSingleton::drawLayer1 : RenderSingleton::drawLayer2)(rs, int(v.at(1)));
        out = chosen() + ";" + drawn() + ";" + frame_draw_ops::answer(fw, screens);
        told.finish(out);
    } else if (kind == "lyunder") {
        static albw::display::EyeView made[2];
        albw::display::EyeView& e = made[v.at(0)];
        e.under = uint8_t(v.at(1));
        e.flags = v.at(2);
        e.setup.m00 = v.at(3);
        e.pictureBytes = v.at(4);
        rs->eyeViews[v[0]] = v[1] != 2 ? &e : nullptr;
    } else if (kind == "lypick") {
        rs->chooseEye(int(v.at(0)), v.at(1));
        out = drawn();
    } else if (kind == "lyview") {
        albw::gpu::CommandCursor& c = rs->gpuMemory[v.at(0)]->cursor;
        rs->drawView(&c);
        const uint32_t words[5] = {c.at, c.start, c.piece, c.lengthSlot, c.firstBytes};
        out = bytes(reinterpret_cast<const uint8_t*>(words), sizeof words);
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
        CursorCheck told(rs->gpuMemory[0]->cursor, kMarks);
        rs->drawMeshes(rs->gpuMemory[0]->cursor, int(v.at(0)));
        out = chosen();
        told.finish(out);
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
