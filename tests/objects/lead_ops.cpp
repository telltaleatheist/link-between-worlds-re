// Our side of lead_read.py's operations, run from startup_cli.cpp.
#include "lead_ops.h"
#include "made_player.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <new>
#include <sstream>

#include "crt/arm_arith.h"
#include "game/actor/actor_profile.h"
#include "game/collision/shape.h"
#include "game/common/camera_tags.h"
#include "game/common/follow_view.h"
#include "game/common/play_camera.h"
#include "game/common/stage_lookups.h"
#include "game/common/stage_object.h"
#include "game/common/way_math.h"
#include "game/common/world_objects.h"
#include "game/graphics/render_singleton.h"
#include "renew.h"

namespace objtest {

namespace {

using albw::Actor006F64F4;
using albw::AreaCameraOffset;
using albw::FollowView;
using albw::Object00706E20;
using albw::PlayCamera;
using albw::TagCameraOffset;
using albw::display::RenderSingleton;
using albw::display::StereoCameraSet;
using Link = albw::Object0070FB60;

// An object whose constructor needs what the tests do not have: its bytes, cleared.
template <class T>
struct Cleared {
    alignas(T) unsigned char bytes[sizeof(T)];
    T* clear() {
        std::memset(bytes, 0, sizeof bytes);
        return reinterpret_cast<T*>(bytes);
    }
};

constexpr int kActors = 6;

Cleared<PlayCamera> gCamera;
Cleared<RenderSingleton> gSingleton;
Cleared<StereoCameraSet> gSet;
Cleared<Object00706E20> gWorld;
FollowView::Lead gLead;
FollowView::Zoom gZoom;
albw::CameraSubject gSubject;
Link gLink;
MadeMachine gPart14;
float gPlace[3];
albw::player::WallWay gUp;
uint32_t gLook;
float gFrom[3], gAt[3];
uint32_t gAlone;
albw::Actor* gTable[kActors];
albw::Actor* gMade[kActors];
albw::ActorProfile gProfiles[kActors];

float bitsFloat(uint32_t v) { return albw_f32_from_bits(v); }

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}

std::string joined(const float* v, int n) {
    std::string out;
    for (int i = 0; i < n; ++i)
        out += (i ? "," : "") + hex(albw_f32_bits(v[i]));
    return out;
}

std::string leadText() {
    const FollowView::Lead& l = gLead;
    std::string out = joined(l.now, 3) + "," + hex(albw_f32_bits(l.m0C));
    for (uint8_t b : {l.m10, l.m11, l.m12, l.m13, l.m14, l.m15, l.m16, l.m17})
        out += "," + hex(b);
    out += "," + hex(uint16_t(l.room)) + "," + hex(uint16_t(l.m1A));
    for (const float* v : {l.m1C, l.m28, l.m34, l.limit})
        out += "," + joined(v, 3);
    out += ",";
    for (const albw::Actor* a : gMade)
        out += a ? hex(a->m2D7) : "-";
    return out;
}

using Setter = std::function<void(uint32_t)>;

Setter into(float& to) { return [&to](uint32_t v) { to = bitsFloat(v); }; }
Setter into(uint32_t& to) { return [&to](uint32_t v) { to = v; }; }
Setter into(int32_t& to) { return [&to](uint32_t v) { to = int32_t(v); }; }
Setter into(uint16_t& to) { return [&to](uint32_t v) { to = uint16_t(v); }; }
Setter into(int16_t& to) { return [&to](uint32_t v) { to = int16_t(v); }; }
Setter into(uint8_t& to) { return [&to](uint32_t v) { to = uint8_t(v); }; }

PlayCamera& camera() { return *reinterpret_cast<PlayCamera*>(gCamera.bytes); }
Object00706E20& world() { return *reinterpret_cast<Object00706E20*>(gWorld.bytes); }

const std::map<std::string, Setter>& fields() {
    static const std::map<std::string, Setter> all = [] {
        FollowView::Lead& l = gLead;
        std::map<std::string, Setter> f = {
            {"ratio", into(l.m0C)}, {"m10", into(l.m10)}, {"m11", into(l.m11)}, {"m12", into(l.m12)}, {"m13", into(l.m13)},
            {"m14", into(l.m14)}, {"m15", into(l.m15)}, {"m16", into(l.m16)}, {"m17", into(l.m17)}, {"room", into(l.room)},
            {"m1a", into(l.m1A)}, {"kind", into(gSubject.m00)}, {"speed", into(gSubject.m08)}, {"way", into(gSubject.way)},
            {"still", into(gSubject.m1C)}, {"up", into(gUp.m04)}, {"look", into(gLook)},
            {"aim", [](uint32_t v) {   // with no action nobody reads it
                 if (gPart14->slot->index() != 0)
                     gPart14->action().m58 = v;
             }},
            {"alone", into(gAlone)}, {"z04", into(gZoom.m04)}, {"z08", into(gZoom.distance)}, {"z0c", into(gZoom.m0C)},
            {"z10", into(gZoom.fov)}, {"z14", into(gZoom.m14)}, {"z18", into(gZoom.m18)}, {"lx", into(gPlace[0])},
            {"ly", into(gPlace[1])}, {"lz", into(gPlace[2])}};
        const auto three = [&](const std::string& name, float* at) {
            for (int i = 0; i < 3; ++i)
                f.insert({name + std::to_string(i), into(at[i])});
        };
        three("now", l.now);
        three("tag", l.m1C);
        three("in", l.m28);
        three("area", l.m34);
        three("lim", l.limit);
        three("push", gSubject.m10);
        three("from", gFrom);
        three("at", gAt);
        for (int i = 0; i < 8; ++i)
            f.insert({"n" + std::to_string(i), into(camera().mC0[i])});
        return f;
    }();
    return all;
}

void fresh() {
    gLead = FollowView::Lead();
    std::memset(&gLead.now, 0, sizeof gLead.now);
    gZoom = FollowView::Zoom();
    gSubject = albw::CameraSubject();
    gSubject.place = gAt;
    gSubject.m20 = &gUp;
    gUp = albw::player::WallWay();
    renew(gLink);
    gLook = 0;
    gAlone = 0;
    for (int i = 0; i < 3; ++i)
        gFrom[i] = gAt[i] = 0.0f;
    gLink.m14 = &gPart14.renew();
    std::fill(gPlace, gPlace + 3, 0.0f);
    gLink.m1C = gPlace;
    gLink.m24 = &gLook;
    Link::sInstance = &gLink;
    PlayCamera::sInstance = gCamera.clear();
    Object00706E20* const w = gWorld.clear();
    Object00706E20::sInstance = w;
    w->slotCount = kActors;
    w->begin = w->end = gTable;
    for (int i = 0; i < kActors; ++i)
        gTable[i] = gMade[i] = nullptr;
}

void makeActor(const std::vector<std::string>& w) {
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const uint32_t i = x(0);
    float v[12];
    for (size_t k = 0; k < 12; ++k)
        v[k] = bitsFloat(x(7 + k));
    auto* const shape = new albw::BoxShape();   // none of these is ever let go of
    Actor006F64F4* made;
    if (w.at(1) == "tag") {
        auto* const a = new TagCameraOffset();
        a->m40C = uint8_t(x(5));
        std::memcpy(a->offset, v, 12);
        made = a;
    } else if (w[1] == "area") {
        auto* const a = new AreaCameraOffset();
        std::memcpy(a->offset, v, 12);
        std::memcpy(shape->boxMin, v + 6, 12);
        std::memcpy(shape->boxMax, v + 9, 12);
        a->shape = w.size() > 19 ? nullptr : shape;
        made = a;
    } else {
        made = new Actor006F64F4();
    }
    std::memcpy(made->m3D0, v + 3, 12);
    gProfiles[i].id = x(2);
    made->profile = &gProfiles[i];
    made->m2CC = x(3);
    made->m2D7 = uint8_t(x(4));
    made->record.arg3 = uint16_t(x(6));
    gTable[i] = gMade[i] = made;
    world().end = gTable + i + 1;
}

}  // namespace

bool leadOp(const std::string& text, std::string& answer, std::string&, std::vector<const sead::Heap*>&) {
    if (text.compare(0, 2, "ld") != 0)
        return false;
    std::istringstream in(text);
    std::string op;
    in >> op;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto f = [&](size_t i) { return bitsFloat(x(i)); };
    const auto put = [&] {
        for (size_t i = 0; i + 1 < w.size(); i += 2)
            fields().at(w[i])(x(i + 1));
    };
    answer = "-";
    albw::Object0070C8E0* const map = albw::Object0070C8E0::sInstance;
    if (op == "ldnew") {
        fresh();
    } else if (op == "ldput") {
        put();
    } else if (op == "ldno") {
        const std::map<std::string, std::function<void()>> parts = {
            {"link", [] { Link::sInstance = nullptr; }}, {"part14", [] { gLink.m14 = nullptr; }}, {"part48", [] { gPart14->slot->emplace<std::monostate>(); }},
            {"place", [] { gLink.m1C = nullptr; }}, {"look", [] { gLink.m24 = nullptr; }}, {"camera", [] { PlayCamera::sInstance = nullptr; }},
            {"actors", [] { Object00706E20::sInstance = nullptr; }}, {"table", [] { world().begin = world().end = nullptr; }}};
        parts.at(w.at(0))();
    } else if (op == "ldactor") {
        makeActor(w);
    } else if (op == "ldstep") {
        put();
        gLead.step(gSubject, gFrom, gAlone != 0);
        answer = leadText();
    } else if (op == "ldrun") {
        answer.clear();
        for (uint32_t i = 0; i < x(0); ++i) {
            gLead.step(gSubject, gFrom, gAlone != 0);
            answer += (i ? ";" : "") + leadText();
        }
    } else if (op == "ldsettle") {
        put();
        gLead.settle();
        answer = leadText();
    } else if (op == "ldzoom") {
        put();
        gZoom.step();
        const float v[] = {gZoom.m04, gZoom.distance, gZoom.m0C, gZoom.fov};
        answer = joined(v, 4) + "," + hex(uint32_t(gZoom.m14)) + "," + hex(uint32_t(gZoom.m18));
    } else if (op == "ldarea") {
        const float at[3] = {f(0), f(1), f(2)};
        float out[3] = {9.0f, 9.0f, 9.0f};
        const bool found = camera().areaOffset(out, at);
        answer = (found ? "1," : "0,") + joined(out, 3);
    } else if (op == "ldtag") {
        answer = hex(uint32_t(static_cast<TagCameraOffset*>(gMade[x(0)])->roomIndex()));
    } else if (op == "ldis") {
        albw::Actor* const a = gMade[x(0)];
        const bool is = w.at(1) == "tag"    ? dynamic_cast<TagCameraOffset*>(a) != nullptr
                        : w[1] == "area"    ? dynamic_cast<AreaCameraOffset*>(a) != nullptr
                        : w[1] == "between" ? dynamic_cast<Actor006F64F4*>(a) != nullptr
                                            : a != nullptr;
        answer = is ? "1" : "0";
    } else if (op == "ldrooms") {
        map->stage->roomCount = int32_t(x(0));
    } else if (op == "ldroom") {
        albw::StageRoom& r = map->stage->rooms[x(0)];
        for (size_t i = 0; i < 3; ++i) {
            r.boxMin[i] = f(1 + i);
            r.boxMax[i] = f(4 + i);
            r.middle[i] = f(7 + i);
        }
    } else if (op == "ldat") {
        const float at[3] = {f(0), f(1), f(2)};
        answer = hex(uint32_t(albw::roomAt(map, at)));
    } else if (op == "ldhere") {
        const float at[3] = {f(0), f(1), f(2)};
        const int32_t room = albw::roomAt(map, at);
        map->stage->room = int16_t(room);
        answer = hex(uint32_t(room)) + "," + hex(uint32_t(albw::Object0070C8E0::roomNumber(map)));
    } else if (op == "ldway") {
        float out[3] = {9.0f, 9.0f, 9.0f};
        albw::way_along(out, x(0), f(1));
        answer = joined(out, 3);
    } else if (op == "ldangle") {
        const float way[3] = {f(0), f(1), f(2)};
        answer = hex(albw::way_angle(way));
    } else if (op == "ldshort") {
        float v[3] = {f(0), f(1), f(2)};
        const bool was = albw::shorten(v, f(3));
        answer = (was ? "1," : "0,") + joined(v, 3);
    } else if (op == "ldaim") {
        answer = hex(gLink.aimAngle());
    } else if (op == "ldview") {
        RenderSingleton* const r = gSingleton.clear();
        StereoCameraSet* const s = gSet.clear();
        RenderSingleton::sInstance = w.at(0) == "none" ? nullptr : r;
        if (w[0] == "none" || w[0] == "bare")
            return true;
        r->stereoSets[0] = s;
        s->m2C8 = x(0);
        for (size_t i = 0; i < 12; ++i)
            (x(0) & 1 ? s->direct.view : s->lookAt.view)[i] = f(1 + i);
        for (size_t i = 0; i < 16; ++i)
            (x(0) & 2 ? s->directProjection.base : s->perspective.base)[i] = f(13 + i);
    } else if (op == "ldsides") {
        const float at[3] = {f(0), f(1), f(2)};
        answer = hex(w.size() > 4 ? PlayCamera::sidesPast(at, f(3), f(4)) : PlayCamera::sidesPast(at, f(3)));
    } else {
        return false;
    }
    return true;
}

}  // namespace objtest
