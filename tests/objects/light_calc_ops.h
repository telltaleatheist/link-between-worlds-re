// Our side of startup_light_calc.py's ops: the lights moving, fading and given their places in the GPU's buffers, and the
// change of area.
#ifndef ALBW_TESTS_OBJECTS_LIGHT_CALC_OPS_H
#define ALBW_TESTS_OBJECTS_LIGHT_CALC_OPS_H

#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "game/common/object_0070bb18.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/calc_parts.h"
#include "game/graphics/light_buffers.h"
#include "game/graphics/light_ctrl.h"
#include "h_ops.h"
#include "light_image.h"
#include "platform/ctr/le_bytes.h"

namespace objtest {
namespace light_ops {

using namespace albw::display;
using albw::LightColorSet;
using albw::Object70BB18Entry;
using h_ops::floats;
using h_ops::hx;

constexpr uint32_t kHeap = 0x20000000, kInstances = kHeap + 0x1F9000;
constexpr uint32_t kBlockSize = 0x16248;

inline std::string gLog;       // the calls with no port noted ('rcon'), shared with calc_draw_ops.h
inline bool gStandIn = false;

inline LightInstance gOwn[20];
inline LightList gLists[4];
inline float gPoints[2][8][3], gViews[2][12];
inline std::map<std::string, std::string> gSeen;
inline albw::StateLogLine gLines[4];   // a logger's two logs, two lines each
inline std::set<uint32_t> gEntries, gEnvs;
// Handlers of the tests for a light's states.
struct TestLight : LightCtrl {
    void leave(int32_t) { enterManual(); }
    void quiet(int32_t) {}
    void still() {}
};
inline void setRow(LightCtrl& l, uint32_t table, uint32_t s, uint32_t form) {
    using State = albw::StateMgr<LightCtrl>;
    static std::map<State::Func*, State::Func> own;
    if (table == 2) {
        l.state.exit[s] = form == 1 || form == 3 ? static_cast<State::ExitFunc>(&TestLight::leave)
                          : form == 2            ? static_cast<State::ExitFunc>(&TestLight::quiet)
                                                 : nullptr;
        return;
    }
    State::Func* const row = &(table ? l.state.execute : l.state.enter)[s];
    own.emplace(row, *row);
    switch (form) {
    case 1: *row = table ? &LightCtrl::executeManual : &LightCtrl::enterManual; break;
    case 2: *row = static_cast<State::Func>(&TestLight::still); break;
    case 3: *row = &LightCtrl::enterManual; break;
    case 5: *row = own[row]; break;
    default: *row = nullptr;
    }
}
inline void setLog(LightCtrl& l, uint32_t names, bool a, bool b, uint8_t toldA, uint8_t toldB) {
    static albw::StateTimeline log;
    static albw::StateLogA logA;
    static albw::StateLogB logB;
    logA.lines = gLines;
    logB.lines = gLines + 2;
    l.state.nameNum = names ? int32_t(names) : 5;
    l.state.timeline = names ? &log : nullptr;
    if (!names)
        return;
    for (albw::StateLogLine& line : gLines)
        line.frame = 0;
    log.m20 = a ? &logA : nullptr;
    log.m24 = b ? &logB : nullptr;
    log.m3B = toldA;
    log.m3C = toldB;
}
inline albw::Object70BB18& lights() { return *albw::Object70BB18::sInstance; }

// An entry's object: its step noted, or the stop it is in the port.
template <class Base>
struct Stepped : Base {
    uint32_t number = 0;
    void step() override {
        if (!gStandIn)
            Base::step();
        else
            gLog += ";E" + hx(number);
    }
};
inline Stepped<albw::Object006E62DC> gFirst[8];
inline Stepped<albw::Object006E757C> gSecond[8];

inline uint32_t own3ds(const LightInstance* l) { return kInstances + 0x70 * uint32_t(l - gOwn); }
inline uint32_t address(const LightInstance* l) {
    return !l ? 0 : l >= gOwn && l < gOwn + 20 ? own3ds(l) : light_image::a3(l);
}
inline uint32_t sourceAddress(const LightInstance::Source& s) {
    return s.instance ? address(s.instance) : light_image::sourceAddress(s);
}
inline LightInstance& fileLight(uint32_t i) { return *lights().lights[0]->lists[0]->at(int32_t(i)); }
inline LightInstance::Source source(uint32_t s) {
    LightInstance::Source out;
    if (s >= 0x80 && s != 0xFF)
        out.instance = &gOwn[s - 0x80];
    else if (s != 0xFF)
        out = fileLight(s).source;
    return out;
}

inline std::string list(std::initializer_list<uint32_t> v) {
    std::string out;
    for (uint32_t b : v)
        out += (out.empty() ? "" : ",") + hx(b);
    return out;
}
inline std::string instance(const LightInstance& l) {
    std::string out;
    for (uint32_t off = 0; off < 0x6C; off += 4)
        out += hx(l.word(off)) + ",";
    return out + hx(sourceAddress(l.source));
}
inline std::string hex2(uint8_t v) {
    char b[4];
    std::snprintf(b, sizeof b, "%02x", v);
    return b;
}

inline std::string changed() {
    std::string out = gLog;
    gLog.clear();
    const auto item = [&](const std::string& name, const std::string& text) {
        std::string& was = gSeen[name];
        if (was != text) {
            was = text;
            out += " " + name + "=" + text;
        }
    };
    albw::Object70BB18& g = lights();
    item("g", list({g.mFA4, g.mFA5, g.mFA6, g.mFA7, g.mFA8, g.mFA9, g.mFAA, g.mFAB, uint32_t(g.m90)}) + "," + hx(g.mF78) + "," +
                  floats(&g.mF88, 1));
    item("w", list({gLightEffectWords[0], gLightEffectWords[1]}));
    for (uint32_t k = 0; k < 2; ++k) {
        const LightCtrl* const l = g.lights[k];
        if (!l)
            continue;
        std::string effects;
        for (int8_t e : l->effects)
            effects += hex2(uint8_t(e));
        item("l" + hx(k), list({l->m08, uint8_t(l->state.current), uint8_t(l->state.previous), l->state.count}) + "," + effects + "," +
                              hx(l->m40) + "," + floats(l->m44, 3) + "," + hx(uint32_t(l->m50.ptrNum)) + "," + floats(&l->m6C, 1) + "," +
                              list({l->m70, l->m71, l->m72, l->m73}));
        for (uint32_t n = 0; n < 2; ++n) {
            const LightList* const items = l->lists[n];
            if (!items || (n == 0 && k != 0))
                continue;
            const std::string name = n ? "c" : "f";
            item(name + "l" + hx(k), list({uint32_t(items->items.ptrNum), items->flags}));
            for (int32_t i = 0; i < items->items.ptrNum; ++i)
                item(name + hx(k) + "." + hx(uint32_t(i)), instance(*items->at(i)));
        }
    }
    for (uint32_t j = 0; j < 20; ++j)
        item("o" + hx(j), instance(gOwn[j]));
    for (uint32_t j = 0; j < 4; ++j)
        item("k" + hx(j), hx(gLists[j].flags) + "," + hx(gLists[j].m51));
    for (uint32_t i = 0; i < 51; ++i) {
        const LightColorSet& s = g.colors284[i];
        item("s" + hx(i), list({s.m14, s.m15, s.m16, s.m17}) + "," + floats(&s.m08, 1) + "," + floats(&s.m0C, 1) + "," +
                              floats(&s.m10, 1) + "," + floats(s.colors[0], 4) + "," + floats(s.colors[1], 4));
    }
    for (uint32_t i : gEntries) {
        const Object70BB18Entry& e = g.slotsA4[i];
        item("e" + hx(i), list({e.count, e.frames}) + "," + floats(&e.share, 1) + "," + list({e.fading, e.m35}));
    }
    if (const AssetSingleton* const a = AssetSingleton::sInstance) {
        std::string on;
        for (int32_t i = 0; i < a->m7CB8; ++i)
            on += "," + hx(uint16_t(a->m7CC4[i]));
        item("a", list({uint32_t(a->m7CAC), uint32_t(a->m7CB4), uint32_t(a->m7CB8)}) + on);
        for (uint32_t i : gEnvs)
            item("v" + hx(i), hx(a->pool[int(i)].m584));
    }
    const albw::Object0070C8E0* const map = albw::Object0070C8E0::sInstance;
    if (map && map->stage)
        item("r", hex2(uint8_t(map->stage->rooms[0].m3FC)) + hex2(uint8_t(map->stage->rooms[3].m3FC)) +
                      hex2(uint8_t(map->stage->rooms[0x3F].m3FC)));
    item("log", list({uint32_t(gLines[0].frame), uint32_t(gLines[1].frame), uint32_t(gLines[2].frame), uint32_t(gLines[3].frame)}));
    for (uint32_t off = 0; off < kBlockSize; off += 4)
        item("b" + hx(off), hx(albw_ctr::le32(g.buffers.block + off)));
    return out;
}

template <class T>
void put(T& field, uint32_t v) {
    std::memcpy(&field, &v, sizeof field);
}

inline void poke(const std::string& name, uint32_t off, uint32_t n, uint32_t v) {
    const uint32_t i = name.size() > 1 ? uint32_t(std::stoul(name.substr(1), nullptr, 16)) : 0;
    const auto light = [&](LightInstance& l) {
        if (n == 1)
            l.setByte(off, uint8_t(v));
        else
            l.setWord(off, v);
    };
    switch (name[0]) {
    case 'c': return light(*lights().lights[i]->lists[1]->at(0));
    case 'f': return light(fileLight(i));
    case 'o': return light(gOwn[i]);
    case 'k': return put(off == 0x51 ? gLists[i].m51 : gLists[i].flags, v);
    case 'w': return put(gLightEffectWords[off / 4], v);
    case 'l': {
        LightCtrl& l = *lights().lights[i];
        switch (off) {
        case 0x08: return put(l.m08, v);
        case 0x0C: return put(l.state.count, v);
        case 0x10: return put(l.state.current, v);
        case 0x40: return put(l.m40, v);
        case 0x44: case 0x48: case 0x4C: return put(l.m44[(off - 0x44) / 4], v);
        case 0x50: return put(l.m50.ptrNum, v);
        case 0x6C: return put(l.m6C, v);
        case 0x70: return put(l.m70, v);
        case 0x71: return put(l.m71, v);
        case 0x72: return put(l.m72, v);
        case 0x73: return put(l.m73, v);
        }
        if (off >= 0x30 && off < 0x40)
            return put(l.effects[off - 0x30], v);
        break;
    }
    case 's': {
        LightColorSet& s = lights().colors284[i];
        switch (off) {
        case 0x08: return put(s.m08, v);
        case 0x0C: return put(s.m0C, v);
        case 0x10: return put(s.m10, v);
        case 0x14: return put(s.m14, v);
        case 0x15: return put(s.m15, v);
        case 0x16: return put(s.m16, v);
        case 0x17: return put(s.m17, v);
        }
        if (off >= 0x18)
            return put(s.colors[(off - 0x18) / 16][(off - 0x18) / 4 % 4], v);
        break;
    }
    case 'a': {
        AssetSingleton& a = *AssetSingleton::sInstance;
        switch (off) {
        case 0x1C: return put(a.poolCount, v);
        case 0x7CAC: return put(a.m7CAC, v);
        case 0x7CB0: return put(a.m7CB0, v);
        case 0x7CB8: return put(a.m7CB8, v);
        case 0x7CBC: return put(a.m7CBC, v);
        }
        if (off >= 0x7CC4)
            return put(a.m7CC4[(off - 0x7CC4) / 2], v);
        break;
    }
    }
    std::abort();
}

inline float number(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

inline void setMap(bool map, uint32_t live, uint32_t a, uint32_t b, bool stage, uint32_t room, uint32_t count) {
    static std::unique_ptr<albw::Object0070C8E0> gMap;
    static albw::Object0070B728 gLive;
    // Zeros read as a stage: only its room's number, the rooms' count and each room's +0x3FC are used, and a stage made
    // whole takes its rooms' tables from the heap, which is full here.
    alignas(albw::StageObject) static uint8_t zeros[sizeof(albw::StageObject)];
    albw::StageObject* const gStage = reinterpret_cast<albw::StageObject*>(zeros);
    gMap = std::make_unique<albw::Object0070C8E0>();
    if (stage) {
        gStage->room = int16_t(room);
        gStage->roomCount = int32_t(count);
        for (albw::StageRoom& r : gStage->rooms)
            r.m3FC = -1;
        gMap->stage = gStage;
    }
    gMap->m76A4[0] = a;
    gMap->m76A4[1] = b;
    for (uint32_t& f : gLive.flags)
        f = live;
    albw::Object0070B728::sInstance = &gLive;
    albw::Object0070C8E0::sInstance = map ? gMap.get() : nullptr;
}

template <class X>
bool op(const std::string& op, const std::vector<std::string>& words, X x, std::string& answer) {
    if (op.compare(0, 2, "rq") != 0)
        return false;
    albw::Object70BB18& g = lights();
    LightBuffers& b = g.buffers;
    const auto three = [&](size_t from, float out[3]) {
        for (size_t i = 0; i < 3; ++i)
            out[i] = number(x(from + i));
    };
    const float* const left = gViews[0];
    const float* const right = gViews[1];
    if (op == "rqfill") {
        gSeen.clear();
        gEntries.clear();
        gEnvs.clear();
        std::memset(b.block, 0x5A, kBlockSize);
        LightBufferParams p;
        p.views = 2;
        p.lights = 0x33;
        p.envs = 4;
        p.table = 1;
        b.setUp(b.block, p);
        for (LightInstance& l : gOwn) {
            for (uint32_t off = 0; off < 0x6C; off += 4)
                l.setWord(off, 0);
            l.source = LightInstance::Source{};
        }
        for (LightList& l : gLists)
            l.flags = l.m51 = 0;
        changed();
    } else if (op == "rqp") {
        poke(words[0], x(1), x(2), x(3));
    } else if (op == "rqview") {
        for (size_t i = 0; i < 24; ++i)
            gViews[i / 12][i % 12] = number(x(i));
    } else if (op == "rqinst") {
        LightInstance& l = gOwn[x(0)];
        if (x(1) == 0xFF)
            for (uint32_t off = 0; off < 0x6C; off += 4)
                l.setWord(off, 0);
        else
            l.copyFrom(fileLight(x(1)));
        l.source = source(x(2));
    } else if (op == "rqrow") {
        setRow(*g.lights[x(0)], x(1), x(2), x(3));
    } else if (op == "rqlog") {
        setLog(*g.lights[x(0)], x(1), x(2) != 0, x(3) != 0, uint8_t(x(4)), uint8_t(x(5)));
    } else if (op == "rqlut") {
        LightInstance& l = gOwn[x(0)];
        std::memcpy(l.bytes + 0x50, l.bytes + 0x4C, 4);
        l.from[0x50 / 4] = l.from[0x4C / 4];
    } else if (op == "rqlist") {
        LightList& l = gLists[x(0)];
        l.items.setBuffer(16, l.buffer);
        l.items.ptrNum = int32_t(words.size()) - 2;
        for (size_t i = 2; i < words.size(); ++i)
            l.buffer[i - 2] = x(i) == 0xFF ? nullptr : &gOwn[x(i)];
        l.flags = uint8_t(x(1));
    } else if (op == "rqset") {
        g.colors284[x(0)].m00 = x(1) == 0 ? nullptr : x(1) >= 0x10 ? &gLists[x(1) - 0x10] : g.lights[0]->lists[x(1) - 1];
    } else if (op == "rqent") {
        const uint32_t i = x(0);
        Object70BB18Entry& e = g.slotsA4[i];
        for (size_t k = 0; k < 6; ++k)
            e.sets[k] = x(1 + k) == 0xFF ? nullptr : &g.colors284[x(1 + k)];
        gFirst[i] = {};
        new (&gSecond[i]) Stepped<albw::Object006E757C>();
        for (albw::Object006E62DC* const o : {static_cast<albw::Object006E62DC*>(&gFirst[i]), static_cast<albw::Object006E62DC*>(&gSecond[i])})
            o->way[1] = 0.0f;   // the original's is cleared, not made
        gFirst[i].number = 2 * i;
        gSecond[i].number = 2 * i + 1;
        gSecond[i].level = int32_t(x(9));
        e.m24 = x(7) ? &gFirst[i] : nullptr;
        e.m20 = x(8) ? &gSecond[i] : nullptr;
        e.count = e.frames = 0;
        e.share = 0.0f;
        e.fading = e.m35 = 0;
        gEntries.insert(i);
    } else if (op == "rqef") {
        Object70BB18Entry& e = g.slotsA4[x(0)];
        e.count = x(1);
        e.frames = x(2);
        e.share = number(x(3));
        e.fading = uint8_t(x(4));
        e.m35 = uint8_t(x(5));
    } else if (op == "rqpts") {
        LightCtrl& l = *g.lights[x(0)];
        l.m50.ptrNum = int32_t(x(1));
        for (size_t i = 0; 2 + 3 * i < words.size(); ++i) {
            three(2 + 3 * i, gPoints[x(0)][i]);
            l.m5C[i] = gPoints[x(0)][i];
        }
    } else if (op == "rqmap") {
        setMap(x(0) != 0, x(1), x(2), x(3), x(4) != 0, x(5), x(6));
    } else if (op == "rqenv") {
        SwitchSceneEnv& e = AssetSingleton::sInstance->pool[int(x(0))];
        e.kind = int8_t(x(1));
        e.m574 = uint16_t(x(2));
        e.m576 = uint16_t(x(3));
        e.m578 = int8_t(x(4));
        e.m579 = uint8_t(x(5));
        e.m584 = uint8_t(x(6));
        e.count = int32_t(words.size()) - 7;
        for (size_t i = 7; i < words.size(); ++i)
            e.numbers[i - 7] = int16_t(x(i));
        gEnvs.insert(x(0));
    } else if (op == "rqgone") {
        switch (x(0)) {
        case 0: g.lights[0]->lists[0] = nullptr; break;
        case 1: g.lights[0]->lists[1] = nullptr; break;
        case 2: b.table = nullptr; break;
        case 3: AssetSingleton::sInstance = nullptr; break;
        case 4: g.lights[0]->lists[1]->items.ptrNum = 0; break;
        case 5: g.lights[0]->lists[0]->items.ptrNum = 0; break;
        case 6: g.lights[0]->m5C[1] = nullptr; break;
        }
    } else if (op == "rqc") {
        answer.clear();
        for (uint32_t i = 0; i < x(0); ++i) {
            albw::Object70BB18::calc(&g, left, right);
            answer += (i ? "|" : "") + changed();
        }
    } else if (op == "rqseen") {
        answer = changed();
    } else if (op == "rqrows") {
        albw::Object70BB18::giveLastRows(&g, left, right);
        answer = changed();
    } else if (op == "rqone") {
        albw::Object70BB18::giveLastRowsFor(&g, left);
        answer = changed();
    } else if (op == "rqends") {
        albw::Object70BB18::endLayers(&g);
        answer = changed();
    } else if (op == "rqlo") {
        float center[3];
        three(4, center);
        gLists[x(0)].giveFor(b, int32_t(x(1)), x(2), center, left, x(3) != 0);
        answer = changed();
    } else if (op == "rqstep") {
        g.lights[x(0)]->step();
        answer = changed();
    } else if (op == "rqgive") {
        const bool on = g.lights[x(0)]->give(b, uint16_t(x(1)), x(2), left, right);
        answer = hx(on) + changed();
    } else if (op == "rqhold") {
        float place[3];
        three(1, place);
        const LightInstance* const l = g.lights[x(0)]->hold(place);
        answer = hx(address(l)) + changed();
    } else if (op == "rqstart") {
        float place[3];
        three(2, place);
        g.lights[x(0)]->start(uint8_t(x(1)), place);
        answer = changed();
    } else if (op == "rqh") {
        (g.lights[x(0)]->*light_image::kLightHandlers[x(1)].f)();
        answer = changed();
    } else if (op == "rqent1") {
        g.slotsA4[x(0)].step();
        answer = changed();
    } else if (op == "rqlg") {
        float center[3];
        three(4, center);
        gLists[x(0)].give(b, int32_t(x(1)), x(2), center, left, right, x(3) != 0);
        answer = changed();
    } else if (op == "rqig") {
        float place[3];
        three(4, place);
        gOwn[x(0)].give(b, uint16_t(x(1)), x(2), place, left, right, x(3) != 0);
        answer = changed();
    } else if (op == "rqmove") {
        gOwn[x(0)].moveToward(source(x(1)), x(2) != 0, number(x(3)));
        answer = changed();
    } else if (op == "rqmix") {
        float a[4], c[4], out[4];
        for (size_t i = 0; i < 4; ++i) {
            a[i] = number(x(1 + i));
            c[i] = number(x(5 + i));
        }
        mixColors(out, a, c, number(x(0)));
        answer = floats(out, 4);
    } else if (op == "rqarea") {
        AssetSingleton::sInstance->changeArea(int32_t(x(0)));
        answer = changed();
    } else {
        return false;
    }
    return true;
}

}  // namespace light_ops
}  // namespace objtest

#endif
