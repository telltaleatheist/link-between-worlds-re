// Our side of startup_frame_end.py's ops: the end of the game's frame, the framework's slots +0x78 and +0x7C.
#ifndef ALBW_TESTS_OBJECTS_FRAME_END_OPS_H
#define ALBW_TESTS_OBJECTS_FRAME_END_OPS_H

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "frame_draw_ops.h"
#include "game/app/app_framework.h"
#include "game/app/engine_singleton.h"
#include "game/app/game_input.h"
#include "game/app/game_threads.h"
#include "game/app/save_data.h"
#include "game/app/streetpass.h"
#include "game/common/fader_set.h"
#include "game/common/layout_holder.h"
#include "game/common/object_0070b800.h"
#include "game/common/object_0070bb18.h"
#include "game/graphics/display.h"
#include "game/graphics/gpu_frame.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/holder_2c3034.h"
#include "game/sdk/ctr_host.h"
#include "game/sdk/gx.h"
#include "game/sead/task.h"
#include "game/sead/task_scene.h"

namespace objtest {
namespace frame_end_ops {

using frame_draw_ops::hx;
namespace gpu = albw::gpu;

inline std::vector<std::string>* gLog = nullptr;
inline uint32_t gConsole[4] = {};   // 'feask'
inline uint32_t gBusyWaits = 0;     // 'fewaits'
inline std::vector<uint32_t> gRefreshes;

// A refresh waited for: the screens the test says, both when it says nothing.
inline void countRefresh() {
    uint32_t which = 3;
    if (!gRefreshes.empty()) {
        which = gRefreshes.front();
        gRefreshes.erase(gRefreshes.begin());
    }
    for (int i = 0; i < 2; ++i)
        if (which >> i & 1)
            gpu::countVBlank(i);
}

inline void setConsole(albw::sdk::Host& host, std::vector<std::string>& calls) {
    gLog = &calls;
    host.homePressed = [] { return gConsole[0] != 0; };
    host.forgetHomePress = [] { gLog->push_back("home-"); };
    host.powerPressed = [] { return gConsole[1] != 0; };
    host.sleepAsked = [] {
        const bool asked = gConsole[2] != 0;
        gConsole[2] = gConsole[3];
        return asked;
    };
    host.answerSleep = [](bool yes) { gLog->push_back(yes ? "sleep1" : "sleep0"); };
}

// zlib's crc32
inline uint32_t checksum(const uint8_t* p, size_t n) {
    uint32_t c = 0xFFFFFFFF;
    for (size_t i = 0; i < n; ++i) {
        c ^= p[i];
        for (int k = 0; k < 8; ++k)
            c = c & 1 ? 0xEDB88320 ^ (c >> 1) : c >> 1;
    }
    return ~c;
}

inline gpu::BlockNode* block(const albw::AppFramework& fw, uint32_t i) {
    gpu::State& s = gpu::State::instance();
    if (i == 2)
        return s.current;
    gpu::BlockNode* n = s.blocks[fw.blocks128[i] & 31];
    while (n && n->id != fw.blocks128[i])
        n = n->next;
    return n;
}

inline std::string list(std::initializer_list<uint32_t> values) {
    std::string out;
    for (uint32_t v : values)
        out += (out.empty() ? "" : ",") + hx(v);
    return out;
}

inline std::string answer(const albw::AppFramework& fw) {
    const gpu::State& s = gpu::State::instance();
    const auto id = [](const auto* n) { return n ? n->id : 0; };
    std::string out = list({fw.m124, fw.m148, fw.m14C, fw.mA0, fw.m158, fw.m188, fw.m189, fw.m18A, fw.m18B});
    out += ";" + list({s.m11, s.m12, s.m18, id(s.listBlock), id(s.current), s.activeIndex, id(s.active[0]), id(s.active[1]),
                       id(s.active[2]), s.nextPicture[0], s.nextPicture[1], uint32_t(s.vblanks[0]), uint32_t(s.vblanks[1]),
                       s.cursor, s.end});
    for (uint32_t i = 0; i < 3; ++i) {
        const gpu::BlockNode* const b = block(fw, i);
        if (!b) {
            out += ";-";
            continue;
        }
        const bool has = b->base != 0;
        out += ";" + list({b->used, b->m10, b->m14, b->recordCount, b->m24, b->recordIndex, b->m30, b->m34,
                           checksum(has ? b->memory.data() + b->size - 28 : nullptr, has ? 28 * b->recordCapacity + 28 : 0)});
    }
    const albw::Object70B800* const ui = albw::Object70B800::sInstance;
    const albw::UiNode* const home = ui ? ui->m1844 : nullptr;
    out += home ? ";" + list({uint8_t(home->state), uint8_t(home->next)}) : ";-";
    out += ui && ui->capture ? ";" + list({ui->capture->m8C, ui->capture->m18}) : ";-";
    const sead::TaskRender* const r = sead::TaskRender::sInstance;
    out += r ? ";" + list({r->m214, r->m218[0], r->m218[1], r->m218[2]}) : ";-";
    const albw::Singleton00712588* const small = albw::Singleton00712588::sInstance;
    return out + (small ? ";" + list({small->m10, small->m34, uint32_t(small->event38.state)}) : ";-");
}

inline void fail(const std::string& what) {
    std::fprintf(stderr, "frame_end_ops: nothing called %s\n", what.c_str());
    std::exit(2);
}

struct Entry : albw::display::FollowingView {
    uint32_t i = 0;
    void clear(bool on) override { gLog->push_back("entry:" + hx(i) + "," + hx(on)); }
};

struct PlayedStreetPass : albw::StreetPassMgr {};

inline void put(albw::AppFramework& fw, const std::string& what, const std::vector<uint32_t>& v) {
    gpu::State& s = gpu::State::instance();
    albw::Singleton00712588* const small = albw::Singleton00712588::sInstance;
    albw::Object70B800* const ui = albw::Object70B800::sInstance;
    sead::TaskRender* const render = sead::TaskRender::sInstance;
    static PlayedStreetPass played;
    if (what == "frame") fw.m124 = v.at(0);
    else if (what == "blk") fw.m148 = v.at(0);
    else if (what == "first") fw.m14C = v.at(0);
    else if (what == "last") fw.mA0 = v.at(0);
    else if (what == "per") fw.createArg.m20 = v.at(0);
    else if (what == "late") fw.m188 = uint8_t(v.at(0));
    else if (what == "nobottom") fw.m189 = uint8_t(v.at(0));
    else if (what == "was") fw.m18A = uint8_t(v.at(0));
    else if (what == "may") fw.m18B = uint8_t(v.at(0));
    else if (what == "busy") s.m11 = uint8_t(v.at(0));
    else if (what == "sent") s.m12 = uint8_t(v.at(0));
    else if (what == "limit") s.timeoutTicks = uint64_t(v.at(1)) << 32 | v.at(0);
    else if (what == "mode") nn::gx::sDisplay.mode = v.at(0);
    else if (what == "top") nn::gx::sDisplay.topWidth = v.at(0);
    else if (what == "btm") nn::gx::sDisplay.m0C = v.at(0);
    else if (what == "px") s.pictureX[v.at(0)] = v.at(1);
    else if (what == "py") s.pictureY[v.at(0)] = v.at(1);
    else if (what == "reg") s.nextPicture[v.at(0)] = v.at(1);
    else if (what == "s10") small->m10 = v.at(0);
    else if (what == "s14") small->m14[v.at(0)] = uint8_t(v.at(1));
    else if (what == "s34") small->m34 = v.at(0);
    else if (what == "event") small->event38.state = int32_t(v.at(0));
    else if (what == "save") albw::EngineSingleton::sInstance->save->state = v.at(0);
    else if (what == "data") albw::SaveData::sInstance->m9C0 = v.at(0);
    else if (what == "keys") albw::GameInput::sInstance->m671 = uint8_t(v.at(0));
    else if (what == "home") {
        ui->m1844->state = int8_t(v.at(0));
        ui->m1844->next = int8_t(v.at(1));
    } else if (what == "covered") render->m210 = uint8_t(v.at(0));
    else if (what == "fader") static_cast<sead::Task*>(render->faderSet->tasks[v.at(0)])->m1E9 = uint8_t(v.at(1));
    else if (what == "cap") {
        ui->capture->capture->state.current = int8_t(v.at(0));
        ui->capture->m8C = uint8_t(v.at(1));
        ui->capture->m18 = v.at(2);
    } else if (what == "play") albw::StreetPassMgr::sPlay = v.at(0) ? &played : nullptr;
    else if (what != "running") fail(what);
}

inline void nullOut(albw::AppFramework& fw, const std::string& what, const std::vector<uint32_t>& v) {
    if (what == "small") albw::Singleton00712588::sInstance = nullptr;
    else if (what == "engine") albw::EngineSingleton::sInstance = nullptr;
    else if (what == "data") albw::SaveData::sInstance = nullptr;
    else if (what == "input") albw::GameInput::sInstance = nullptr;
    else if (what == "screens") albw::Object70B800::sInstance = nullptr;
    else if (what == "lights") albw::Object70BB18::sInstance = nullptr;
    else if (what == "render") sead::TaskRender::sInstance = nullptr;
    else if (what == "display") albw::display::DisplayState::sInstance = nullptr;
    else if (what == "holder") albw::display::Holder2C3034::sInstance = nullptr;
    else if (what == "thread") albw::EngineSingleton::sInstance->save = nullptr;
    else if (what == "home") albw::Object70B800::sInstance->m1844 = nullptr;
    else if (what == "capnode") albw::Object70B800::sInstance->capture = nullptr;
    else if (what == "capture") albw::Object70B800::sInstance->capture->capture = nullptr;
    else if (what == "set") sead::TaskRender::sInstance->faderSet = nullptr;
    else if (what == "fader") sead::TaskRender::sInstance->faderSet->tasks[v.at(0)] = nullptr;
    else if (what == "buf") (v.at(0) == 0 ? fw.buffers130 : v[0] == 1 ? fw.buffers15C : fw.buffers13C)[v.at(1)] = 0;
    else fail(what);
}

inline void setBlock(gpu::BlockNode& b, uint32_t off, uint32_t v) {
    switch (off) {
    case 0x04: b.base = v; break;
    case 0x0C: b.used = v; break;
    case 0x10: b.m10 = v; break;
    case 0x14: b.m14 = v; break;
    case 0x18: b.recordsAddress = v; break;
    case 0x20: b.recordCount = v; break;
    case 0x24: b.m24 = v; break;
    case 0x28: b.recordIndex = v; break;
    case 0x30: b.m30 = v; break;
    case 0x34: b.m34 = v; break;
    default: fail("block field");
    }
}

inline void setBuffer(gpu::BufferNode& b, uint32_t off, uint32_t v) {
    switch (off) {
    case 0x04: b.address = v; break;
    case 0x08: b.type = v; break;
    case 0x0C: b.count1 = v; break;
    case 0x10: b.count2 = v; break;
    case 0x14: b.memoryType = v; break;
    default: fail("buffer field");
    }
}

inline void op(const std::string& line, albw::AppFramework& fw, std::vector<std::string>& calls, std::string& out) {
    std::istringstream in(line);
    std::string kind, what;
    in >> kind;
    if (kind == "feput" || kind == "fenull")
        in >> what;
    std::vector<uint32_t> v;
    for (std::string w; in >> w;)
        v.push_back(uint32_t(std::strtoul(w.c_str(), nullptr, 16)));
    gpu::State& s = gpu::State::instance();
    if (kind == "feput") put(fw, what, v);
    else if (kind == "fenull") nullOut(fw, what, v);
    else if (kind == "febuf") {
        const uint32_t id = (v.at(0) == 0 ? fw.buffers130 : v[0] == 1 ? fw.buffers15C : fw.buffers13C)[v.at(1)];
        gpu::BufferNode* n = s.buffers[id & 31];
        while (n->id != id)
            n = n->next;
        setBuffer(*n, v.at(2), v.at(3));
    } else if (kind == "feblk") setBlock(*block(fw, v.at(0)), v.at(1), v.at(2));
    else if (kind == "felst") s.listBlock = v.at(0) < 2 ? block(fw, v[0]) : nullptr;
    else if (kind == "fesel") gpu::selectBlock(v.at(0));
    else if (kind == "fecb") s.timeoutCallback = [] { gLog->push_back("limit"); };
    else if (kind == "feent") {
        static std::vector<std::unique_ptr<Entry>> entries;
        for (uint32_t i = 0; i < v.at(0); ++i) {
            entries.push_back(std::make_unique<Entry>());
            entries.back()->i = i;
            albw::display::Holder2C3034::sInstance->list.pushBack(&entries.back()->node);
        }
    } else if (kind == "feview") {
        static albw::display::FollowingView view;
        albw::display::Holder2C3034::sInstance->list.pushBack(&view.node);
    } else if (kind == "feask") {
        for (int i = 0; i < 4; ++i)
            gConsole[i] = v.at(size_t(i));
    } else if (kind == "fewaits") {
        gBusyWaits = v.at(0);
        gRefreshes.assign(v.begin() + 1, v.end());
    } else if (kind == "feshow") fw.showFrame();
    else if (kind == "fewait") fw.waitForRefresh();
    else if (kind == "fevb") gpu::waitForVBlank(v.at(0));
    else if (kind == "felist") gpu::waitForList();
    else if (kind == "festop") gpu::stopList();
    else if (kind == "fereset") gpu::resetBlock();
    else if (kind == "fesign") albw::Object70B800::sInstance->showHomeSign();
    else if (kind == "fepic") gpu::showPictures(v.at(0));
    else if (kind == "feloop") {
        const auto kept = albw::AppFramework::sFrameSlot;
        albw::AppFramework::sFrameSlot = [](albw::AppFramework* f, uint32_t at) {
            if (at == 0x0032259C)
                return f->showFrame();
            if (at == 0x00322880)
                return f->waitForRefresh();
            gLog->push_back("D" + hx(gpu::State::instance().current->id));   // the drawing: a record put in the block
            gpu::appendRecord();
        };
        for (uint32_t i = 0; i < v.at(0); ++i)
            fw.frame();
        albw::AppFramework::sFrameSlot = kept;
    } else fail(kind);
    (void)calls;
    out = answer(fw);
}

}  // namespace frame_end_ops
}  // namespace objtest

#endif
