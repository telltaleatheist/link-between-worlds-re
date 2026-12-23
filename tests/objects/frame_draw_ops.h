// Our side of startup_frame_draw.py's ops: the frame's drawing, the framework's slot +0x68.
#ifndef ALBW_TESTS_OBJECTS_FRAME_DRAW_OPS_H
#define ALBW_TESTS_OBJECTS_FRAME_DRAW_OPS_H

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_arith.h"
#include "game/app/app_framework.h"
#include "game/app/engine_singleton.h"
#include "game/common/fader_set.h"
#include "game/common/fader_tasks.h"
#include "game/common/layout_holder.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070b800.h"
#include "game/demo/demo.h"
#include "game/engine/mtx_math.h"
#include "game/graphics/display.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/primitive_renderer.h"
#include "game/graphics/render_cameras.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/viewport.h"
#include "game/input/pause_menu.h"
#include "game/sead/heap.h"
#include "game/sead/method_tree.h"
#include "game/sead/task_scene.h"
#include "first_ops.h"
#include "play_screen_ops.h"
#include "told_ops.h"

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

struct Picture : sead::PrimitiveTexture {
    Picture(uint16_t w_, uint16_t h_, uint32_t a, uint8_t f, uint8_t l) : w(w_), h(h_), at(a), form(f), last(l) {}
    uint16_t width() const override { return w; }
    uint16_t height() const override { return h; }
    uint32_t address() const override { return at; }
    uint8_t format() const override { return form; }
    uint8_t lastLevel() const override { return last; }
    uint16_t w, h;
    uint32_t at;
    uint8_t form, last;
};

inline std::string floats(const float* p, size_t n) { return bytes(reinterpret_cast<const uint8_t*>(p), 4 * n); }

// The block, then what the renderer wrote past the cursor, its state and the display state's.
template <class Screens>
std::string drawn(const albw::AppFramework& fw, const Screens& screens, const Picture* pictures) {
    const albw::gpu::State& g = albw::gpu::State::instance();
    std::string out = answer(fw, screens);
    const sead::PrimitiveRenderer* const r = sead::PrimitiveRenderer::sInstance;
    if (r && r->impl) {
        const sead::PrimitiveRendererCTR& p = *r->impl;
        const uint32_t over = p.commands - g.cursor;
        out += ";" + (over && over < 0x4000 ? bytes(g.current->memory.data() + (g.cursor - g.current->base), over) : "-");
        std::string mesh = "-";
        for (uint32_t i = 0; i < 9; ++i)
            if (p.lastMesh == (i < 7 ? &p.meshes[i] : &p.moreMeshes[i - 7]))
                mesh = hx(i);
        out += ";" + hx(p.m324) + "," +
               (!p.texture ? "0" : p.texture == &pictures[0] ? "1" : p.texture == &pictures[1] ? "2" : "x") + "," + mesh + "," +
               hx(p.commands) + "," + hx(p.start) + "," + floats(p.view, 12) + floats(p.projection, 16) + "," +
               floats(r->modelMtx, 12);
        const uint8_t* const unit = reinterpret_cast<const uint8_t*>(&p.units[1].first.unit);   // but its padding
        out += "," + bytes(unit, 0xD) + bytes(unit + 0x10, 0xA);
    }
    const albw::display::DisplayState& d = *albw::display::DisplayState::sInstance;
    const uint32_t kept[10] = {d.mD4, d.mD8, d.mDC, d.mE0, d.mE8, d.mEC, d.mF0, d.mF4, d.mF8, d.mFC};
    return out + ";" + hx(d.block.m00) + "," + hx(d.block.m54) + "," + hx(d.block.m55) + "," +
           bytes(reinterpret_cast<const uint8_t*>(kept), sizeof kept);
}

// A recorded list's object, its two blocks and the current one.
template <class Screens>
std::string kept(const albw::display::GpuMemoryObject& g, const albw::AppFramework& fw, const Screens& screens) {
    using namespace albw;
    const gpu::CommandCursor& c = g.cursor;
    const uint32_t words[13] = {c.at, c.start, c.piece, c.lengthSlot, c.firstBytes, g.previous, g.blocks[0], g.blocks[1],
                                g.ends[0], g.ends[1], g.starts[0], g.starts[1], g.firstBytes};
    const uint8_t flags[4] = {g.next, g.built, g.recording, g.recorded};
    std::string out = bytes(reinterpret_cast<const uint8_t*>(words), sizeof words) + bytes(flags, 4);
    for (const uint32_t id : g.blocks) {
        const gpu::BlockNode* b = gpu::State::instance().blocks[id & 31];
        while (b->id != id)
            b = b->next;
        out += ";" + hx(b->recordCount) + "," + hx(b->used) + "," + hx(b->m14) + "," + bytes(b->memory.data(), 0x400) +
               bytes(b->memory.data() + b->size, 28 * 3);
    }
    return out + ";" + answer(fw, screens);
}

// One step of a list recorded once (startup_frame_draw.py's keep), then its object and blocks.
template <class Screens>
std::string keep(const std::vector<uint32_t>& v, const albw::AppFramework& fw, const Screens& screens) {
    using namespace albw;
    display::GpuMemoryObject& g = *display::RenderSingleton::sInstance->gpuMemory[v.at(0)];
    gpu::CommandCursor& c = g.cursor;
    const uint32_t n = v.size() > 2 ? v[2] : 0;
    switch (v.at(1)) {
    case 0: g.forget(); break;
    case 1: g.record(); break;
    case 2:
        for (uint32_t j = 0; j < n; ++j, c.at += 8) {
            uint32_t* const out = gpu::commandSpace(c.at, 2, 0);
            out[0] = 0x100 * n + j;
            out[1] = 0x000F0000 | j;
        }
        break;
    case 3: {
        const uint32_t words[6] = {n, 0x804F0238, 0, 0, 0, 1}, at = c.at;
        std::memcpy(gpu::commandSpace(at, 6, 0), words, sizeof words);
        const uint32_t first = c.firstBytes ? c.firstBytes : at + 0x18 - c.start, start = c.start;
        c.moveTo(at + 0x18);
        c.start = start;
        c.firstBytes = first;
        c.lengthSlot = at + 8;
        break;
    }
    case 4: g.end(); break;
    case 5: g.end(n); break;
    case 6: g.play(); break;
    case 7: c.at += n; break;
    default:
        gpu::advanceCursor(c.at - c.start);
        if (v[1] == 8)
            n ? gpu::endCallingList(n) : gpu::endList();
    }
    return kept(g, fw, screens);
}

// The check of the shapes drawn one op at a time, from "fdbegin" to "fdend".
inline std::unique_ptr<ToldCheck>& shapesTold() {
    static std::unique_ptr<ToldCheck> check;
    return check;
}

// A drawing of the interface's: the block, the renderer's and display state's, the eyes made for it and what its drawer
// is left with.
template <class Screens>
std::string uiDrawn(const albw::AppFramework& fw, const Screens& screens, const Picture* pictures) {
    std::string out = drawn(fw, screens, pictures);
    if (const albw::Object70B800* const ui = albw::Object70B800::sInstance)
        out += ";" + hx(ui->m184C) + "," + floats(&ui->stereo.left, 24) + floats(ui->eyes.view[0], 24) +
               floats(ui->eyes.projection[0], 32) + floats(ui->m169C[1][0], 32) + drawerState(*ui);
    return out;
}

// One of the interface's recorded lists: its object, then each block's records and all of what was last recorded in it.
inline std::string recordedList(const albw::display::GpuMemoryObject* g) {
    if (!g)
        return "-";
    const uint32_t words[13] = {g->cursor.at, g->cursor.start, g->cursor.piece, g->cursor.lengthSlot, g->cursor.firstBytes, g->previous,
                                g->blocks[0], g->blocks[1], g->ends[0], g->ends[1], g->starts[0], g->starts[1], g->firstBytes};
    const uint8_t flags[4] = {g->next, g->built, g->recording, g->recorded};
    std::string out = bytes(reinterpret_cast<const uint8_t*>(words), sizeof words) + bytes(flags, 4);
    for (int j = 0; j < 2; ++j) {
        const albw::gpu::BlockNode* b = albw::gpu::State::instance().blocks[g->blocks[j] & 31];
        while (b->id != g->blocks[j])
            b = b->next;
        out += ";" + hx(b->recordCount) + "," + hx(b->used) + "," + hx(b->m14) + "," +
               bytes(b->memory.data(), g->ends[j] ? g->ends[j] - g->starts[j] : 0) + "," +
               bytes(b->memory.data() + b->size, 28 * b->recordCount);
    }
    return out;
}

// The scene's interface and the pause menu; false for an op that is none of these.
template <class Screens>
bool sceneUi(const std::string& kind, const std::vector<uint32_t>& v, const albw::AppFramework& fw, const Screens& screens,
             const Picture* pictures, std::string& out) {
    using namespace albw;
    Object70B800* const ui = Object70B800::sInstance;
    PauseMenuHolder*& holder = PauseMenuHolder::sInstance;
    static const int target = 0;
    if (kind == "fdgone") {
        switch (v.at(0)) {
        case 0: case 1: ui->gpuMemory[v[0]] = nullptr; break;
        case 2: ui->capture = nullptr; break;
        case 3: ui->capture->capture = nullptr; break;
        case 4: display::RenderSingleton::sInstance = nullptr; break;
        case 5: display::RenderSingleton::sInstance->stereoSets[0] = nullptr; break;
        case 6: sead::TaskRender::sInstance = nullptr; break;
        case 7: ui->mE10.array.ptrs[0] = nullptr; break;
        case 8: holder = nullptr; break;
        case 9: holder->menu = nullptr; break;
        case 0xB: display::RenderSingleton::sInstance->drawnCamera = nullptr; break;
        default: EngineSingleton::sInstance = nullptr; break;
        }
        return true;
    }
    if (kind == "fdmset") {
        switch (v.at(0)) {
        case 0: holder->menu->m1F0 = uint8_t(v.at(1)); break;
        case 1: holder->menu->input.m28 = uint8_t(v.at(1)); break;
        case 2: holder->menu->input.current = nullptr; break;
        case 3: gDefaultView.m118 = v.at(1) ? &target : nullptr; break;
        default: gTarget00716698 = v.at(1) ? &target : nullptr; break;
        }
        return true;
    }
    if (kind == "fdeye") {
        display::StereoCameraSet& eyes = *display::RenderSingleton::sInstance->stereoSets[0];
        std::memcpy(&eyes.cameras[v.at(0)].view[3], &v.at(1), 4);
        std::memcpy(&eyes.projections[v[0]].matrix[3], &v.at(2), 4);
        eyes.projections[v[0]].dirty = 1;
        return true;
    }
    if (kind == "fdnodes") {
        sead::PtrArrayImpl& list = ui->mE10.array;
        static void* nodes[0x60];
        void* const node = list.ptrs[list.ptrNum - 1 - int32_t(v.at(1))];
        void* const last = list.ptrs[list.ptrNum - 1 - int32_t(v.at(2))];
        for (uint32_t i = 0; i < v[0]; ++i)
            nodes[i] = i + 1 == v[0] ? last : node;
        list.ptrs = nodes;
        list.ptrNum = int32_t(v[0]);
        return true;
    }
    if (kind == "fdscene")
        v.at(0) == 0 ? Object70B800::recordScene(ui) : v[0] == 1 ? Object70B800::playScene(ui, int(v.at(1))) : Object70B800::drawSceneBottom(ui);
    else if (kind == "fdmenu")
        v.at(0) ? PauseMenuHolder::drawRight(holder) : PauseMenuHolder::drawLeft(holder);
    else
        return false;
    out = uiDrawn(fw, screens, pictures) + ";" + hx(gDefaultView.m118 != nullptr) + ";" + floats(ui->m169C[0][0], 32) + ";" +
          recordedList(ui->gpuMemory[0]) + ";" + recordedList(ui->gpuMemory[1]);
    return true;
}

// What a fader's steps' node's pause listener is told: the flag, and the one before.
struct PauseTold : sead::PauseEventDelegate {
    void invoke(sead::MethodTreeNode* n, uint32_t flag_) override {
        flag = flag_;
        before = n->pauseFlag;
    }
    uint32_t flag = 0xFF, before = 0xFF;
};
inline PauseTold gPauseTold;

// The render task's viewport with `view`'s rectangle and posture, the only parts of it that are read.
inline const albw::display::RenderViewport* drawnOver(const albw::display::Viewport& view) {
    using albw::display::RenderViewport;
    alignas(RenderViewport) static uint8_t block[sizeof(RenderViewport)];
    auto& over = *reinterpret_cast<RenderViewport*>(block);
    static_cast<albw::display::Viewport&>(over) = view;
    return &over;
}

// The faders' covers and the captured picture; false for an op that is none of these.
template <class Screens>
bool covers(const std::string& kind, const std::vector<uint32_t>& v, const albw::display::Viewport& view, const albw::AppFramework& fw,
            const Screens& screens, const Picture* pictures, std::string& out) {
    using namespace albw;
    using sead::PrimitiveRenderer;
    const auto f = [&](size_t i) { return albw_f32_from_bits(v.at(i)); };
    if (kind == "fdtask" && v.at(0) == 0x1B8) {
        const display::RenderViewport* const over = drawnOver(view);
        sead::TaskRender::sInstance->m1B8 = v.at(1) ? over : nullptr;
        return true;
    }
    if (kind == "fdorigin") {
        const display::LookAtCamera c = display::LookAtCamera::atOrigin();
        out = floats(c.view, 12) + floats(c.eye, 3) + floats(c.target, 3) + floats(c.up, 3);
        return true;
    }
    if (kind == "fdcolor") {
        display::DisplayState::sInstance->setColorWrite(v.at(0) != 0, v.at(1) != 0, v.at(2) != 0, v.at(3) != 0);
        out = drawn(fw, screens, pictures) + ";" + hx(display::DisplayState::sInstance->block.m50);
        return true;
    }
    if (kind == "fdpic") {
        Object70B800::sInstance->capture->capture->images[v.at(0)][v.at(1)] = nullptr;
        return true;
    }
    if (kind == "fdlay") {
        Object70B800::sInstance->capture->capture->drawOver(v.at(0) != 0, f(1));
        out = drawn(fw, screens, pictures);
        return true;
    }
    if (kind == "fdtex") {
        static const sead::PrimitiveTextureBase plain;
        PrimitiveRenderer::Quad q;
        for (size_t i = 0; i < 13; ++i)
            (i < 3 ? q.position[i] : i < 5 ? q.size[i - 3] : i < 9 ? q.color0[i - 5] : q.color1[i - 9]) = f(i + 2);
        q.turned = uint8_t(v.at(1));
        const PrimitiveRenderer::PictureRect part = {{f(15), f(16)}, {f(17), f(18)}};
        PrimitiveRenderer::sInstance->drawTexturedQuad(v[0] ? pictures[v[0] - 1] : plain, q, part);
        out = drawn(fw, screens, pictures);
        return true;
    }
    if (kind != "fdfade" && kind != "fdleft")
        return false;
    auto* const task = static_cast<sead::Task*>(FaderSet::sInstance->tasks[v.at(0)]);
    auto* const mosaic = dynamic_cast<MosaicFader*>(task);
    auto* const holder = dynamic_cast<CaptureFader*>(task);
    auto* const loading = dynamic_cast<LoadingFader*>(task);
    auto* const wipe = dynamic_cast<TaskCircleWipeLayout*>(task);
    auto* const icon = dynamic_cast<LoadingFaderLayout*>(task);
    if (kind == "fdleft") {
        const Object00709DF8* const world = Object00709DF8::sInstance;
        out = "-";
        if (const UiNode* const n = wipe ? static_cast<const UiNode*>(wipe->layout) : icon ? icon->layout : nullptr)
            out = hx(uint8_t(n->state)) + "," + hx(uint8_t(n->next));
        if (wipe && wipe->layout)
            out += "," + floats(&wipe->layout->inFrames, 1) + floats(&wipe->layout->shownFrames, 1) + floats(&wipe->layout->outFrames, 1);
        if (loading)
            out = hx(uint8_t(loading->state.current)) + "," + hx(loading->state.count) + "," + hx(task->prepareNode.pauseFlag) + "," +
                  (world ? hx(world->m66) : "-") + "," + hx(gPauseTold.flag) + "," + hx(gPauseTold.before);
        return true;
    }
    ScreenCapture* const capture = mosaic ? mosaic->capture : holder ? holder->capture : nullptr;
    switch (v.at(1)) {
    case 0:
        if (mosaic) mosaic->capture = nullptr;
        if (holder) holder->capture = nullptr;
        if (wipe) wipe->layout = nullptr;
        if (icon) icon->layout = nullptr;
        break;
    case 0xC:
        for (size_t i = 0; i < 4; ++i)
            dynamic_cast<SimpleFader&>(*task).color[i] = f(i + 2);
        break;
    case 0xD:
        gPauseTold = PauseTold();
        task->prepareNode.pauseEventDelegate = &gPauseTold;
        break;
    case 0x1D4: task->m1D4 = int32_t(v.at(2)); break;
    case 0x214: loading->state.current = int8_t(v.at(2)); break;
    case 0x50: capture->state.current = int8_t(v.at(2)); break;
    case 0x80: {
        const ScreenCapture& from = *Object70B800::sInstance->capture->capture;
        std::memcpy(capture->images, from.images, sizeof from.images);
        capture->mode = from.mode;
        break;
    }
    case 0x90: mosaic->capture->m90 = uint8_t(v.at(2)); break;
    case 0x91: mosaic->capture->m91 = int8_t(v.at(2)); break;
    case 0x92: mosaic->capture->m92 = uint8_t(v.at(2)); break;
    default: mosaic->capture->m94 = uint8_t(v.at(2)); break;
    }
    return true;
}

// The top screen's draw and the interface's part of it; false for an op that is none of these.
template <class Screens>
bool top(const std::string& kind, const std::vector<uint32_t>& v, albw::AppFramework& fw, const Screens& screens,
         const Picture* pictures, std::string& out) {
    albw::Object70B800* const ui = albw::Object70B800::sInstance;
    sead::TaskRender* const task = sead::TaskRender::sInstance;
    const auto f = [&](size_t i) { return albw_f32_from_bits(v.at(i)); };
    const bool bottom = kind == "fdone" ? v.size() > 1 && v[1] : !v.empty() && v[0];   // of 'fdtop', 'fdone' and 'fdicon'
    if (kind == "fdclean") {
        clearDrawerRows(*ui);
    } else if (kind == "fdnohome") {
        ui->m1844 = nullptr;
    } else if (kind == "fdcam") {
        ui->m1438 = uint8_t(v.at(0));
    } else if (kind == "fdlist") {
        ui->m182C[v.size() > 1 ? v[1] : 1].words = v[0];
    } else if (kind == "fdtask") {
        switch (v.at(0)) {
        case 0x210: task->m210 = uint8_t(v.at(1)); break;
        case 0x214: task->m214 = v.at(1); break;
        case 0x211: task->m211 = uint8_t(v.at(1)); break;
        case 0x218: case 0x21C: case 0x220: task->m218[(v[0] - 0x218) / 4] = v.at(1); break;
        default: task->faderSet = v.at(1) ? albw::FaderSet::sInstance : nullptr; break;
        }
    } else if (kind == "fdask") {
        auto& c = task->captures[v.at(0)];
        switch (v.at(1)) {
        case 0xC: c.given = uint8_t(v.at(2)); break;
        case 0xD: c.screen = uint8_t(v.at(2)); break;
        case 0xE: c.two = uint8_t(v.at(2)); break;
        case 0x11: c = task->captures[v.at(2)]; break;
        case 0x12: task->m1D0 = int32_t(v.at(2)); break;
        case 0x8: c.width = uint16_t(v.at(2)); break;
        case 0xA: c.height = uint16_t(v.at(2)); break;
        default: c.taken = nullptr; break;
        }
    } else if (kind == "fddemo") {
        static albw::Demo demo;
        albw::Demo::sInstance = &demo;
        demo.m2414 = uint8_t(v.at(0));
        for (size_t i = 0; i < 4; ++i)
            demo.color2418[i] = f(i + 1);
    } else if (kind == "fdeyes") {
        albw::display::StereoParams p;
        albw::display::StereoMatrices eyes = {};
        float projection[16], view[12];
        for (size_t i = 0; i < 28; ++i)
            (i < 16 ? projection[i] : view[i - 16]) = f(i + 4);
        p.eyeDistance = f(3);
        const float got = p.makeEyesFor(f(0), f(1), projection, view, v.at(2) != 0, eyes);
        out = floats(&got, 1) + "," + floats(&p.left, 24) + "," + floats(eyes.view[0], 24) + "," + floats(eyes.projection[0], 32);
    } else if (kind == "fdtop") {
        bottom ? ui->drawBottom() : ui->drawTop();
        out = uiDrawn(fw, screens, pictures);
    } else if (kind == "fdone") {
        auto* const n = v.at(0) == 0xFF ? nullptr : static_cast<albw::UiNode4B9A10*>(ui->mE10.array.ptrs[v[0]]);
        bottom ? ui->drawBottomNode(n) : ui->drawNode(n);
        out = uiDrawn(fw, screens, pictures);
    } else if (kind == "fdicon") {
        bottom ? albw::Object70B800::drawHomeSign(ui) : albw::Object70B800::drawLoadIcon(ui);
        out = uiDrawn(fw, screens, pictures);
    } else if (kind == "fdslot") {
        const uint32_t which = v.empty() ? 0 : v[0];
        which == 1 ? task->slot68() : which == 2 ? task->slot60() : task->slot64();
        out = uiDrawn(fw, screens, pictures) + ";" + hx(uint32_t(task->m1CC)) + "," + hx(uint32_t(task->m1D0)) + "," + hx(task->m1B8 != nullptr);
        for (const auto& c : task->captures)
            out += "," + hx(sead::Heap::address3dsOf(c.images[0])) + "." + hx(sead::Heap::address3dsOf(c.images[1])) + "." +
                   hx(c.width) + "." + hx(c.height) + "." + hx(c.given) + hx(c.screen) + hx(c.two) + hx(c.taken ? *c.taken + 1u : 0u);
    } else if (kind == "fdends") {
        v.at(0) ? albw::gpu::appendRecord() : albw::gpu::endList();
        out = answer(fw, screens);
    } else if (kind == "fdopen34") {   // the block's packet to be closed, at the cursor, and what its record's size becomes
        albw::gpu::State& g = albw::gpu::State::instance();
        g.current->m34 = g.cursor;
        g.current->m30 = v.at(0);
        g.current->m3D = uint8_t(v.at(1));
        std::memset(g.current->memory.data() + (g.cursor - g.current->base), 0, 16);
        albw::gpu::advanceCursor(16);
    } else if (kind == "fdkeep") {
        out = keep(v, fw, screens);
    } else if (sceneUi(kind, v, fw, screens, pictures, out)) {
        return true;
    } else if (kind == "fdlines") {
        albw::gpu::appendLineCopy({v.at(0), int32_t(v.at(1)), int32_t(v.at(2)), v.at(3), int32_t(v.at(4)), int32_t(v.at(5)), v.at(6)});
        out = answer(fw, screens);
    } else {
        return false;
    }
    return true;
}

// The drawing's opening; false for an op that is none of these.
template <class Screens>
bool opening(const std::string& kind, const std::vector<uint32_t>& v, albw::AppFramework& fw, const Screens& screens,
             std::string& out) {
    using sead::PrimitiveRenderer;
    static albw::display::Viewport view(*fw.m11C);
    static const Picture pictures[2] = {{0x40, 0x20, 0x18001000, 3, 0}, {0x100, 0x80, 0x18012340, 0xC, 4}};
    PrimitiveRenderer*& r = PrimitiveRenderer::sInstance;
    albw::FaderSet*& faders = albw::FaderSet::sInstance;
    const auto f = [&](size_t i) { return albw_f32_from_bits(v.at(i)); };
    if (covers(kind, v, view, fw, screens, pictures, out) || top(kind, v, fw, screens, pictures, out))
        return true;
    if (kind == "fdsrt") {
        const float scale[3] = {f(0), f(1), f(2)}, turn[3] = {f(3), f(4), f(5)}, move[3] = {f(6), f(7), f(8)};
        float m[12];
        albw::mtx34_from_srt(m, scale, turn, move);
        out = floats(m, 12);
        return true;
    }
    if (kind == "fdui") {
        albw::Object70B800::sInstance = nullptr;
    } else if (kind == "fdnone") {
        switch (v.at(0)) {
        case 0: r = nullptr; break;
        case 1: r->impl = nullptr; break;
        case 2: albw::display::DisplayState::sInstance = nullptr; break;
        case 3: albw::display::clearTarget(); break;
        case 4: faders = nullptr; break;
        case 6: faders->list.count = 1; break;
        default: faders->tasks[14] = nullptr; break;
        }
    } else if (kind == "fdfresh") {
        albw::gpu::State& g = albw::gpu::State::instance();
        std::memset(g.current->memory.data() + (g.cursor - g.current->base), 0xCD, g.end - g.cursor);
    } else if (kind == "fdconst") {
        nn::gr::Vertex& m = (v.at(0) < 7 ? r->impl->meshes[v[0]] : r->impl->moreMeshes[v[0] - 7]).vertex;
        m.m000 = 0;
        m.consts[v.at(1)].set = 1;
        shapesTold().reset();   // the record looks a list up when the frame ends, and this one is made again after draws that had it as it was
    } else if (kind == "fdview") {
        view.min[0] = f(0);
        view.min[1] = f(1);
        view.max[0] = f(2);
        view.max[1] = f(3);
        view.posture = uint8_t(v.at(4));
    } else if (kind == "fdtint") {
        auto* const node = static_cast<sead::TListNode<albw::FaderSetEntry>*>(faders->list.back());
        for (size_t i = 0; i < 4; ++i)
            node->data->color[i] = f(i);
    } else {
        if (kind == "fdopen") {
            const albw::ScreenDraw arg = {uint8_t(v.at(0)), v.at(1) ? &view : nullptr};
            albw::FaderSet::draw(faders, arg);
        } else if (kind == "fdcovers") {
            albw::FaderSet::drawCovers(faders, v.at(1) ? &view : nullptr, v.at(0) != 0);
        } else if (kind == "fdbegin") {
            PrimitiveRenderer::begin(r);
        } else if (kind == "fdend") {
            PrimitiveRenderer::end(r);
        } else if (kind == "fdquad") {
            PrimitiveRenderer::Quad q;
            for (size_t i = 0; i < 13; ++i)
                (i < 3 ? q.position[i] : i < 5 ? q.size[i - 3] : i < 9 ? q.color0[i - 5] : q.color1[i - 9]) = f(i + 1);
            q.turned = uint8_t(v.at(0));
            r->drawQuad(q);
        } else if (kind == "fdkind") {
            r->impl->setKind(v.at(0), v.at(1) ? &pictures[v[1] - 1] : nullptr);
        } else if (kind == "fdmesh") {
            sead::PrimitiveMesh& m = v.at(0) < 7 ? r->impl->meshes[v[0]] : r->impl->moreMeshes[v[0] - 7];
            r->impl->drawMesh(m, m.index);
        } else {
            return false;
        }
        out = drawn(fw, screens, pictures);
    }
    return true;
}

inline void topScreen(albw::display::Viewport& v) {
    v.min[0] = v.min[1] = 0.0f;
    v.max[0] = 400.0f;
    v.max[1] = 240.0f;
    v.posture = 1;
}

// A frame of what `draw` draws on the top screen, `alone` the layout when it is nothing but one, given to who draws it (picture_ops.cpp).
template <class F>
void shown(albw::AppFramework& fw, const std::string& what, const float* cover, F draw, std::string& out, const nw::lyt::GameLayout* alone) {
    recorder().close();
    recorder().end_frame();
    fw.clearLayer(6);
    draw();
    fw.copyTop();
    recorder().close();
    const albw_gfx::record::Frame frame = recorder().end_frame();
    const auto* const copied = frame.events.empty() ? nullptr : std::get_if<albw_gfx::record::Copy>(&frame.events.back());
    if (!gPicture || !copied)
        out = gPicture ? "nothing copied to the screen" : "no renderer in this program";
    else
        gPicture(frame, alone, copied->to, what, cover, out);
}

// Plain shapes of every sort the covers are made of, over the middle of `view`: a ball of two colors, a quad of two, and one turned that shows a
// part of a picture of ours, all half through.
inline void someShapes(const albw::display::Viewport& view) {
    using sead::PrimitiveRenderer;
    static const uint32_t kAt = 0x27F00000;   // a physical address the game has nothing at
    static const std::vector<uint16_t> colors = [] {
        std::vector<uint16_t> c(8 * 8);   // 5, 6 and 5 bits of red, green and blue
        for (size_t i = 0; i < c.size(); ++i)
            c[i] = uint16_t(i * 0x9E37 + 0x1234);
        return c;
    }();
    albw_gfx::record::tell_changed(colors.data(), kAt, uint32_t(colors.size() * 2));
    sead::PrimitiveTextureDirect picture;
    picture.w = picture.h = 8;
    picture.physical = kAt;
    picture.m10 = uint8_t(albw_gfx::TexFormat::RGB565);
    PrimitiveRenderer* const r = PrimitiveRenderer::sInstance;
    albw::FaderSet::drawOver(&view);
    const float red[4] = {1.0f, 0.2f, 0.1f, 0.5f}, blue[4] = {0.1f, 0.3f, 1.0f, 0.9f}, green[4] = {0.3f, 1.0f, 0.4f, 0.75f};
    PrimitiveRenderer::begin(r);
    const float ball[12] = {60, 0, 0, -90, 0, 40, 0, 30, 0, 0, 0.4f, -0.5f};
    r->setModel(ball);
    r->drawBall(red, blue);
    const float still[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    r->setModel(still);
    PrimitiveRenderer::Quad q;
    q.position[0] = 80.0f;
    q.position[1] = 50.0f;
    q.position[2] = -0.5f;
    q.size[0] = 130.0f;
    q.size[1] = 70.0f;
    r->drawQuad(q.setColor(green, red));
    q.position[1] = -40.0f;
    q.setColor(blue, green).turned = 1;
    const PrimitiveRenderer::PictureRect part = {{0.125f, 0.25f}, {0.75f, 0.5f}};
    r->drawTexturedQuad(picture, q, part);
    PrimitiveRenderer::end(r);
}

// Where the GPU itself puts the pictures the interface's capture and the faders' take: nobody tells of their bytes.
inline std::vector<uint32_t> capturedPictures() {
    using namespace albw;
    std::vector<const ScreenCapture*> all;
    if (Object70B800::sInstance && Object70B800::sInstance->capture)
        all.push_back(Object70B800::sInstance->capture->capture);
    if (const FaderSet* const set = FaderSet::sInstance)
        for (sead::TaskBase* const t : set->tasks) {
            if (const auto* const mosaic = dynamic_cast<const MosaicFader*>(t))
                all.push_back(mosaic->capture);
            if (const auto* const holder = dynamic_cast<const CaptureFader*>(t))
                all.push_back(holder->capture);
        }
    std::vector<uint32_t> out;
    for (const ScreenCapture* const c : all)
        for (int i = 0; c && i < 4; ++i)
            if (const CaptureImage* const image = c->images[i / 2][i % 2])
                out.push_back(nn::gx::virtualToPhysical(sead::Heap::address3dsOf(image->data)));
    return out;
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
    if (kind == "fdput" || kind == "fdpicture" || kind == "fdscreen" || kind == "fdfaded" || kind == "fdshapes" || kind == "fdcaptured")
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
    if (kind == "fdpicture") {   // a frame of the last 'rzwin' alone on the top screen, given to who draws it (picture_ops.cpp)
        albw::MessageWindow& w = *first_ops::gWindow;
        albw::Object70B800* const ui = albw::Object70B800::sInstance;
        w.m18 = 3;
        w.m68 = 8;   // one of the top screen's
        const sead::PtrArrayImpl& nodes = ui->mE10.array;
        if (std::find(nodes.ptrs, nodes.ptrs + nodes.ptrNum, static_cast<albw::UiNode4B9A10*>(&w)) == nodes.ptrs + nodes.ptrNum)
            ui->addNode(&w);
        w.m1C->layout->calculateMtx(ui->matrices, true);
        if (!v.empty()) {   // its text boxes say what the numbers spell, one with more text than its own first
            std::vector<uint16_t> text(v.begin(), v.end());
            const uint16_t length = uint16_t(text.size());
            text.push_back(0);   // as a message's text has it
            sead::ScopedCurrentHeapSetter current(sead::HeapMgr::findContainHeap(sead::Heap::address3ds(&w)));
            std::vector<nw::lyt::Pane*> todo{w.m1C->layout->rootPane};
            while (!todo.empty()) {
                nw::lyt::Pane* const p = todo.back();
                todo.pop_back();
                for (nw::lyt::ListLink* l = p->children.next; l != &p->children; l = l->next)
                    todo.push_back(static_cast<nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner);
                if (auto* const box = dynamic_cast<nw::lyt::TextBox*>(p)) {
                    box->allocStringBuffer(length);
                    box->setString(text.data(), 0, length, text.data() + text.size());
                }
            }
        }
        ui->drawTop();   // the eyes a frame is seen with are those the one before made
        shown(fw, what, nullptr, [&] { ui->drawTop(); }, out, w.m1C->layout);
        return true;
    }
    if (kind == "fdscreen") {   // a frame of the play screen of 'rpl make' alone
        albw::PlayScreen& s = *play_screen_ops::gScreen;
        albw::Object70B800* const ui = albw::Object70B800::sInstance;
        s.m68 = 8;
        ui->addNode(&s);
        s.m1C->layout->calculateMtx(ui->matrices, true);
        ui->drawTop();   // as in 'fdpicture'
        shown(fw, what, nullptr, [&] { ui->drawTop(); }, out, s.m1C->layout);
        return true;
    }
    if (kind == "fdshapes") {   // the same again under someShapes()
        albw::display::Viewport over(*fw.m11C);
        topScreen(over);
        shown(fw, what, nullptr, [&] { albw::Object70B800::sInstance->drawTop(); someShapes(over); }, out, nullptr);
        return true;
    }
    if (kind == "fdfaded") {   // the same again under the set's cover v[0], as far closed as v[1] says; the color it comes to is v[2] on
        albw::FaderSet* const set = albw::FaderSet::sInstance;
        auto* const fader = static_cast<sead::Task*>(set->tasks[v.at(0)]);
        fader->m1E4 = f(1);
        fader->m1E9 = 1;
        albw::display::Viewport over(*fw.m11C);
        topScreen(over);
        const float cover[4] = {f(2), f(3), f(4), f(5)};
        shown(fw, what, cover, [&] { albw::FaderSet::draw(set, {0, &over}); }, out, nullptr);
        fader->m1E9 = 0;
        return true;
    }
    if (kind == "fdcaptured") {   // the same again, its picture taken in the mode v[0], and laid over black for the eye v[1], as strong as v[2]
        albw::ScreenCapture& capture = *albw::Object70B800::sInstance->capture->capture;
        sead::TaskRender& task = *sead::TaskRender::sInstance;
        albw::display::Viewport over(*fw.m11C);
        topScreen(over);
        task.m1D0 = 0;
        capture.make(0, uint8_t(v.at(0)), true);
        const float cover[4] = {0, 0, 0, 1 - f(2)};
        const albw::display::RenderViewport* const was = task.m1B8;
        shown(fw, what, cover, [&] {
            albw::Object70B800::sInstance->drawTop();
            task.takeCaptures(0, 0);
            task.takeCaptures(0, 1);
            fw.clearLayer(6);
            capture.state.changeState(2);
            task.m1B8 = drawnOver(over);
            albw::FaderSet::drawOver(&over);
            capture.drawOver(v[1] == 0, f(2));
        }, out, nullptr);
        task.m1B8 = was;
        return true;
    }
    // What the interface's drawings tell our renderer, compared with the commands they write.
    const bool checked = kind == "fdscene" || kind == "fdmenu" || kind == "fdtop" || kind == "fdone" || kind == "fdicon" || kind == "fdopen" || kind == "fdcovers" ||
                         kind == "fdlay";
    if (kind == "fdbegin" && !watch().kept)
        shapesTold() = std::make_unique<ToldCheck>();
    std::unique_ptr<ToldCheck> told = checked ? std::make_unique<ToldCheck>() : nullptr;
    const albw::gpu::State& g = albw::gpu::State::instance();
    const uint32_t from = g.cursor;
    if (opening(kind, v, fw, screens, out)) {
        if (told && g.current) {
            const uint8_t* const at = g.current->memory.data();
            told->finish(reinterpret_cast<const uint32_t*>(at + (from - g.current->base)), reinterpret_cast<const uint32_t*>(at + (g.cursor - g.current->base)), out);
            told->bytes(out, capturedPictures());
        }
        const sead::PrimitiveRendererCTR* const shapes = sead::PrimitiveRenderer::sInstance ? sead::PrimitiveRenderer::sInstance->impl : nullptr;
        if (shapesTold() && kind == "fdend" && g.current && shapes) {
            const uint8_t* const at = g.current->memory.data();
            shapesTold()->finish(reinterpret_cast<const uint32_t*>(at + (shapes->start - g.current->base)),
                               reinterpret_cast<const uint32_t*>(at + (shapes->commands - g.current->base)), out);
            shapesTold().reset();
        }
        return true;
    }
    if (kind == "fdblock") {
        albw::gpu::selectBlock(v.at(0) < 2 ? fw.blocks128[v[0]] : 0);
        return true;
    }
    // The clears and the pictures copied to the screens, compared with the records the GPU is given of them.
    const bool pictures = kind == "fdlayer" || kind == "fdclear" || kind == "fdout" || kind == "fdfill" || kind == "fdcopy";
    const albw::gpu::BlockNode* const block = g.current;
    const uint32_t records = block ? block->recordCount : 0;
    if (pictures) {
        recorder().close();
        recorder().end_frame();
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
        case 0x40: s.m40 = int32_t(v.at(2)); break;
        case 0x44: s.m44 = int32_t(v.at(2)); break;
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
    if (pictures && g.current == block && g.current && g.current->recordCount >= records)
        picturesTold(g.current->memory.data() + g.current->size + 28 * records, g.current->recordCount - records, recorder().end_frame(), out);
    return true;
}

}  // namespace frame_draw_ops
}  // namespace objtest

#endif
