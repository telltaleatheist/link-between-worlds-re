// Our side of startup_calc.py's ops: the render task's calc and the camera sets it brings up to date, each value set and
// read by its 3DS offset.
#ifndef ALBW_TESTS_OBJECTS_CALC_OPS_H
#define ALBW_TESTS_OBJECTS_CALC_OPS_H

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "game/app/engine_singleton.h"
#include "game/common/fader_set.h"
#include "game/common/object_0070a500.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/task.h"
#include "game/sead/task_scene.h"
#include "h_ops.h"

namespace objtest {
namespace calc_ops {

using albw::display::CameraSet;
using albw::display::DirectProjection;
using albw::display::Projection;
using albw::display::RenderSingleton;
using albw::display::StereoCameraSet;
using h_ops::hx;

inline CameraSet* setAt(uint32_t k) {
    RenderSingleton* const s = RenderSingleton::sInstance;
    return k < 3 ? s->stereoSets[k] : s->cameraSets[k - 3];
}

// The word at a set's 3DS offset.
inline void* wordAt(CameraSet& c, uint32_t off) {
    auto& s = static_cast<StereoCameraSet&>(c);
    const struct {
        uint32_t at, count;
        void* p;
    } parts[] = {{0x14, 12, c.lookAt.view}, {0xFC, 1, &c.perspective.nearZ}, {0x104, 1, &c.perspective.fovy}, {0x70, 16, c.perspective.base}, {0xB0, 16, c.perspective.finished},
                 {0x194, 12, c.direct.view}, {0x288, 16, c.directProjection.matrix}, {0x2C8, 1, &c.m2C8},
                 {0x7F8, 1, &s.m7F8}, {0x7FC, 1, &s.m7FC}, {0x804, 1, &s.m804}, {0x808, 1, &s.m808}};
    for (const auto& p : parts)
        if (off >= p.at && off < p.at + 4 * p.count)
            return static_cast<uint8_t*>(p.p) + (off - p.at);
    std::abort();
}

inline uint8_t* byteAt(CameraSet& c, uint32_t off) {
    switch (off) {
    case 0x6C: return &c.perspective.dirty;
    case 0x6D: return &c.perspective.m05;
    case 0xF0: return &c.perspective.posture;
    case 0x1F8: return &c.directProjection.dirty;
    case 0x1F9: return &c.directProjection.m05;
    case 0x27C: return &c.directProjection.posture;
    case 0x800: return &static_cast<StereoCameraSet&>(c).m800;
    }
    std::abort();
}

// A projection's flags and pivot, and each of its two matrices once made.
inline std::string projectionLine(const Projection& p) {
    std::string out = hx(p.dirty) + "," + hx(p.m05) + "," + hx(p.posture);
    if (!p.dirty)
        out += "|" + h_ops::floats(p.base, 16);
    if (!p.dirty && !p.m05)
        out += "|" + h_ops::floats(p.finished, 16);
    return out;
}

inline std::string directLine(const DirectProjection& p) {
    return projectionLine(p) + "|" + h_ops::floats(p.matrix, 16);
}

inline std::string setLine(uint32_t k) {
    const CameraSet& c = *setAt(k);
    const auto& p = c.perspective;
    const float fields[11] = {p.zScale, p.zOffset, p.nearZ, p.farZ, p.fovy, p.sinHalf, p.cosHalf, p.tanHalf, p.aspect,
                              p.offset[0], p.offset[1]};
    float eye[9];
    std::memcpy(eye, c.lookAt.eye, 12);
    std::memcpy(eye + 3, c.lookAt.target, 12);
    std::memcpy(eye + 6, c.lookAt.up, 12);
    std::string out = h_ops::floats(c.lookAt.view, 12) + "|" + h_ops::floats(eye, 9) + "|" + projectionLine(p) + "|" +
                      h_ops::floats(fields, 11) + "|" + h_ops::floats(c.inverseView, 12) + "|" +
                      h_ops::floats(c.inverseProjection, 16) + "|" + h_ops::floats(c.direct.view, 12) + "|" +
                      h_ops::floats(c.direct.matrix, 12) + "|" + directLine(c.directProjection) + "|" + hx(c.m2C8);
    if (k < 3) {
        const auto& s = static_cast<const StereoCameraSet&>(c);
        for (int i = 0; i < 2; ++i)
            out += "|" + directLine(s.projections[i]) + "|" + h_ops::floats(s.cameras[i].view, 12) + "|" +
                   h_ops::floats(s.cameras[i].matrix, 12);
        const float last[4] = {s.m7F8, s.m7FC, s.m804, s.m808};
        out += "|" + h_ops::floats(reinterpret_cast<const float*>(&s.stereo), 24) + "|" + h_ops::floats(last, 4) + "," +
               hx(s.m800);
    }
    return out;
}

inline std::string camerasLine() {
    const RenderSingleton& s = *RenderSingleton::sInstance;
    std::string out = hx(s.m2C18[5]) + "," + hx(s.views[0].planeCount) + "," + hx(s.views[1].planeCount);
    for (const auto& v : s.views)
        out += ";" + h_ops::floats(v.box, 6) + "|" + h_ops::floats(v.planes[0], 24);
    for (uint32_t k = 0; k < 6; ++k)
        out += ";" + setLine(k);
    return out;
}

class Entry : public albw::FaderSetEntry {
public:
    Entry(uint32_t index_, bool done_) : index(index_), done(done_) {}
    bool finished() override { return done; }
    uint32_t index;
    bool done;
};

template <class X>
bool op(const std::string& op, const std::vector<std::string>& words, X x, sead::TaskRender* task, std::string& answer) {
    static albw::PoolCounters counters;
    static uint32_t entries = 0;
    RenderSingleton* const s = RenderSingleton::sInstance;
    if (op == "rcw") {
        for (size_t i = 2; i < words.size(); ++i) {
            const uint32_t v = x(i);
            std::memcpy(wordAt(*setAt(x(0)), x(1) + 4 * uint32_t(i - 2)), &v, 4);
        }
        return true;
    }
    if (op == "rcb") {
        *byteAt(*setAt(x(0)), x(1)) = uint8_t(x(2));
        return true;
    }
    if (op == "rcs") {
        const uint32_t v[3] = {x(0), x(1), x(2)};
        std::memcpy(&s->m2C10, &v[0], 4);
        std::memcpy(&s->m2C14, &v[1], 4);
        std::memcpy(&s->m29F4, &v[2], 4);
        return true;
    }
    if (op == "rcf") {
        s->m2C18[7] = uint8_t(x(0));
        albw::EngineSingleton::sInstance->m22 = uint8_t(x(1));
        return true;
    }
    if (op == "rcdev") {
        float* const block = const_cast<float*>(albw::display::stereoCameraBlock());
        for (size_t i = 0; i < 8; ++i) {
            const uint32_t v = x(i);
            std::memcpy(block + i, &v, 4);
        }
        return true;
    }
    if (op == "rcup") {
        RenderSingleton::updateCameras(s, x(0) != 0);
        answer = camerasLine();
        return true;
    }
    if (op == "rcov") {
        auto* const t = static_cast<sead::Task*>(albw::FaderSet::sInstance->tasks[x(0)]);
        const uint32_t v = x(1);
        std::memcpy(&t->m1E4, &v, 4);
        t->m1E9 = uint8_t(x(2));
        return true;
    }
    if (op == "rcset") {   // what the enter (0x0014B768) stores first
        task->faderSet = albw::FaderSet::sInstance;
        return true;
    }
    if (op == "rcent" && words.empty()) {
        auto& list = albw::FaderSet::sInstance->list;
        list.count = 0x7FFFFFFF;   // a case may have set it to anything
        while (list.front() != list.end())
            list.popFront();
        list.count = 0;
        return true;
    }
    if (op == "rcent") {
        auto* const e = new Entry(entries++, x(3) != 0);
        e->m10 = uint16_t(x(0));
        e->m12 = uint16_t(x(1));
        e->m17 = uint8_t(x(2));
        albw::FaderSet::sInstance->list.pushBack(&e->node);
        return true;
    }
    if (op == "rcnt") {
        counters.most = int32_t(x(0));
        static struct Told final : albw::PoolCounters::Told {
            void added(albw::PoolCounters::Counter&) override {}
        } told;
        counters.held = x(1) ? &told : nullptr;
        for (size_t i = 0; i < 6; ++i) {
            counters.counters[i].running = uint8_t(x(2 + 2 * i));
            counters.counters[i].count = int32_t(x(3 + 2 * i));
        }
        albw::Object70A500::sInstance->pool40->counters = &counters;
        return true;
    }
    if (op == "rcnone") {   // what the calc reads through, taken away
        switch (x(0)) {
        case 0: task->faderSet = nullptr; break;
        case 1: albw::Object70A500::sInstance = nullptr; break;
        case 2: albw::Object70A500::sInstance->pool40 = nullptr; break;
        case 3: RenderSingleton::sInstance = nullptr; break;
        case 4: albw::EngineSingleton::sInstance = nullptr; break;
        case 5: albw::FaderSet::sInstance = nullptr; break;
        }
        return true;
    }
    if (op == "rcgo") {
        task->m214 = x(0);
        task->slot58();
        answer = hx(task->m210) + ";" + hx(s ? s->m2C18[5] : 0) + ";" + hx(uint32_t(albw::FaderSet::sInstance->list.count));
        auto& list = albw::FaderSet::sInstance->list;
        for (sead::ListNode* n = list.front(); n != list.end(); n = n->next)
            answer += "," + hx(static_cast<Entry*>(static_cast<sead::TListNode<albw::FaderSetEntry>*>(n)->data)->index);
        if (albw::Object70A500::sInstance->pool40->counters)
            for (const auto& c : counters.counters)
                answer += ";" + hx(c.running) + "," + hx(uint32_t(c.count));
        return true;
    }
    return false;
}

}  // namespace calc_ops
}  // namespace objtest

#endif
