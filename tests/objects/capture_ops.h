// Our side of startup_capture.py's ops: the faders that show the last picture of a screen on a model of their own.
#ifndef ALBW_TESTS_OBJECTS_CAPTURE_OPS_H
#define ALBW_TESTS_OBJECTS_CAPTURE_OPS_H

#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#include "render_ops.h"
#include "anim_ops.h"
#include "frame_draw_ops.h"
#include "game/common/fader_set.h"
#include "game/common/fader_tasks.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070b800.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/task_scene.h"

namespace objtest {
namespace capture_ops {

using frame_draw_ops::hx;

template <class T>
std::string raw(const T* p, size_t n) {
    return frame_draw_ops::bytes(reinterpret_cast<const uint8_t*>(p), n);
}

inline albw::display::ModelAnimator** second(albw::CaptureFader& t) {
    if (auto* const l = dynamic_cast<albw::LoadingFader*>(&t))
        return &l->materials;
    if (auto* const b = dynamic_cast<albw::LoadingFaderBattleOut*>(&t))
        return &b->materials;
    return nullptr;
}

inline std::string shown(albw::CaptureFader& t) {
    using namespace albw;
    std::string out = raw(&t.m1D4, 4) + raw(&t.m1D8, 4) + raw(&t.m1DC, 4) + raw(&t.m1E0, 4) + raw(&t.m1E4, 4) + "," + raw(&t.m1E8, 1) + raw(&t.m1E9, 1) + ";";
    if (const ScreenCapture* const c = t.capture) {
        out += hx(uint8_t(c->state.current)) + "," + hx(c->heap ? c->heap->objectAddress3ds : 0) + ":" + hx(c->heap ? c->heap->size : 0) + ",";
        for (const auto& eye : c->images)
            for (const CaptureImage* image : eye) {
                const uint32_t at = image ? area_ops::a3(image) : 0;
                out += raw(&at, 4);
            }
        const uint8_t mode = uint8_t(c->mode);
        out += raw(&mode, 1);
    } else {
        out += "-";
    }
    out += ";";
    if (const display::ModelInstance* const m = t.model)
        out += raw(m->scale, 12) + raw(m->matrix80, 0x30) + "," + raw(m->matrixB0, 0x30) + "," + hx(m->flags) + "," + anim_ops::model(*m);
    else
        out += "-";
    out += ";" + (t.animator ? area_ops::animator(*t.animator) : "-");
    if (display::ModelAnimator** const s = t.model ? second(t) : nullptr)
        out += ";" + (*s ? area_ops::animator(**s) : "-");
    out += ";";
    for (const auto& list : t.pictures) {
        const Words w = list[0] ? wordsAt(nn::gx::virtualToPhysical(list[0])) : Words();
        out += hx(list[0]) + ":" + (w.at ? raw(w.at, 4 * list[1]) : "") + ",";
    }
    if (auto* const l = dynamic_cast<LoadingFader*>(&t))
        out += hx(uint8_t(l->state.current)) + "," + hx(l->state.count) + "," + hx(l->prepareNode.pauseFlag);
    const Object00709DF8* const world = Object00709DF8::sInstance;
    const sead::TaskRender* const task = sead::TaskRender::sInstance;
    const display::RenderSingleton* const render = display::RenderSingleton::sInstance;
    return out + ";" + (world ? raw(&world->m65, 1) + raw(&world->m66, 1) : "-") + "," + (task ? raw(&task->m214, 4) + raw(task->m218, 12) : "-") + "," +
           (render ? hx(render->m2C18[6]) : "-");
}

// The commands of each eye's picture against what was told of them.
inline void picturesTold(const albw::CaptureFader& t, std::string& answer) {
    for (const auto& list : t.pictures) {
        if (!list[0])
            continue;
        const Words w = wordsAt(nn::gx::virtualToPhysical(list[0]));
        ToldCheck check;
        recorder().call(list[0]);
        check.finish(w.at, w.at + list[1], answer);
    }
}

template <class Screens>
bool op(const std::string& line, albw::AppFramework& fw, const Screens& screens, std::string& answer) {
    using namespace albw;
    if (line.compare(0, 2, "cf") != 0 || line.compare(0, 5, "cflag") == 0)   // that one is startup_cli.cpp's
        return false;
    std::istringstream in(line);
    std::vector<std::string> text;
    std::string kind;
    in >> kind;
    for (std::string w; in >> w;)
        text.push_back(w);
    const auto x = [&](size_t i) { return uint32_t(std::strtoul(text.at(i).c_str(), nullptr, 16)); };
    answer = "-";
    if (kind == "cfside") {
        CaptureFader::sSlitSide = int8_t(x(0));
        return true;
    }
    if (kind == "cfdraw") {
        BlockCheck told;
        const bool done = frame_draw_ops::opening("fdopen", {x(0), 1}, fw, screens, answer);
        told.finish(answer, frame_draw_ops::capturedPictures());
        return done;
    }
    if (kind == "cfto") {
        LoadingFader& l = dynamic_cast<LoadingFader&>(*FaderSet::sInstance->tasks[4]);
        l.state.changeState(int(x(0)));
        answer = shown(l);
        return true;
    }
    CaptureFader& t = dynamic_cast<CaptureFader&>(*FaderSet::sInstance->tasks[x(0)]);
    if (kind == "cfstep") {
        const int32_t step = int32_t(x(1));
        sead::ScopedCurrentHeapSetter current(text.size() > 2 ? renderHeap() : nullptr);
        t.onStep(step);
        answer = shown(t);
        if (step == 2)
            picturesTold(t, answer);
    } else if (kind == "cfcount") {
        for (uint32_t i = 0; i < (text.size() > 1 ? x(1) : 1); ++i)
            t.onCount();
        answer = shown(t);
    } else if (kind == "cfstart") {
        t.startStep(int32_t(x(1)));
        answer = shown(t);
    } else if (kind == "cfend") {
        t.frameEnded();
        answer = shown(t);
    } else if (kind == "cfplay") {
        display::AnimatorPlay& p = (x(1) ? *second(t) : t.animator)->plays0.ptr[0];
        const uint32_t v = x(3);
        switch (x(2)) {
        case 0x00: p.m00 = int32_t(v); break;
        case 0x08: p.m08 = albw_f32_from_bits(v); break;
        case 0x0C: p.m0C = albw_f32_from_bits(v); break;
        case 0x10: p.m10 = albw_f32_from_bits(v); break;
        case 0x14: p.m14 = albw_f32_from_bits(v); break;
        case 0x1C: p.m1C = uint8_t(v); break;
        case 0x26: p.m26 = uint8_t(v); break;
        default: std::abort();
        }
        answer = shown(t);
    } else if (kind == "cfput") {
        const std::string& what = text.at(1);
        if (what == "shot") t.capture->state.current = int8_t(x(2));
        else if (what == "keep") t.capture->m82 = uint8_t(x(2));
        else if (what == "fade") t.m1D4 = int32_t(x(2));
        else if (what == "amount") t.m1E4 = albw_f32_from_bits(x(2));
        else if (what == "part") t.m1E9 = uint8_t(x(2));
        else if (what == "machine") dynamic_cast<LoadingFader&>(t).state.current = int8_t(x(2));
        else {
            t.m1F0 = uint8_t(x(2));
            t.m1F1 = uint8_t(x(3));
            t.m1F2 = uint8_t(x(4));
        }
    } else {
        const std::string& what = text.at(1);
        if (what == "capture") t.capture = nullptr;
        else if (what == "heap") t.capture->heap = nullptr;
        else if (what == "model") t.model = nullptr;
        else if (what == "animator") t.animator = nullptr;
        else if (what == "second") *second(t) = nullptr;
        else if (what == "plays") t.animator->plays0.ptr = nullptr;
        else if (what == "meshes") t.model->meshes.ptrNum = 0;
        else if (what == "resource") t.model->model = nullptr;
        else if (what == "clip") t.animator->table[x(2)] = nullptr;
        else if (what == "world") Object00709DF8::sInstance = nullptr;
        else if (what == "task") sead::TaskRender::sInstance = nullptr;
        else if (what == "render") display::RenderSingleton::sInstance = nullptr;
        else Object70B800::sInstance = nullptr;
    }
    return true;
}

}  // namespace capture_ops
}  // namespace objtest

#endif
