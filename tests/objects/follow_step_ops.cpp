// Our side of follow_step_read.py's operations, run from startup_cli.cpp.
#include "follow_step_ops.h"

#include <algorithm>
#include <cstdio>
#include <deque>
#include <functional>
#include <map>
#include <sstream>
#include <stdexcept>

#include "block_image.h"
#include "course_ops.h"
#include "crt/arm_float.h"
#include "follow_ops.h"
#include "game/actor/actor_profile.h"
#include "game/common/actors.h"
#include "game/common/follow_step.h"
#include "game/common/play_camera.h"
#include "game/common/world_objects.h"
#include "game/player/player.h"
#include "made_player.h"
#include "play_camera_ops.h"

namespace objtest {

namespace {

using albw::CameraPose;
using albw::CameraSubject;
using albw::FollowView;
using albw::Object00706E20;
using albw::Object0070B728;
using albw::PlayCamera;
using Lead = FollowView::Lead;
using Bounds = FollowView::Bounds;
using Link = albw::Object0070FB60;

constexpr int kActors = 4;

alignas(Object00706E20) unsigned char gWorld[sizeof(Object00706E20)];   // never constructed: only its table is read
albw::Actor* gTable[kActors];
Bare<albw::Actor006F64F4> gActors[kActors];
albw::ActorProfile gProfiles[kActors];
Object0070B728 gEvents;
albw::Object0070B728Part44 gEvent;
albw::Object006F650C gWayIn;
CameraSubject gSubject;
albw::player::WallWay gWall, gWall28;
float gPlace[3];
FollowView* gView = nullptr;
CameraPose* gPose = nullptr;
const albw::CameraStates* gStates = nullptr;
std::string gLog;
uint32_t gSeed = 0;
bool gWhole = false, gOn = false;
albw::FollowParts gOwn;   // the game's

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
std::string hex(float v) { return hex(albw_f32_bits(v)); }
std::string three(const float* v) { return hex(v[0]) + "," + hex(v[1]) + "," + hex(v[2]); }

std::map<std::string, std::deque<uint32_t>> gGiven;   // what the next frame's answers draw first, by the call
std::string gCalling;

bool given() { return gGiven.count(gCalling) && !gGiven[gCalling].empty(); }
uint32_t next() {
    if (given()) {
        const uint32_t v = gGiven[gCalling].front();
        gGiven[gCalling].pop_front();
        return v;
    }
    gSeed ^= gSeed << 13;
    gSeed ^= gSeed >> 17;
    gSeed ^= gSeed << 5;
    return gSeed;
}
float number() {
    if (given())   // the float's own bits
        return albw_f32_from_bits(next());
    static const uint32_t kOdd[] = {0, 0x80000000, 0x7FC00000, 1, 0x3F800000, 0x7F800000};
    const uint32_t r = next();
    return r % 24 == 0 ? albw_f32_from_bits(kOdd[(r >> 8) % 6]) : float(int32_t(r >> 8 & 0xFFFF)) / 4096.0f - 8.0f;
}
void numbers(float* v, int n = 3) {
    for (int i = 0; i < n; ++i)
        v[i] = number();
}
bool one() { return (next() >> 8 & 1) != 0; }

uint32_t checkSum(const std::vector<uint8_t>& bytes) {   // CRC-32
    uint32_t c = ~0u;
    for (const uint8_t b : bytes) {
        c ^= b;
        for (int i = 0; i < 8; ++i)
            c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return ~c;
}

// A call, and whether it is answered from the seed.
bool told(const char* name, const std::string& given = "") {
    const std::vector<uint8_t> bytes = followViewBytes(*gStates, *gView, *gPose);
    std::string now;
    if (gWhole) {
        char b[4];
        for (const uint8_t v : bytes) {
            std::snprintf(b, sizeof b, "%02x", v);
            now += b;
        }
    } else {
        now = hex(checkSum(bytes));
    }
    gCalling = name;
    gLog += (gLog.empty() ? "" : " ") + std::string(name) + ":" + given + ":" + now;
    return gSeed != 0;
}
std::string which(const Bounds& b) { return &b == &gView->boundsDC ? "1" : "0"; }
std::string flag(bool b) { return b ? "1" : "0"; }

const albw::FollowParts kAnswers = {
    [](FollowView& v, CameraPose& p, const CameraSubject& s) {
        if (!told("turned"))
            return gOwn.call34D780(v, p, s);
        v.m21 = 0;
        if ((next() & 0x300) == 0)
            v.flat ^= 1;
    },
    [](const PlayCamera& c, const float* place, uint32_t way, const uint32_t* out, int32_t m00, float far) -> int32_t {
        if (!told("wall", three(place) + "," + hex(way) + "," + (out ? hex(*out) : "-") + "," + hex(uint32_t(m00)) + "," + hex(far)))
            return gOwn.call589170(c, place, way, out, m00, far);
        return int32_t(next() >> 8 & 3);
    },
    [](FollowView& v) { return told("eased") ? next() : gOwn.easedPitch(v); },
    [](Lead& l, const float* target, const float* eye, float up) {
        if (!told("leadto", three(target) + "," + three(eye) + "," + hex(up)))
            return gOwn.leadToLink(l, target, eye, up);
        const bool in = one();
        numbers(l.now, 1);
        return in;
    },
    [](FollowView& v, CameraPose& p, const CameraSubject& s, int32_t first, int32_t m00, float distance, float ratio, float least, float most) {
        if (!told("held", hex(uint32_t(first)) + "," + hex(uint32_t(m00)) + "," + hex(distance) + "," + hex(ratio) + "," + hex(least) + "," + hex(most)))
            return gOwn.call34E038(v, p, s, first, m00, distance, ratio, least, most);
        numbers(p.eye);
        numbers(p.target);
    },
    [](Lead& l, float* target, const float* place) {
        if (!told("before", three(place)))
            return gOwn.leadBeforeWalls(l, target, place);
        numbers(l.now, 1);
        numbers(l.now + 2, 1);
    },
    [](FollowView& v, const CameraSubject& s, const float* target) {
        if (!told("turn"))
            return gOwn.turn(v, s, target);
        v.yaw = v.m34 = next();
        v.m38 = next();
    },
    [](Lead& l, const CameraSubject& s, const float* from, bool alone) {
        if (!told("lead", three(from) + "," + flag(alone)))
            return gOwn.leadStep(l, s, from, alone);
        numbers(l.now);
    },
    [](Lead& l, uint8_t m15) {
        if (!told("reset", hex(uint32_t(m15))))
            return gOwn.leadReset(l, m15);
        l.now[0] = l.now[1] = l.now[2] = 0.0f;
    },
    [](const Lead& l, float* out, bool held) {
        if (!told("offset", flag(held)))
            return gOwn.leadOffset(l, out, held);
        numbers(out);
    },
    [](FollowView::Zoom& z) {
        if (!told("zoom"))
            return gOwn.zoomStep(z);
        z.distance = number();
        z.fov = number();
    },
    [](const float* at, float both) { return told("sides", three(at) + "," + hex(both)) ? next() >> 8 & 15 : gOwn.sidesPast(at, both); },
    [](Bounds& b, float* target, float& distance, bool ease, bool forget, bool whole) {
        if (!told("draw", which(b) + "," + three(target) + "," + hex(distance) + "," + flag(ease) + "," + flag(forget) + "," + flag(whole)))
            return gOwn.draw(b, target, distance, ease, forget, whole);
        numbers(target);
        distance = number();
    },
    [](Bounds& b, const float* at) {
        if (!told("look", which(b) + "," + three(at)))
            return gOwn.lookAbout(b, at);
        const bool held = one();
        for (int i = 0; i < 3 && held; ++i) {
            b.min[i] = -1.0f;
            b.max[i] = 1.0f;
        }
        return held;
    },
    [](float* out, const float* target, const float* eye, float up, const Lead& l) {
        if (!told("keep", three(target) + "," + three(eye) + "," + hex(up)))
            return gOwn.keepLinkSeen(out, target, eye, up, l);
        numbers(out);
        return one();
    },
    [](FollowView& v, float* at, const float* followed, const float* last, float distance) {
        if (!told("hold", three(at) + "," + three(followed) + "," + (last ? three(last) : "-") + "," + hex(distance)))
            return gOwn.hold(v, at, followed, last, distance);
        numbers(at);
        if (!last)
            return;
        numbers(v.moved);
        if ((next() >> 8 & 3) == 0)
            v.moved[0] = v.moved[1] = v.moved[2] = 0.0f;
    },
    [](FollowView& v, CameraPose& p, bool first, float distance) {
        if (!told("eye", flag(first) + "," + hex(distance)))
            return gOwn.putEye(v, p, first, distance);
        numbers(p.eye);
    },
    [](float* push, const float* place, const float* followed) {
        if (!told("push", three(push) + "," + three(place) + "," + three(followed)))
            return gOwn.holdCamera(push, place, followed);
        numbers(push);
        const bool held = one();
        if (held && one())
            push[0] = push[1] = push[2] = 0.0f;
        return held;
    },
};

using Setter = std::function<void(uint32_t)>;
Setter into(float& to) { return [&to](uint32_t v) { to = albw_f32_from_bits(v); }; }
Setter into(uint32_t& to) { return [&to](uint32_t v) { to = v; }; }
Setter into(int32_t& to) { return [&to](uint32_t v) { to = int32_t(v); }; }
Setter into(int16_t& to) { return [&to](uint32_t v) { to = int16_t(uint16_t(v)); }; }
Setter into(uint8_t& to) { return [&to](uint32_t v) { to = uint8_t(v); }; }

std::map<uint32_t, Setter> fields(FollowView& f) {
    std::map<uint32_t, Setter> m = {
        {0x8, into(f.pitch)}, {0xC, into(f.yaw)}, {0x1C, into(f.fromShare)}, {0x20, into(f.flat)}, {0x21, into(f.m21)}, {0x22, into(f.m22)},
        {0x24, into(f.height)}, {0x28, into(f.firstYaw)}, {0x2C, into(f.m2C)}, {0x30, into(f.m30)}, {0x34, into(f.m34)}, {0x38, into(f.m38)},
        {0x3C, into(f.m3C)}, {0x40, into(f.m40)}, {0x50, into(f.lead.m0C)}, {0x54, into(f.lead.m10)}, {0x58, into(f.lead.m14)},
        {0x98, into(f.zoom.m00)}, {0xAC, into(f.zoom.m14)}, {0xB0, into(f.zoom.m18)}, {0x9C, into(f.zoom.m04)}, {0xA0, into(f.zoom.distance)}, {0xA4, into(f.zoom.m0C)}, {0xA8, into(f.zoom.fov)}, {0x100, into(f.m100)},
        {0x104, into(f.m104)}, {0x108, into(f.m108)}, {0x10C, into(f.m10C)}, {0x110, into(f.heightStep)}, {0x114, into(f.heightFrom)},
        {0x118, into(f.m118)}, {0x11C, into(f.m11C)}, {0x120, into(f.heightSteps)}, {0x131, into(f.m131)}, {0x132, into(f.m132)},
        {0x133, into(f.cameraToo)}, {0x134, into(f.m134)}, {0x135, into(f.m135)}, {0x136, into(f.m136)}, {0x137, into(f.m137)},
        {0x138, into(f.m138)}, {0x139, into(f.m139)}, {0x13C, into(f.m13C)}, {0x148, into(f.m148)}, {0x164, into(f.m164)}, {0x165, into(f.m165)},
        {0x166, into(f.m166)}, {0x167, into(f.m167)}, {0x174, into(f.m174)}, {0x180, into(f.m180)}, {0x184, into(f.m184)}, {0x188, into(f.m188)},
        {0x18C, into(f.m18C)}, {0x190, into(f.m190)}, {0x194, into(f.m194)}, {0x1BC, into(f.m1BC)}, {0x1C0, into(f.flatDistance)},
        {0x1C4, into(f.flatHeight)}, {0x1C8, into(f.flatFov)}, {0x228, into(f.m228)}, {0x22A, into(f.m22A)}, {0x22B, into(f.m22B)},
        {0x22C, into(f.m22C)}, {0x22D, into(f.m22D)}, {0x22E, into(f.m22E)}, {0x248, into(f.m248)}, {0x249, into(f.m249)},
        {0x24A, into(f.aboveTarget)}, {0x24C, into(f.m24C)}, {0x250, into(f.m250)}, {0x254, into(f.m254)}, {0x258, into(f.m258)},
        {0x25C, into(f.turnShare)}, {0x29C, into(f.m29C)}, {0x29D, into(f.m29D)}, {0x29E, into(f.m29E)}, {0x2A0, into(f.m2A0)},
        {0x2A1, into(f.m2A1)}, {0x2B0, into(f.m2B0)}, {0x2B4, into(f.m2B4)}, {0x2B8, into(f.m2B8)}, {0x2C8, into(f.m2C8)}, {0x2CC, into(f.m2CC)}};
    const std::pair<uint32_t, float*> vectors[] = {{0x10, f.from},   {0x44, f.lead.now}, {0x84, f.lead.limit}, {0x14C, f.m14C}, {0x158, f.m158}, {0x198, f.held},
                                                   {0x1A4, f.m1A4},  {0x230, f.m230},    {0x23C, f.m23C},      {0x290, f.moved}, {0x2A4, f.m2A4}, {0x2BC, f.m2BC}};
    for (const auto& [at, v] : vectors)
        for (uint32_t i = 0; i < 3; ++i)
            m.insert({at + 4 * i, into(v[i])});
    for (uint32_t i = 0; i < 3; ++i)
        m.insert({0x124 + 4 * i, into(f.m124[i])});
    for (uint32_t i = 0; i < 5; ++i)
        m.insert({0x178 + i, into(f.m178[i])});
    return m;
}

std::map<uint32_t, Setter> cameraFields(PlayCamera& c) {
    return {{0x80, into(c.distanceMore)}, {0x88, into(c.m88)}, {0x8C, into(c.m8C)}, {0x94, into(c.m94)}, {0x95, into(c.free95)}, {0x98, into(c.m98)}};
}

Object00706E20& world() { return *reinterpret_cast<Object00706E20*>(gWorld); }

void noActors() {
    Object00706E20::sInstance = &world();
    world().slotCount = kActors;
    world().begin = gTable;
    world().end = gTable + kActors;
    for (auto& a : gTable)
        a = nullptr;
}

std::string cameraBlocks() {
    BlockImage img;
    playCameraImage(img);
    std::ostringstream out;
    img.print(out);
    return out.str();
}

std::string takeLog() { return gLog.empty() ? "-" : gLog; }

}  // namespace

bool followStepStopLine(uint32_t address, std::string& answer, std::string& blocks) {
    if (!gOn || address == 0x00350E48)
        return false;
    answer = takeLog();
    blocks = PlayCamera::sInstance && PlayCamera::sInstance->view ? cameraBlocks() : "";
    return true;
}

bool followStepOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    if (text.compare(0, 2, "fs") != 0)
        return false;
    std::istringstream in(text);
    std::string op;
    in >> op;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto f = [&](size_t i) { return albw_f32_from_bits(x(i)); };
    const auto place = [&](float* to, size_t i) {
        for (size_t k = 0; k < 3; ++k)
            to[k] = f(i + k);
    };
    const auto put = [&](const std::map<uint32_t, Setter>& to) {
        for (const std::string& e : w)
            to.at(uint32_t(std::stoul(e, nullptr, 16)))(uint32_t(std::stoul(e.substr(e.find('=') + 1), nullptr, 16)));
    };
    answer = "-";
    if (op == "fsdo") {
        for (size_t at = 5, end; at < text.size(); at = end + 3) {
            end = std::min(text.find(" ; ", at), text.size());
            const std::string one = text.substr(at, end - at);
            std::string said, more;
            std::vector<const sead::Heap*> none;
            if (!followStepOp(one, said, more, none) && !playCameraOp(one, said, more, none) && !followOp(one, said, more, none))
                throw std::runtime_error("no such operation: " + one);
        }
        return true;
    }
    PlayCamera* const camera = PlayCamera::sInstance;
    if (camera && camera->view) {
        gView = static_cast<FollowView*>(camera->view->states->slots[0].view());
        gPose = &camera->view->pose;
        gStates = camera->view->states;
    }
    if (op == "fsstart") {
        noActors();
        gEvents.m44 = nullptr;
        Object0070B728::sInstance = &gEvents;
        gSubject = {};
        gOwn = albw::gFollowParts;
    } else if (op == "fsput") {
        put(fields(*gView));
    } else if (op == "fscam") {
        put(cameraFields(*camera));
    } else if (op == "fsbox") {
        Bounds& b = x(0) ? gView->boundsDC : gView->boundsB8;
        place(b.min, 1);
        place(b.max, 4);
        b.rank = x(7);
        b.most = f(8);
        b.share = f(9);
    } else if (op == "fslink") {
        Link& l = *Link::sInstance;
        place(l.m10->m3D0, 0);
        place(l.m10->m368, 3);
        gWall28.m04 = f(6);
        l.m10->m3E8 = x(7);
        l.m18->ground.actor = x(8);
        l.m1C = l.m10->m3D0;
        l.m20 = l.m10->m3DC;
        l.m24 = &l.m10->m3E8;
        l.m28 = &gWall28;
    } else if (op == "fsno") {
        Link* const l = Link::sInstance;
        const std::map<std::string, std::function<void()>> parts = {
            {"link", [] { Link::sInstance = nullptr; }}, {"player", [l] { l->m10 = nullptr; }}, {"part", [l] { l->m18 = nullptr; }},
            {"place", [l] { l->m1C = nullptr; }}, {"way", [l] { l->m24 = nullptr; }}, {"wall", [l] { l->m28 = nullptr; }},
            {"camera", [] { PlayCamera::sInstance = nullptr; }}, {"view", [camera] { camera->view = nullptr; }},
            {"events", [] { Object0070B728::sInstance = nullptr; }}, {"subject", [] { gSubject.m20 = nullptr; }},
            {"world", [] { Object00706E20::sInstance = nullptr; }}, {"numbers", [] { gView->row = nullptr; }}};
        parts.at(w.at(0))();
    } else if (op == "fstold") {
        gSubject = {};
        gWall = {};
        gSubject.m00 = uint8_t(x(0));
        place(gPlace, 1);
        gSubject.place = gPlace;
        gSubject.m08 = f(4);
        gSubject.way = x(5);
        gSubject.m1C = uint16_t(x(6));
        gSubject.m20 = &gWall;
        gSubject.m24 = x(7);
        gSubject.floor = f(8);
        gSubject.m2C = uint8_t(x(9));
        gWall.m04 = f(10);
        gWall.m08[0] = f(11);
        gWall.m08[2] = f(12);
    } else if (op == "fstower") {
        place(followTower().m3D0, 0);
    } else if (op == "fsnumbers") {
        albw::TowerCameraRow& r = albw::TowerCameraTag::rows()[x(0)];
        w.erase(w.begin());
        put({{0x4, into(r.distance)}, {0x8, into(r.above[0])}, {0xC, into(r.above[1])}, {0x10, into(r.distanceStep)},
             {0x1C, into(r.inner)}, {0x20, into(r.outer)}, {0x34, into(r.foot)}, {0x38, into(r.height)}});
    } else if (op == "fsactor") {
        if (w.at(0) == "none") {
            noActors();
        } else {
            const uint32_t i = x(0) >> 22;
            albw::Actor006F64F4& a = gActors[i].clear();
            gProfiles[i].id = x(1);
            a.profile = &gProfiles[i];
            a.m2CC = x(0);
            a.m2D7 = uint8_t(x(2));
            gTable[i] = &a;
        }
    } else if (op == "fsevent") {
        Object0070B728::sInstance = w.at(0) == "none" ? nullptr : &gEvents;
        gEvents.m44 = w[0] == "other" ? &gEvent : w[0] == "way" ? &gWayIn : nullptr;
    } else if (op == "fspitch") {
        answer = hex(uint32_t(gView->pitchMore(x(0) != 0)));
    } else if (op == "fsgive") {
        for (size_t i = 1; i < w.size(); ++i)
            gGiven[w[0]].push_back(x(i));
    } else if (op == "fsall") {
        gWhole = x(0) != 0;
    } else {
        gSeed = x(0);
        gLog.clear();
        gOn = true;
        albw::gFollowParts = kAnswers;
        gView->step(*gPose, gSubject);
        albw::gFollowParts = gOwn;
        gOn = false;
        gGiven.clear();
        answer = takeLog();
        blocks = cameraBlocks();
        heaps.push_back(courseHeap());
    }
    return true;
}

}  // namespace objtest
