// Our side of startup_mesh_uniforms.py's ops: what a material gives the shader for itself.
#ifndef ALBW_TESTS_OBJECTS_MESH_UNIFORMS_OPS_H
#define ALBW_TESTS_OBJECTS_MESH_UNIFORMS_OPS_H

#include <algorithm>
#include <cstring>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "game/common/object_0070b800.h"
#include "mesh_draw_ops.h"

namespace objtest {
namespace mesh_uniforms_ops {

using namespace albw::display;
using mesh_draw_ops::bytes;
using mesh_draw_ops::hx;
using mesh_draw_ops::lights;

inline std::string raw(const void* p, size_t n) { return bytes(static_cast<const uint8_t*>(p), uint32_t(n)); }

inline std::string stateOf(const BchMaterialState& s) {
    const uint8_t zero[3] = {};
    return raw(&s.flags, 2) + raw(&s.formatC, 1) + raw(&s.m03, 1) + raw(s.texMtx, sizeof s.texMtx) + raw(s.texTran, sizeof s.texTran) +
           raw(&s.mE4, 1) + raw(zero, 3) + raw(s.coordinators, sizeof s.coordinators);
}

inline bool op(const std::string& line, std::string& out) {
    std::istringstream in(line);
    std::string kind;
    in >> kind;
    static const char* const kOps[] = {"mufill", "muword", "muunit", "muview", "mumtx", "murow", "mumat", "munames", "muguard", "mutex",
                                       "mugive", "murows", "mulight"};
    if (std::none_of(std::begin(kOps), std::end(kOps), [&](const char* k) { return kind == k; }))
        return false;
    std::vector<std::string> words;
    for (std::string w; in >> w;)
        words.push_back(w);
    const auto x = [&](size_t i) { return uint32_t(std::strtoul(words.at(i).c_str(), nullptr, 16)); };
    const auto many = [&](size_t from, void* to) {
        for (size_t i = from; i < words.size(); ++i) {
            const uint32_t w = x(i);
            std::memcpy(static_cast<uint8_t*>(to) + 4 * (i - from), &w, 4);
        }
    };
    const auto byteList = [&](size_t from, uint8_t* to) {
        for (size_t i = from; i < words.size(); ++i)
            to[i - from] = uint8_t(x(i));
    };
    const auto state = [&](uint32_t i) -> BchMaterialState& { return gInstance->states->states[i]; };
    const auto mesh = [&](uint32_t k) -> MeshDraw& { return *static_cast<MeshDraw*>(gInstance->meshes.ptrs[k]); };
    RenderSingleton* const rs = RenderSingleton::sInstance;
    out = "-";
    if (kind == "mufill") {
        BchMaterialState& s = state(x(0));
        uint32_t v = x(1), made[36];
        for (uint32_t& w : made)
            w = v = v * 1103515245u + 12345u;
        std::memcpy(s.texMtx, made, sizeof s.texMtx);
        std::memcpy(s.texTran, made + 32, sizeof s.texTran);
    } else if (kind == "muword") {
        BchMaterialState& s = state(x(0));
        const uint32_t at = x(1), v = x(2);
        if (at == 0x03)
            s.m03 = uint8_t(v);
        else if (at == 0xE4)
            s.mE4 = uint8_t(v);
        else if (at == 0x08)
            s.m08 = v;
        else if (at >= 0x24 && at < 0x50)
            s.m24[(at - 0x24) / 4] = v;
        else if (at == 0x50)
            s.m50 = v;
        else if (at >= 0x130 && at < 0x13C)
            s.borders[(at - 0x130) / 4] = v;
        else
            std::abort();
    } else if (kind == "muunit") {
        many(2, state(x(0)).coordinators[x(1)]);
    } else if (kind == "muview") {
        uint8_t* const at = lights().views + 0x6C * x(0);
        const uint16_t head = uint16_t(x(1));
        const uint32_t range[2] = {x(2), x(3)};
        std::memcpy(at, &head, 2);
        many(4, at + 4);
        std::memcpy(at + 0x64, range, 8);
    } else if (kind == "mumtx") {
        many(0, lights().mtx);
    } else if (kind == "murow") {
        byteList(2, lights().lights + 0x278 * x(0) + x(1));
    } else if (kind == "mumat") {
        const MeshDraw& d = mesh(x(0));
        const BchTarget p = bchTarget(*d.materialFile, d.material, 0);
        const uint32_t v = x(3);
        std::memcpy(const_cast<uint8_t*>(bchBytes(*p.file, {p.ref.section, p.ref.offset + x(1)}, x(2), 0)), &v, x(2));
    } else if (kind == "munames") {
        const MeshDraw& d = mesh(x(0));
        const BchTarget p = bchTarget(*d.materialFile, d.material, 0);
        const BchTarget record = bchTarget(*p.file, {p.ref.section, p.ref.offset + 8}, 0);
        auto& made = const_cast<H3dResource*>(record.file)->shaders;
        made.erase(std::remove_if(made.begin(), made.end(), [&](const BchShaderSetUp& s) {
            return s.record.section == record.ref.section && s.record.offset == record.ref.offset;
        }), made.end());
    } else if (kind == "muguard") {
        albw::gIdentity44Guard = x(0);
        gIdentityGuard = x(1);
        many(2, &albw::gIdentity44[5]);
    } else if (kind == "mutex") {
        BchMaterialState& s = state(x(0));
        const bool yes = makeTextureMatrices(s, rs->lights);
        uint32_t fifth;
        std::memcpy(&fifth, &albw::gIdentity44[5], 4);
        out = hx(yes) + ";" + stateOf(s) + ";" + hx(albw::gIdentity44Guard) + "," + hx(gIdentityGuard) + "," + hx(fifth);
    } else if (kind == "mugive") {
        const MeshDraw& d = mesh(x(0));
        uint16_t i;
        std::memcpy(&i, bchBytes(*d.meshFile, d.mesh, 2, 0), 2);
        BchMaterialState& s = state(i);
        CursorCheck told(rs->gpuMemory[0]->cursor);
        giveUniforms({*d.materialFile, d.material}, rs->gpuMemory[0]->cursor, s, rs->lights);
        out = stateOf(s) + ";" + (s.flags & 1 ? raw(lights().lights + 0x278 * s.m20, 0x238) : "") + ";" + mesh_draw_ops::written();
        bool real = true;   // a made-up byte can give a light a number that none has
        for (uint32_t k = 0; s.flags & 1 && k < 8; ++k)
            real = real && lights().lights[0x278 * s.m20 + 8 + 0x2C * k] < 8;
        if (real)
            told.finish(out);
    } else if (kind == "murows" || kind == "mulight") {
        uint32_t to[0xC0 / 4];
        std::memset(to, 0x5A, sizeof to);
        const uint32_t* end;
        ToldCheck told{true};
        if (kind == "murows") {
            float values[36] = {};
            many(2, values);
            end = rowCommands(to, uint8_t(x(0)), values, x(1));
        } else {
            uint8_t part[16];
            byteList(0, part);
            end = lightColorCommands(part, to);
        }
        out = hx(uint32_t(4 * (end - to))) + ";" + raw(to, kind == "murows" ? 0xC0 : 0x20);
        if (kind == "murows" ? x(1) && x(1) <= 8 && x(0) + x(1) <= 96 : x(0) < 8)   // rows and a light there are
            told.finish(to, end, out);
    }
    return true;
}

}  // namespace mesh_uniforms_ops
}  // namespace objtest

#endif
