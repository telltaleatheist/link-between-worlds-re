// Our side of startup_shadow.py's ops: the shadows.
#ifndef ALBW_TESTS_OBJECTS_SHADOW_OPS_H
#define ALBW_TESTS_OBJECTS_SHADOW_OPS_H

#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#include "game/graphics/render_mgr.h"
#include "game/graphics/shadow_shapes.h"
#include "mesh_draw_ops.h"

namespace objtest {
namespace shadow_ops {

using namespace albw::display;
using frame_draw_ops::bytes;
using frame_draw_ops::hx;

inline Shadow* gShadows[16];   // never destroyed at exit: the heap they joined is gone by then

inline std::string lists() {
    std::string out;
    for (const sead::OffsetList& list : ShadowShapes::sInstance->lists) {
        out += "/" + hx(uint32_t(list.count)) + ":";
        for (const sead::ListNode* n = list.front(); n != list.end(); n = n->next)
            for (uint32_t k = 0; k < 16; ++k)
                if (gShadows[k] && n == &gShadows[k]->node)
                    out += (n == list.front() ? "" : ",") + hx(k);
    }
    return out;
}

inline std::string shadow(uint32_t i) {
    const Shadow& s = *gShadows[i];
    uint8_t b[0xA8] = {};
    b[0x18] = s.shape;
    std::memcpy(b + 0x1C, s.boxMin, 12);
    std::memcpy(b + 0x28, s.boxMax, 12);
    std::memcpy(b + 0x34, s.matrix, 48);
    std::memcpy(b + 0x64, s.rotation, 36);
    std::memcpy(b + 0x88, s.position, 12);
    std::memcpy(b + 0x94, s.scale, 12);
    const uint8_t last[8] = {s.moved, s.shown, uint8_t(s.kind), s.seen, uint8_t(s.wait), uint8_t(s.wait >> 8), s.boxOld, s.boxed};
    std::memcpy(b + 0xA0, last, 8);
    return bytes(b + 0x18, 0xA8 - 0x18) + lists();
}

// Whether a draw is said to be a shadow's, moved by its own matrix.
inline bool isShadow(const albw_gfx::record::Piece& p) {
    for (const Shadow* const s : gShadows)
        if (s && p.source.object == recorder().object(s))
            return p.source.kind == albw_gfx::record::Source::ModelShadow && !p.source.part && p.moving_count == 3 &&
                   p.moving_first == ShadowShapes::sInstance->coneF->uniforms[0]->slots[2].first;
    return false;
}

inline bool op(const std::string& line, std::string& out) {
    std::istringstream in(line);
    std::string kind;
    in >> kind;
    if (kind.compare(0, 2, "mh") != 0)
        return false;
    std::vector<std::string> words;
    for (std::string w; in >> w;)
        words.push_back(w);
    const auto x = [&](size_t i) { return uint32_t(std::strtoul(words.at(i).c_str(), nullptr, 16)); };
    const auto floats = [&](size_t i, float* to, size_t n) {
        for (size_t k = 0; k < n && i + k < words.size(); ++k) {
            const uint32_t b = x(i + k);
            std::memcpy(to + k, &b, 4);
        }
    };
    ShadowShapes& shapes = *ShadowShapes::sInstance;
    RenderSingleton& rs = *RenderSingleton::sInstance;
    out = "-";
    if (kind == "mhmake") {
        gShadows[x(0)] = new Shadow(0, uint8_t(x(1)));
        out = shadow(x(0));
    } else if (kind == "mhfree") {
        delete gShadows[x(0)];
        gShadows[x(0)] = nullptr;
        out = lists();
    } else if (kind == "mhset") {
        Shadow& s = *gShadows[x(0)];
        const uint8_t v = uint8_t(x(2));
        switch (x(1)) {
        case 0x18: s.shape = v; break;
        case 0xA0: s.moved = v; break;
        case 0xA1: s.shown = v; break;
        case 0xA2: s.kind = int8_t(v); break;
        case 0xA3: s.seen = v; break;
        case 0xA4: s.wait = uint16_t(x(2)); break;
        case 0xA6: s.boxOld = v; break;
        case 0xA7: s.boxed = v; break;
        default: std::abort();
        }
    } else if (kind == "mhat") {
        Shadow& s = *gShadows[x(0)];
        floats(1, s.rotation, 9);
        floats(10, s.position, 3);
        floats(13, s.scale, 3);
    } else if (kind == "mhview") {
        H3dCullView& v = rs.views[0];
        floats(2, v.box, 6);
        floats(8, v.planes[0], 24);
        v.hasBox = uint8_t(x(0));
        v.planeCount = uint8_t(x(1));
    } else if (kind == "mhin") {
        float box[6];
        floats(0, box, 6);
        out = hx(boxInView(rs.views[0], box, box + 3));
    } else if (kind == "mhseen") {
        out = "";
        for (uint32_t k = 0; k < x(1); ++k)
            out += hx(gShadows[x(0)]->isSeen());
        out += ";" + shadow(x(0));
    } else if (kind == "mhone") {
        CursorCheck told(rs.gpuMemory[0]->cursor);
        gShadows[x(0)]->draw(rs.gpuMemory[0]->cursor, *shapes.coneF->uniforms[0], *shapes.shapes[x(1)]);
        out = shadow(x(0)) + ";" + mesh_draw_ops::written();
        told.finish(out);
        told.check.whose(out, [&](const albw_gfx::record::Piece& p) { return isShadow(p) && p.source.object == recorder().object(gShadows[x(0)]); });
    } else if (kind == "mhstate") {
        for (BchModel* const m : {shapes.coneF, shapes.coneB})
            m->unit->states[0].flags = uint16_t(x(0));
    } else if (kind == "mhuse") {
        shapes.ready = uint8_t(x(0));
        for (uint32_t k = 0; k < 4; ++k)
            shapes.draws[k]->m95 = uint8_t(x(1 + k));
    } else if (kind == "mhkind") {
        shapes.draws[x(0)]->second = uint8_t(x(1));
    } else if (kind == "mhoff") {
        shapes.lists[0].erase(&gShadows[x(0)]->node);
        shapes.lists[0].count = int32_t(x(1));
    } else if (kind == "mhnolist" || kind == "mhgeometry") {
        for (const BchModel* const m : {shapes.coneF, shapes.coneB}) {
            const BchTarget list = bchTarget(*m->h3d, {m->model.section, m->model.offset + 0x34}, 0);
            const BchTarget parameters = bchTarget(*list.file, list.ref, 0);
            const BchTarget shader = bchTarget(*parameters.file, {parameters.ref.section, parameters.ref.offset + 8}, 0);
            if (kind == "mhgeometry") {
                const uint16_t v = uint16_t(x(0));
                std::memcpy(const_cast<uint8_t*>(bchBytes(*shader.file, {shader.ref.section, shader.ref.offset + 0x22}, 2, 0)), &v, 2);
                continue;
            }
            auto& made = const_cast<H3dResource*>(shader.file)->shaders;
            made.erase(std::remove_if(made.begin(), made.end(), [&](const BchShaderSetUp& s) {
                return s.record.section == shader.ref.section && s.record.offset == shader.ref.offset;
            }), made.end());
        }
    } else if (kind == "mhshape") {
        shapes.shapes[x(0)] = words[1] == "-" ? nullptr : shapes.shapes[x(1)];
    } else if (kind == "mhpass") {
        out = hx(shapes.draws[x(0)]->drawnIn(int32_t(x(1))));
    } else if (kind == "mhdraw") {
        CursorCheck told(rs.gpuMemory[0]->cursor);
        const bool yes = shapes.draws[x(0)]->draw(x(1), rs.gpuMemory[0]->cursor);
        const uint16_t shader[2] = {rs.m18, rs.m1A};
        const uint8_t lights[4] = {rs.m2C, uint8_t(rs.m2D), uint8_t(rs.m2E), uint8_t(rs.m2E >> 8)};
        out = hx(yes) + ";" + hx(rs.m14) + "," + bytes(reinterpret_cast<const uint8_t*>(shader), 4) + "," + hx(rs.m28) + "," + bytes(lights, 4) + ";" +
              mesh_draw_ops::written();
        told.finish(out);
        told.check.whose(out, isShadow);
    } else {
        std::abort();
    }
    return true;
}

}  // namespace shadow_ops
}  // namespace objtest

#endif
