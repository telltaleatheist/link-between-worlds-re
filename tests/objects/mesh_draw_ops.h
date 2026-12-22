// Our side of startup_mesh_draw.py's ops: the meshes drawn.
#ifndef ALBW_TESTS_OBJECTS_MESH_DRAW_OPS_H
#define ALBW_TESTS_OBJECTS_MESH_DRAW_OPS_H

#include <algorithm>
#include <cstring>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "cull_ops.h"
#include "frame_draw_ops.h"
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

inline std::string name(const DrawItem* p) {
    if (!p)
        return "-";
    for (uint32_t i = 0; i < 0x40; ++i)
        if (p == &gThings[i])
            return "i" + hx(i);
    for (const ModelInstance* inst : {gInstance, gOther})
        for (int32_t k = 0; inst && k < inst->meshes.ptrNum; ++k)
            if (inst->meshes.ptrs[k] == p)
                return (inst == gInstance ? "m" : "o") + hx(uint32_t(k));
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

// The word at `at` of the file made 0, as if nothing had been relocated there.
inline void clearWord(const H3dResource& file, BchRef at) {
    auto& all = const_cast<H3dResource&>(file).relocations;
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
    static const char* const kOps[] = {"mdthings", "mditem", "mdfill", "mdwalk", "mdlast", "mdother", "mdruns", "mdnolist", "mddraw", "mdshape"};
    if (std::none_of(std::begin(kOps), std::end(kOps), [&](const char* k) { return kind == k; }))
        return false;
    std::vector<std::string> words;
    for (std::string w; in >> w;)
        words.push_back(w);
    const auto x = [&](size_t i) { return uint32_t(std::strtoul(words.at(i).c_str(), nullptr, 16)); };
    const auto mesh = [&](const ModelInstance* inst, uint32_t k) { return static_cast<MeshDraw*>(inst->meshes.ptrs[k]); };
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
    } else if (kind == "mdruns") {
        H3dRuns& r = cull_ops::slotAt(x(0), uint32_t(gInstance->shadowSlot)).culling.runs[x(1)];
        r.used = uint8_t(x(2));
        for (size_t i = 3; i < words.size(); ++i)
            r.runs[(i - 3) / 2][(i - 3) & 1] = x(i);
    } else if (kind == "mdnolist") {
        const MeshDraw& d = *mesh(gInstance, x(0));
        const auto past = [](BchRef r, uint32_t n) { return BchRef{r.section, r.offset + n}; };
        if (words[1] == "o" || words[1] == "c") {
            clearWord(*d.meshFile, past(d.mesh, words[1] == "o" ? 0x08 : 0x18));
        } else {
            const BchTarget groups = bchTarget(*d.meshFile, past(d.mesh, 0x10), 0);
            clearWord(*groups.file, past(groups.ref, 0x34 * x(1) + 0x2C));
        }
    } else if (kind == "mdwalk") {
        rs->drawMeshes(rs->gpuMemory[0]->cursor, int(x(0)));
        out = written();
    } else if (kind == "mddraw") {
        const bool yes = static_cast<DrawItem*>(mesh(gInstance, x(0)))->draw(x(1), rs->gpuMemory[0]->cursor);
        out = hx(yes) + ";" + written();
    } else if (kind == "mdshape") {
        static albw::gpu::CommandCursor none;
        mesh(gInstance, x(0))->drawShape(rs ? rs->gpuMemory[0]->cursor : none);
        out = written();
    } else {
        std::abort();
    }
    return true;
}

}  // namespace mesh_draw_ops
}  // namespace objtest

#endif
