// Our side of startup_mesh_draw.py's ops: the meshes drawn.
#ifndef ALBW_TESTS_OBJECTS_MESH_DRAW_OPS_H
#define ALBW_TESTS_OBJECTS_MESH_DRAW_OPS_H

#include <algorithm>
#include <cstring>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "cull_ops.h"
#include "frame_draw_ops.h"
#include "game/common/object_0070bb18.h"
#include "game/graphics/drawer_told.h"
#include "game/graphics/light_block.h"
#include "game/graphics/mesh_draw.h"

namespace objtest {
namespace mesh_draw_ops {

using namespace albw::display;
using frame_draw_ops::bytes;
using frame_draw_ops::hx;

inline ModelInstance* gOther = nullptr;
inline std::vector<std::string>* gNotes = nullptr;

std::string name(const DrawItem* p);

struct Thing : DrawItem {
    uint32_t i = 0;
    bool yes = false;
    bool draw(uint32_t kind, albw::gpu::CommandCursor& c) override {
        RenderSingleton& rs = *RenderSingleton::sInstance;
        const uint16_t kept[2] = {rs.m18, rs.m1A};
        gNotes->push_back("item:" + hx(i) + "," + hx(kind) + "," + hx(rs.m14) + "," + bytes(reinterpret_cast<const uint8_t*>(kept), 4) +
                          "," + name(rs.lastMesh));
        rs.m14 = 0x100 + i;
        rs.m18 = uint16_t(i);
        rs.m1A = uint16_t(0x10 + i);
        uint32_t* const out = albw::gpu::commandSpace(c.at, 2, 0);
        out[0] = 0x500 + i;
        out[1] = 0x000F0000 + i;
        c.at += 8;
        return yes;
    }
};
inline Thing gThings[0x40];
// What a test has made up that the game can't have, and what is told of it isn't compared: all of it, the vertices' layout, or where the corners are.
struct MadeUp { bool all = false, layout = false, corners = false; };
inline MadeUp gMadeUp;
struct MeshCheck : CursorCheck {
    explicit MeshCheck(const albw::gpu::CommandCursor& c, uint32_t marks_below = 0) : CursorCheck(c, marks_below) {
        check.inputs = !gMadeUp.layout;
        places = !gMadeUp.corners;
    }
    // `mesh` is the one drawn, or any of the instances' when null.
    void finish(std::string& answer, const MeshDraw* mesh = nullptr) {
        if (gMadeUp.all)
            return;
        CursorCheck::finish(answer);
        check.whose(answer, [&](const albw_gfx::record::Piece& p) {
            for (const ModelInstance* const inst : {gInstance, gOther}) {
                if (!inst || p.source.object != recorder().object(inst))
                    continue;
                for (const sead::PtrArrayImpl* const list : {&inst->meshes, &inst->meshes68})
                    for (int32_t k = 0; k < list->ptrNum; ++k)
                        if (const auto* const d = static_cast<const MeshDraw*>(list->ptrs[k]); d && uint32_t(d->index) == p.source.part && (!mesh || d == mesh))
                            return p.source.kind == albw_gfx::record::Source::Model && p.moving_first == d->uniformRecord->slots[2].first;
            }
            return false;
        });
    }
};

inline LightBuffers& lights() { return albw::Object70BB18::sInstance->buffers; }

inline std::string name(const DrawItem* p) {
    if (!p)
        return "-";
    for (uint32_t i = 0; i < 0x40; ++i)
        if (p == &gThings[i])
            return "i" + hx(i);
    for (const ModelInstance* inst : {gInstance, gOther})
        for (const uint32_t first : {0u, 0x80u}) {
            const sead::PtrArrayImpl* const list = !inst ? nullptr : first ? &inst->meshes68 : &inst->meshes;
            for (int32_t k = 0; list && k < list->ptrNum; ++k)
                if (list->ptrs[k] == p)
                    return (inst == gInstance ? "m" : "o") + hx(first + uint32_t(k));
        }
    return "?";
}

inline void fill(uint32_t w, const std::vector<uint32_t>& items) {
    RenderSingleton& rs = *RenderSingleton::sInstance;
    if (w < 2) {
        sead::PtrArrayImpl& a = w ? rs.poolC.array : rs.poolB.array;
        a.ptrNum = 0;
        for (const uint32_t i : items)
            a.ptrs[a.ptrNum++] = static_cast<DrawItem*>(&gThings[i]);
        return;
    }
    sead::ListImpl& list = rs.lists[w - 2];
    list.startEnd.prev = list.startEnd.next = &list.startEnd;
    list.count = 0;
    for (const uint32_t i : items)
        list.pushBack(&gThings[i].slots[w - 2]);
}

// Something attached to a mesh: its call noted, and one pair of words written.
struct Attached : MeshAttachment, sead::IDelegate1<MeshDrawing&> {
    uint32_t k = 0;
    bool leaves = false;
    void invoke(MeshDrawing& d) override {
        gNotes->push_back("attached:" + hx(k) + "," + hx(d.cursor->at - d.cursor->start) + "," +
                          hx(uint32_t(d.state - gInstance->states->states)));
        uint32_t* const out = albw::gpu::commandSpace(d.cursor->at, 2, 0);
        out[0] = 0x700 + k;
        out[1] = 0x000F0000 + k;
        d.cursor->at += 8;
        if (leaves)
            node.prev = node.next = nullptr;
    }
};
inline Attached gAttached[8];
inline FilterTask gFilter{0};
inline MeshTexture gTextures[4] = {MeshTexture{0}, MeshTexture{0}, MeshTexture{0}, MeshTexture{0}};

// The word at `at` of the file made 0, as if nothing had been relocated there.
inline void clearWord(const H3dResource& file, BchRef at) {
    auto& all = const_cast<H3dResource&>(file).relocations;
    auto& set = const_cast<H3dResource&>(file).textureLists;
    set.erase(std::remove_if(set.begin(), set.end(), [&](const BchTextureList& l) {
        return l.at.section == at.section && l.at.offset == at.offset;
    }), set.end());
    all.erase(std::remove_if(all.begin(), all.end(), [&](const BchRelocation& r) {
        return r.at.section == at.section && r.at.offset == at.offset;
    }), all.end());
    std::memset(const_cast<uint8_t*>(bchBytes(file, at, 4, 0)), 0, 4);
}

inline std::string written() {
    const RenderSingleton& rs = *RenderSingleton::sInstance;
    const albw::gpu::CommandCursor& c = rs.gpuMemory[0]->cursor;
    const uint32_t n = c.at - c.start;
    return name(rs.lastMesh) + ";" + hx(c.at) + "," + hx(c.start) + "," + hx(c.piece) + "," + hx(c.lengthSlot) + "," + hx(c.firstBytes) + ";" +
           (n ? bytes(reinterpret_cast<const uint8_t*>(albw::gpu::commandSpace(c.start, n / 4, 0)), n) : "");
}

inline bool op(const std::string& line, std::vector<std::string>& calls, std::string& out) {
    std::istringstream in(line);
    std::string kind;
    in >> kind;
    static const char* const kOps[] = {"mdthings", "mditem", "mdfill", "mdwalk", "mdlast", "mdother", "mdruns", "mdnolist", "mddraw", "mdshape",
                                       "mdview", "mdkeep", "mdstate", "mdblock", "mdplace", "mdlinks", "mdgeometry", "mdgone", "mdtables", "mdrow", "mdgive", "mdmark", "mdtable", "mdmarks", "mdsame", "mdtested",
                                       "mdsurface", "mdlists", "mdtexture", "mdcall", "mdfilter", "mdmadeup", "mdfog"};
    if (std::none_of(std::begin(kOps), std::end(kOps), [&](const char* k) { return kind == k; }))
        return false;
    std::vector<std::string> words;
    for (std::string w; in >> w;)
        words.push_back(w);
    const auto x = [&](size_t i) { return uint32_t(std::strtoul(words.at(i).c_str(), nullptr, 16)); };
    const auto mesh = [&](const ModelInstance* inst, uint32_t k) { return static_cast<MeshDraw*>(k < 0x80 ? inst->meshes.ptrs[k] : inst->meshes68.ptrs[k - 0x80]); };
    RenderSingleton* const rs = RenderSingleton::sInstance;
    gNotes = &calls;
    out = "-";
    if (kind == "mdthings") {   // the original's side only: ours are the class above
    } else if (kind == "mditem") {
        Thing& t = gThings[x(0)];
        t.i = x(0);
        t.keyHigh = x(1);
        t.keyLow = x(2);
        t.layer = uint8_t(x(3));
        t.yes = x(4) != 0;
    } else if (kind == "mdfill") {
        std::vector<uint32_t> items;
        for (size_t i = 1; i < words.size(); ++i)
            items.push_back(x(i));
        fill(x(0), items);
    } else if (kind == "mdlast") {
        const uint32_t k = uint32_t(std::strtoul(words[0].c_str() + 1, nullptr, 16));
        const char w = words[0][0];
        rs->lastMesh = w == '-' ? nullptr : w == 'i' ? static_cast<const DrawItem*>(&gThings[k]) : mesh(w == 'm' ? gInstance : gOther, k);
    } else if (kind == "mdother") {
        gOther = gInstance;
    } else if (kind == "mdmadeup") {
        gMadeUp.all = x(0) != 0;
    } else if (kind == "mdfog") {   // environment x(0)'s table as 0x00564B90 leaves it, its steps made of a number
        LightBuffers& b = lights();
        auto steps = std::make_shared<std::vector<albw_gfx::record::Step>>();
        uint32_t fog[0x210 / 4] = {0, 0x000F00E6}, v = x(1);
        for (uint32_t i = 0; i < 128; ++i) {
            v = v * 1103515245u + 12345u;
            const uint32_t w = v >> 8;   // 11 bits of the value, 13 of what comes to it on the way to the next
            fog[i ? 3 + i : 2] = w;
            steps->push_back({int16_t(w >> 13), int16_t(int32_t(w << 19) >> 19)});
        }
        fog[3] = 0x07FF00E8;
        std::memcpy(b.envs + 0x218 * x(0) + 8, fog, sizeof fog);
        b.fogs[x(0)] = steps;
    } else if (kind == "mdruns") {
        gMadeUp.corners = true;
        H3dRuns& r = cull_ops::slotAt(x(0), uint32_t(gInstance->shadowSlot)).culling.runs[x(1)];
        r.used = uint8_t(x(2));
        for (size_t i = 3; i < words.size(); ++i)
            r.runs[(i - 3) / 2][(i - 3) & 1] = x(i);
    } else if (kind == "mdnolist") {
        const MeshDraw& d = *mesh(gInstance, x(0));
        const auto past = [](BchRef r, uint32_t n) { return BchRef{r.section, r.offset + n}; };
        const auto fileOf = [](const BchTarget& t) { return const_cast<H3dResource*>(t.file); };
        if (words[1] == "s") {
            const BchTarget shader = bchTarget(*d.materialFile, past(bchTarget(*d.materialFile, d.material, 0).ref, 8), 0);
            auto& made = fileOf(shader)->shaders;
            made.erase(std::remove_if(made.begin(), made.end(), [&](const BchShaderSetUp& s) {
                return s.record.section == shader.ref.section && s.record.offset == shader.ref.offset;
            }), made.end());
        } else if (words[1] == "x") {
            const BchTarget texture = bchTarget(*d.materialFile, past(d.material, 4 + 4 * x(2)), 0);
            clearWord(*fileOf(texture), past(texture.ref, 8 * x(3)));
        } else if (words[1] == "p") {
            clearWord(*d.materialFile, past(bchTarget(*d.materialFile, d.material, 0).ref, 0xC8));
        } else if (words[1] == "t") {
            clearWord(*d.materialFile, past(d.material, 0x10));
        } else if (words[1] == "o" || words[1] == "c") {
            clearWord(*d.meshFile, past(d.mesh, words[1] == "o" ? 0x08 : 0x18));
            gMadeUp.layout |= words[1] == "o";
        } else {
            const BchTarget groups = bchTarget(*d.meshFile, past(d.mesh, 0x10), 0);
            clearWord(*groups.file, past(groups.ref, 0x34 * x(1) + 0x2C));
        }
    } else if (kind == "mdwalk") {
        MeshCheck told(rs->gpuMemory[0]->cursor, kMarks);
        albw::drawer_told::tellWhose(albw_gfx::record::Source::Model, rs, 0, 0, 3);   // as a mesh drawn before would leave it
        rs->drawMeshes(rs->gpuMemory[0]->cursor, int(x(0)));
        out = written();
        told.finish(out);
        if (!(RenderSingleton::sNoMeshes & 1) && !told.check.frame.events.empty() &&
            std::get<albw_gfx::record::Drawn>(told.check.frame.events.back()).state.whose.source.kind)
            out += ";told:the_draws_after_the_meshes_are_still_the_last_one's";
    } else if (kind == "mdmark") {
        MeshDraw& d = *mesh(gInstance, x(0));
        d.mA4 = uint16_t(x(1));
        d.mA6 = uint16_t(x(2));
    } else if (kind == "mddraw" || kind == "mdgive") {
        static albw::gpu::CommandCursor none;
        MeshDraw& d = *mesh(gInstance, x(0));
        albw::gpu::CommandCursor& cursor = rs ? rs->gpuMemory[0]->cursor : none;
        bool yes = false;
        MeshCheck told(cursor, kMarks);
        if (kind == "mddraw")
            yes = static_cast<DrawItem&>(d).draw(x(1), cursor);
        else
            giveMaterial(d, cursor, x(1) != 0);
        const uint16_t shader[2] = {rs->m18, rs->m1A};
        uint8_t kept[4] = {rs->m2C, rs->m2D};
        std::memcpy(kept + 2, &rs->m2E, 2);
        uint16_t state;
        std::memcpy(&state, bchBytes(*d.meshFile, d.mesh, 2, 0), 2);
        out = hx(yes) + ";" + hx(rs->m14) + "," + bytes(reinterpret_cast<const uint8_t*>(shader), 4) + "," + hx(rs->m28) + "," + bytes(kept, 4) +
              ";" + bytes(reinterpret_cast<const uint8_t*>(&gInstance->states->states[state].flags), 2) + ";" + written();
        told.finish(out, &d);
    } else if (kind == "mdview") {
        static float view[12];
        for (size_t i = 0; i < 12; ++i) {
            const uint32_t w = x(i);
            std::memcpy(view + i, &w, 4);
        }
        rs->layerView = view;
        rs->lights = &lights();
    } else if (kind == "mdkeep") {
        const uint32_t v = x(1);
        switch (x(0)) {
        case 0x14: rs->m14 = v; break;
        case 0x18: rs->m18 = uint16_t(v); break;
        case 0x1A: rs->m1A = uint16_t(v); break;
        case 0x28: rs->m28 = v; break;
        case 0x2C: rs->m2C = uint8_t(v); break;
        case 0x2D: rs->m2D = uint8_t(v); break;
        case 0x2E: rs->m2E = uint16_t(v); break;
        default: std::abort();
        }
    } else if (kind == "mdstate") {
        BchMaterialState& s = gInstance->states->states[x(0)];
        switch (x(1)) {
        case 0x08: s.m08 = x(2); break;
        case 0x22: s.m22 = uint16_t(x(2)); break;
        case 0xE4: s.mE4 = uint8_t(x(2)); break;
        default: s.textureWords[(x(1) - 0x13C) / 4] = {}; break;   // the list's address, taken away
        }
    } else if (kind == "mdblock") {
        LightBuffers& b = lights();
        uint8_t* const at = x(0) == 0 ? b.lights + 0x278 * x(1) : x(0) == 1 ? b.envs + 0x218 * x(1) : b.table;
        const uint32_t v = x(4);
        std::memcpy(at + x(2), &v, x(3));
    } else if (kind == "mdplace") {
        LightBuffers& b = lights();
        for (uint32_t k = 0; k < 2; ++k) {
            uint32_t places;
            std::memcpy(&places, b.table + 8 + 0x20 * k, 4);
            const uint16_t v[2] = {uint16_t(x(1)), uint16_t(x(2))};
            std::memcpy(LightBlock::of(b).host(places + 4 * x(0), 4, 0), v, 4);
            for (const uint32_t eye : {0x10u, 0x14u}) {
                uint32_t start;
                std::memcpy(&start, b.table + eye + 0x20 * k, 4);
                standIn(start + v[0]);
            }
        }
    } else if (kind == "mdlinks") {
        MeshLinks& links = *mesh(gInstance, x(0))->links;
        links.list.startEnd.prev = links.list.startEnd.next = &links.list.startEnd;
        links.list.count = 0;
        links.m10 = uint8_t(x(1));
        for (size_t i = 2; i < words.size(); ++i) {
            if (words[i] == "f") {
                links.list.pushBack(&gFilter.attachment.node);
                continue;
            }
            if (words[i][0] == 't') {
                links.list.pushBack(&gTextures[std::strtoul(words[i].c_str() + 1, nullptr, 16)].node);
                continue;
            }
            Attached& a = gAttached[x(i)];
            a.k = x(i);
            a.leaves = words[i].back() == 'u';
            a.onDraw = words[i].back() == 'n' ? nullptr : &a;
            links.list.pushBack(&a.node);
        }
    } else if (kind == "mdgeometry") {
        const MeshDraw& d = *mesh(gInstance, x(0));
        const BchTarget p = bchTarget(*d.materialFile, d.material, 0);
        const BchTarget shader = bchTarget(*p.file, {p.ref.section, p.ref.offset + 8}, 0);
        const uint16_t v = uint16_t(x(1));
        std::memcpy(const_cast<uint8_t*>(bchBytes(*shader.file, {shader.ref.section, shader.ref.offset + 0x22}, 2, 0)), &v, 2);
    } else if (kind == "mdtable") {
        const MeshDraw& d = *mesh(gInstance, x(0));
        const BchTarget p = bchTarget(*d.materialFile, d.material, 0);
        const BchTarget table = bchTarget(*p.file, {p.ref.section, p.ref.offset + 0x8C + 4 * x(1)}, 0);
        const_cast<uint8_t*>(bchBytes(*table.file, table.ref, 1, 0))[0] = uint8_t(x(2));
    } else if (kind == "mdsame") {
        const MeshDraw& d = *mesh(gInstance, x(0));
        const BchTarget p = bchTarget(*d.materialFile, d.material, 0);
        const auto place = [&](uint32_t i) { return BchRef{p.ref.section, p.ref.offset + 0x8C + 4 * i}; };
        const BchTarget table = bchTarget(*p.file, place(x(2)), 0);
        BchBinding b;
        b.at = place(x(1));
        b.file = table.file;
        b.to = table.ref;
        b.place = table.place;
        const_cast<H3dResource*>(p.file)->bindings.push_back(b);
    } else if (kind == "mdmarks") {
        gMarkFlags = x(0);
    } else if (kind == "mdtested") {
        static_cast<MeshDraw0*>(mesh(gInstance, x(0)))->mB1 = uint8_t(x(1));
    } else if (kind == "mdsurface") {
        rs->surface = x(0) ? gOther : nullptr;
        if (x(0) == 2)
            gOther->meshes.ptrNum = 0;
    } else if (kind == "mdlists") {
        uint32_t* const at = reinterpret_cast<uint32_t*>(lights().table);
        rs->depthList = {x(0) ? at : nullptr, x(0)};
        rs->maskList = {x(1) ? at + 0x80 / 4 : nullptr, x(1)};
        standIn(sead::Heap::address3dsOf(at));
        standIn(sead::Heap::address3dsOf(at + 0x80 / 4));
    } else if (kind == "mdtexture") {
        const MeshDraw& d = *mesh(gInstance, x(1));
        gTextures[x(0)].texture = {};
        if (words[2] != "-") {
            const BchTarget t = bchTarget(*d.materialFile, {d.material.section, d.material.offset + 4 + 4 * x(2)}, 0);
            gTextures[x(0)].texture = {t.file, t.ref};
        }
        gTextures[x(0)].unit = x(3);
    } else if (kind == "mdcall") {
        gTextures[x(0)].call = {x(1) ? &gTextures[x(0)] : nullptr, x(1) & 1 ? nullptr : &MeshTexture::drawn};
    } else if (kind == "mdfilter") {
        for (uint32_t k = 0; k < 6; ++k)
            gFilter.entries[k] = {x(1 + k), uint8_t(x(0) >> k & 1)};
    } else if (kind == "mdgone") {
        switch (x(0)) {
        case 0: albw::Object70BB18::sInstance = nullptr; break;
        case 1: rs->lights = nullptr; break;
        case 2: lights().table = nullptr; break;
        case 3: mesh(gInstance, x(1))->links = nullptr; break;
        case 4: rs->layerView = nullptr; break;
        default: std::abort();
        }
    } else if (kind == "mdtables") {
        const MeshDraw& d = *mesh(gInstance, x(0));
        MeshCheck told(rs->gpuMemory[0]->cursor);
        giveLightTables({*d.materialFile, d.material}, rs->gpuMemory[0]->cursor, lights().lights + 0x278 * x(1) + 4);
        out = written();
        if (const uint8_t* const light = lights().lights + 0x278 * x(1) + 4; light[0x19C] < 8 && light[0x19E] < 8)   // numbers there are
            told.finish(out);
    } else if (kind == "mdrow") {
        MeshCheck told(rs->gpuMemory[0]->cursor);
        giveLightRow(rs->gpuMemory[0]->cursor, gInstance->states->states[x(0)], lights());
        out = written();
        told.finish(out);
    } else if (kind == "mdshape") {
        static albw::gpu::CommandCursor none;
        MeshCheck told(rs ? rs->gpuMemory[0]->cursor : none);
        mesh(gInstance, x(0))->drawShape(rs ? rs->gpuMemory[0]->cursor : none);
        out = written();
        told.finish(out, mesh(gInstance, x(0)));
    } else {
        std::abort();
    }
    return true;
}

}  // namespace mesh_draw_ops
}  // namespace objtest

#endif
