// Our side of the operations of tests/objects/camera_tour.py.
#include "camera_tour_ops.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <sstream>
#include <vector>

#include "crt/arm_float.h"
#include "game/demo/demo.h"
#include "game/graphics/render_mgr.h"
#include "game/sdk/h3d_element.h"

namespace objtest {

namespace {

using albw::FileSelectCamera;
using namespace albw::display;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}

// Bytes a class sits in that the test makes no other way, all 0.
template <class T>
struct Cleared {
    alignas(T) unsigned char bytes[sizeof(T)];
    T* get() { return reinterpret_cast<T*>(bytes); }
};

Cleared<BchResource> gFile;
H3dResource gH3d;
std::vector<uint8_t> gContents;
uint8_t gHeader[0x44];
FileSelectCamera gCamera;
Cleared<albw::Demo> gDemo;

void setWord(FileSelectCamera& c, uint32_t at, uint32_t v) {
    float* const floats[0x26] = {nullptr, nullptr, nullptr, &c.look.fov, nullptr, nullptr, &c.look.distance, &c.look.stereo.depth,
                                 &c.look.stereo.strength, nullptr, &c.look.offset[0], &c.look.offset[1], &c.look.offset[2], nullptr,
                                 &c.ownTurn[0], &c.ownTurn[1], &c.ownTurn[2], &c.ownTurn[3], &c.ownPlace[0], &c.ownPlace[1], &c.ownPlace[2],
                                 &c.target[0], &c.target[1], &c.target[2], &c.up[0], &c.up[1], &c.up[2], &c.base[0], &c.base[1], &c.base[2],
                                 &c.lens[0], &c.lens[1], &c.lens[2], &c.lens[3], &c.m88, &c.m8C, &c.m90, nullptr};
    if (float* const to = floats[at / 4])
        std::memcpy(to, &v, 4);
    else if (at == 0)
        c.animation = v ? H3dAnimationRef{&gH3d, {kBchContents, v - 1}} : H3dAnimationRef();
    else if (at == 4)
        c.handle.id = int32_t(v);
    else if (at == 8)
        c.handle.frames = uint16_t(v >> 16);
    else if (at == 0x24)
        c.look.stereo.m08 = int32_t(v);
    else if (at == 0x94)
        c.m94 = uint8_t(v), c.m95 = uint8_t(v >> 8);
    else
        std::abort();
}

}  // namespace

std::array<uint32_t, 0x26> tourWords(const FileSelectCamera& c) {
    std::array<uint32_t, 0x26> w = {};
    const auto put = [&](uint32_t at, const float* v, uint32_t n) { std::memcpy(&w[at / 4], v, 4 * n); };
    w[0] = c.animation ? 1 + c.animation.record.offset : 0;
    w[1] = uint32_t(c.handle.id);
    w[2] = uint32_t(c.handle.frames) << 16;
    static_assert(sizeof(albw::PlacedLook) == 0x2C);
    std::memcpy(&w[3], &c.look, sizeof c.look);
    put(0x38, c.ownTurn, 4);
    put(0x48, c.ownPlace, 3);
    put(0x54, c.target, 3);
    put(0x60, c.up, 3);
    put(0x6C, c.base, 3);
    put(0x78, c.lens, 4);
    put(0x88, &c.m88, 1);
    put(0x8C, &c.m8C, 1);
    put(0x90, &c.m90, 1);
    w[0x25] = uint32_t(c.m94) | uint32_t(c.m95) << 8;
    return w;
}

std::string tourText(const FileSelectCamera& c) {
    std::string out;
    for (uint32_t v : tourWords(c))
        out += (out.empty() ? "" : ",") + hex(v);
    return out;
}

bool cameraTourOp(const std::string& text, std::string& answer) {
    static const char* const kOps[] = {"gcfile", "gccurve", "gcread", "gcnew", "gcword", "gctake", "gccalc", "gcstep", "gcleave", "gcletgo", "gcended", "gcagain", "gcdemo"};
    std::istringstream in(text);
    std::string op;
    in >> op;
    if (std::none_of(std::begin(kOps), std::end(kOps), [&](const char* o) { return op == o; }))
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto told = [&] { answer = tourText(gCamera); };
    answer = "-";
    if (op == "gcfile") {
        gH3d = H3dResource();
        gContents.clear();
        for (size_t i = 0; i + 1 < w[0].size(); i += 2)
            gContents.push_back(uint8_t(std::stoul(w[0].substr(i, 2), nullptr, 16)));
        std::memset(gHeader, 0, sizeof gHeader);
        for (int i = 0; i < 4; ++i)
            gHeader[0x20 + i] = uint8_t(gContents.size() >> 8 * i);
        gH3d.header = gHeader;
        gH3d.contents = gH3d.sections[kBchContents] = {gContents.data(), 0x20000000};
        for (size_t i = 1; i + 1 < w.size(); i += 2)
            gH3d.relocations.push_back({{kBchContents, x(i)}, {kBchContents, x(i + 1)}, 0});
        gFile.get()->h3d = &gH3d;
    } else if (op == "gccurve") {
        answer.clear();
        for (size_t i = 1; i < w.size(); ++i)
            answer += (i > 1 ? "," : "") + hex(albw_f32_bits(h3dCurveAt(gH3d, {kBchContents, x(0)}, albw_f32_from_bits(x(i)))));
    } else if (op == "gcread") {
        answer.clear();
        for (size_t i = 2; i < w.size(); ++i) {
            float out[9];
            for (uint32_t k = 0; k < 9; ++k)
                out[k] = float(k + 1);
            const BchRef element{kBchContents, x(1)};
            const float frame = albw_f32_from_bits(x(i));
            w[0] == "1" ? h3dReadOne(out, gH3d, element, frame) : w[0] == "3" ? h3dReadThree(out, gH3d, element, frame) : h3dReadNine(out, gH3d, element, frame);
            for (float v : out)
                answer += (answer.empty() ? "" : ",") + hex(albw_f32_bits(v));
        }
    } else if (op == "gcnew") {
        gCamera = FileSelectCamera();
        told();
    } else if (op == "gcword") {
        for (size_t i = 0; i + 1 < w.size(); i += 2)
            setWord(gCamera, x(i), x(i + 1));
    } else if (op == "gctake") {
        gCamera.take(x(0), w.size() > 1 ? nullptr : gFile.get());
        told();
    } else if (op == "gccalc") {
        gCamera.calc();
        told();
    } else if (op == "gcstep") {
        gCamera.step();
        told();
    } else if (op == "gcleave") {
        gCamera.leave();
        told();
    } else if (op == "gcletgo") {
        answer = gCamera.handle.letGo() ? "1" : "0";
    } else if (op == "gcended") {
        answer = gCamera.ended() ? "1" : "0";
    } else if (op == "gcagain") {
        gCamera.restart();
        told();
    } else {   // 'gcdemo'
        albw::Demo::sInstance = w[0] == "none" ? nullptr : gDemo.get();
        for (size_t i = 0; w[0] != "none" && i < 3; ++i)
            gDemo.get()->m23C8[i] = albw_f32_from_bits(x(i));
    }
    return true;
}

}  // namespace objtest
