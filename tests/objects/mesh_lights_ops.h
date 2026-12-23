// Our side of startup_mesh_lights.py's ops: a material's lights written for the GPU.
#ifndef ALBW_TESTS_OBJECTS_MESH_LIGHTS_OPS_H
#define ALBW_TESTS_OBJECTS_MESH_LIGHTS_OPS_H

#include <algorithm>
#include <cstring>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "game/common/object_0070bb18.h"
#include "game/graphics/bch_model.h"
#include "light_calc_ops.h"
#include "mesh_draw_ops.h"
#include "resload_ops.h"

namespace objtest {
namespace mesh_lights_ops {

using namespace albw::display;
using frame_draw_ops::bytes;
using frame_draw_ops::hx;

inline LightBuffers& lights() { return albw::Object70BB18::sInstance->buffers; }
inline uint8_t* row(uint32_t r) { return lights().lights + 0x278 * r; }
inline BchMaterialState& state(uint32_t i) { return gInstance->states->states[i]; }
inline BchRef past(BchRef r, uint32_t n) { return {r.section, r.offset + n}; }
inline MaterialPlace material(uint32_t i) {
    const BchModel& m = *gInstance->model;
    return {*m.h3d, h3dMaterialAt(*m.h3d, m.model, i, 0)};
}

// Whether row `r` is one the game can have: a made-up byte or word there gives a light no number, or more than its place in a GPU's word has room for.
inline bool isReal(uint32_t r) {
    const uint8_t* const light = row(r) + 4;
    const auto word = [](const uint8_t* at) {
        uint32_t v;
        std::memcpy(&v, at, 4);
        return v;
    };
    for (uint32_t i = 0; i < 8; ++i) {
        const uint8_t* const part = light + 4 + 0x2C * i;
        if (part[0] >= 8 || part[0x18] > 1 || word(part + 0x14) >> 16 || word(part + 0x1C) >> 20 || word(part + 0x20) >> 20 || word(part + 0x24) & 0xE000E000 ||
            word(part + 0x28) >> 13)
            return false;
    }
    return light[0x19C] < 8 && light[0x19E] < 8 && light[0x184] < 16 && light[0x185] < 4 && light[0x186] < 4 && light[0x187] < 4 && light[0x188] < 4;
}

// Where the states' lists start, and their words.
inline uint32_t* lists(uint32_t& words) {
    const BchStateSet& s = *gInstance->states;
    const BchMaterialState& last = s.states[s.count - 1];
    words = uint32_t(last.work[1] - s.states[0].work[0]) + last.words;
    return s.states[0].work[0];
}

inline std::vector<uint8_t> unhex(const std::string& s) {
    std::vector<uint8_t> out;
    for (size_t i = 0; i + 1 < s.size(); i += 2)
        out.push_back(uint8_t(std::stoul(s.substr(i, 2), nullptr, 16)));
    return out;
}

// The state's bytes at `off`: whole fields only.
inline void setState(BchMaterialState& s, uint32_t off, const std::vector<uint8_t>& v) {
    void* const at = off == 0      ? static_cast<void*>(&s.flags)
                     : off == 0xC  ? static_cast<void*>(&s.m0C)
                     : off == 0x10 ? static_cast<void*>(&s.m10)
                     : off == 0x1C ? static_cast<void*>(&s.m1C)
                     : off == 0x20 ? static_cast<void*>(&s.m20)
                     : off >= 0x24 && off < 0x50 ? static_cast<void*>(reinterpret_cast<uint8_t*>(s.m24) + (off - 0x24))
                                   : nullptr;
    if (!at)
        std::abort();
    std::memcpy(at, v.data(), v.size());
}

template <class T>
std::string raw(const T* p, size_t n) { return bytes(reinterpret_cast<const uint8_t*>(p), n * sizeof(T)); }

inline std::string stream(uint32_t from) {
    const albw::gpu::CommandCursor& c = RenderSingleton::sInstance->gpuMemory[0]->cursor;
    const uint32_t n = c.at - from;
    return n ? raw(albw::gpu::commandSpace(from, n / 4, 0), n / 4) : "";
}

// startup_mesh_lights.py's `plain`: what is written from `from` on, without what depends on where its calls stand.
inline std::string plain(uint32_t from) {
    const uint32_t n = (RenderSingleton::sInstance->gpuMemory[0]->cursor.at - from) / 4;
    const uint32_t* const words = albw::gpu::commandSpace(from, n, 0);
    std::vector<std::string> out;
    for (uint32_t i = 0; i < n;) {
        if (i + 6 <= n && words[i + 1] == 0x804F0238) {
            while (!out.empty() && out.back() == "0")
                out.pop_back();
            out.insert(out.end(), {"call", hx(words[i + 3]), hx(words[i]) + " "});   // the space: a call's last isn't a zero to drop
            i += 6;
        } else {
            out.push_back(hx(words[i++]));
        }
    }
    std::string text;
    for (const std::string& w : out)
        text += (text.empty() ? "" : ",") + w.substr(0, w.find(' '));
    return text;
}

inline std::string written(uint32_t i) {
    const albw::gpu::CommandCursor& c = RenderSingleton::sInstance->gpuMemory[0]->cursor;
    const BchMaterialState& s = state(i);
    const uint32_t kept[2] = {s.m0C, s.m10};
    uint32_t words = 0;
    const uint32_t* const at = lists(words);
    return hx(c.at) + "," + hx(c.start) + "," + hx(c.piece) + "," + hx(c.lengthSlot) + "," + hx(c.firstBytes) + ";" + stream(c.start) + ";" +
           raw(&s.flags, 1) + ";" + raw(kept, 2) + ";" + bytes(row(s.m20), 0x278) + ";" + raw(at, words);
}

inline bool op(const std::string& line, std::vector<std::string>&, std::string& out) {
    std::istringstream in(line);
    std::string kind;
    in >> kind;
    static const char* const kOps[] = {"mlfresh", "mlrow",  "mlbuf", "mlpar", "mlst",    "mlcut",  "mllight",
                                       "mlcolor",  "mlhead",  "mlall", "mlone", "mldepth", "mlgive", "mlkept", "mlspill"};
    if (std::none_of(std::begin(kOps), std::end(kOps), [&](const char* k) { return kind == k; }))
        return false;
    std::vector<std::string> words;
    for (std::string w; in >> w;)
        words.push_back(w);
    const auto x = [&](size_t i) { return uint32_t(std::strtoul(words.at(i).c_str(), nullptr, 16)); };
    const auto f = [&](size_t i) { return albw_f32_from_bits(x(i)); };
    out = "-";
    uint32_t text[256];
    if (kind == "mlfresh") {
        uint32_t n = 0;
        uint32_t* const at = lists(n);
        std::memset(at, 0xEE, 4 * n);
    } else if (kind == "mlrow") {
        const std::vector<uint8_t> v = unhex(words[2]);
        std::memcpy(row(x(0)) + x(1), v.data(), v.size());
    } else if (kind == "mlbuf") {
        LightBuffers& b = lights();
        if (x(0) == 0)
            b.lights = b.block = nullptr;
        else if (x(0) == 0x50)
            b.m50 = x(1);
        else
            (x(0) == 0x58 ? b.m58 : b.m5C) = f(1);
    } else if (kind == "mlpar") {
        const MaterialPlace m = material(x(0));
        const std::vector<uint8_t> v = unhex(words[2]);
        const BchTarget p = bchTarget(m.file, m.at, 0);
        std::memcpy(const_cast<uint8_t*>(bchBytes(*p.file, past(p.ref, x(1)), uint32_t(v.size()), 0)), v.data(), v.size());
    } else if (kind == "mlst") {
        setState(state(x(0)), x(1), unhex(words[2]));
    } else if (kind == "mlcut") {
        const MaterialPlace m = material(x(0));
        BchMaterialState& s = state(x(0));
        const char w = words[1][0];
        if (w == 'p') {
            const BchTarget p = bchTarget(m.file, m.at, 0);
            mesh_draw_ops::clearWord(*p.file, past(p.ref, 0xC8));
        } else if (w == 'w') {
            s.work[0] = s.work[1] = nullptr;
            s.workAt[0] = s.workAt[1] = 0;
        } else if (w == 'o' || w == 'P') {
            mesh_draw_ops::clearWord(m.file, past(m.at, w == 'o' ? 0x10 : 0));
        } else {
            s.textureWords[2 * (w - '0')] = s.textureWords[2 * (w - '0') + 1] = BchWordFrom{};
        }
    } else if (kind == "mllight") {
        const H3dResource& file = *lastBchFile();
        LightInstance l;
        l.copyFrom(file, bchTarget(file, bchEntryAt(file, 0x3C, x(2), 0), 0).ref, 0);
        const float place[3] = {f(4), f(5), f(6)};
        l.give(lights(), uint16_t(x(0)), x(1), place, light_ops::gViews[0], light_ops::gViews[1], x(3) != 0);
    } else if (kind == "mlcolor") {
        const BchMaterialState& s = state(x(0));
        colorLights(material(x(0)), lights(), s);
        out = bytes(row(s.m20), 0x278);
    } else if (kind == "mlhead" || kind == "mlall" || kind == "mlone" || kind == "mldepth") {
        ToldCheck told{true};
        const uint32_t* const end = kind == "mlhead"  ? lightingCommands(row(x(0)) + 4, text, x(1) != 0)
                                    : kind == "mlall" ? lightsCommands(row(x(0)) + 4, text)
                                    : kind == "mlone" ? lightCommands(row(x(0)) + 8 + 0x2C * x(1), text)
                                                      : depthOffsetCommands(lights(), text, f(0));
        out = raw(text, size_t(end - text));
        if (kind == "mldepth" || isReal(x(0)))
            told.finish(text, end, out);
    } else {
        albw::gpu::CommandCursor& cursor = RenderSingleton::sInstance->gpuMemory[0]->cursor;
        const uint32_t from = cursor.at;
        CursorCheck told(cursor);
        if (kind == "mlkept" || (kind == "mlspill" && x(1)))
            giveKeptLights(material(x(0)), cursor, state(x(0)), lights());
        else
            giveLights(material(x(0)), cursor, state(x(0)), lights());
        out = kind == "mlspill" ? raw(&state(x(0)).flags, 1) + ";" + plain(from) : written(x(0));
        if (!(state(x(0)).flags & 1) || isReal(state(x(0)).m20))
            told.finish(out);
    }
    return true;
}

}  // namespace mesh_lights_ops
}  // namespace objtest

#endif
