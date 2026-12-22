// Our side of play_camera_read.py's operations, run from startup_cli.cpp.
#include "play_camera_ops.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>
#include <iterator>
#include <map>
#include <sstream>

#include "block_image.h"
#include "course_ops.h"
#include "crt/arm_float.h"
#include "game/common/play_camera.h"
#include "game/common/world_objects.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/viewport.h"
#include "game/sead/mathf.h"
#include "game/sead/task_scene.h"
#include "sound_image.h"

namespace objtest {

namespace {

using albw::CameraPose;
using albw::CameraRow;
using albw::CameraStates;
using albw::CameraValues;
using albw::CameraView;
using albw::FollowView;
using albw::PlayCamera;
using albw::display::RenderSingleton;
using albw::display::RenderViewport;
using albw::display::StereoCameraSet;
using Link = albw::Object0070FB60;
using Writer = BlockImage::Writer;

// play_camera_read.py's addresses.
constexpr uint32_t kAt = 0x20360000, kValues = kAt, kSet = kAt + 0x4000, kPlayer = kAt + 0x5100, kPart618 = kAt + 0x6380;
constexpr uint32_t kSlots = 0x14, kSlotSize = 0x2D0;

// An object whose constructor needs what the tests do not have: its bytes, cleared.
template <class T>
struct Cleared {
    alignas(T) unsigned char bytes[sizeof(T)];
    T* clear() {
        std::memset(bytes, 0, sizeof bytes);
        return reinterpret_cast<T*>(bytes);
    }
};

Cleared<sead::TaskRender> gTask;
Cleared<RenderViewport> gScreen;
Cleared<RenderSingleton> gSingleton;
Cleared<StereoCameraSet> gSet;
CameraValues gValues;
Link gLink;
Link::Part10 gPlayer;
Link::Part18 gPart18;
Link::Part28 gPart28;
Link::Part10::Part5FC gPart5FC;
Link::Part10::Part604 gPart604;
Link::Part14 gPart614;
Link::Part10::Part618 gPart618;
std::vector<PlayCamera*> gMade;
bool gWatching = false;
std::string gLog;
std::vector<int32_t> gTaken;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}

uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }

StereoCameraSet* set() { return reinterpret_cast<StereoCameraSet*>(gSet.bytes); }

void clear(const Writer& w, uint32_t size) {
    const std::vector<uint8_t> zeros(size);
    w.bytes(0, zeros.data(), size);
}

void floats(const Writer& w, uint32_t off, const float* v, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i)
        w.f32(off + 4 * i, v[i]);
}

void words(const Writer& w, uint32_t off, const uint32_t* v, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i)
        w.u32(off + 4 * i, v[i]);
}

uint32_t rowAddress(const CameraRow* r) {
    return !r ? 0 : kValues + (r == &gValues.now ? 0x10 : r == &gValues.flatOwn ? 0x538 : r == &gValues.flat ? 0x560 : 0x588);
}

void projection(const Writer& w, const albw::display::PerspectiveProjection& p, uint32_t vtable) {
    clear(w, 0xB8);
    w.u32(0, vtable);
    w.u8(4, p.dirty);
    w.u8(5, p.m05);
    floats(w, 8, p.base, 16);
    floats(w, 0x48, p.finished, 16);
    w.u8(0x88, p.posture);
    const float v[] = {p.zScale, p.zOffset, p.nearZ, p.farZ, p.fovy, p.sinHalf, p.cosHalf, p.tanHalf, p.aspect, p.offset[0], p.offset[1]};
    floats(w, 0x8C, v, 11);
}

void lookAt(const Writer& w, const albw::display::LookAtCamera& c, uint32_t vtable) {
    w.u32(0, vtable);
    floats(w, 4, c.view, 12);
    floats(w, 0x34, c.eye, 3);
    floats(w, 0x40, c.target, 3);
    floats(w, 0x4C, c.up, 3);
}

void pose(const Writer& w, const CameraPose& p) {
    floats(w, 0, p.eye, 3);
    floats(w, 0xC, p.target, 3);
    w.f32(0x18, p.fov);
}

void follow(const Writer& w, const FollowView& f) {
    w.u32(0, 0x006E3450);
    w.u32(4, uint32_t(f.id));
    w.u32(8, f.pitch);
    w.u32(0xC, f.yaw);
    floats(w, 0x10, f.m10, 3);
    w.f32(0x1C, f.m1C);
    w.u8(0x20, f.flat);
    w.u8(0x21, f.m21);
    w.u8(0x22, f.m22);
    w.f32(0x24, f.height);
    const uint32_t angles[] = {f.firstYaw, f.m2C, f.m30, f.m34, f.m38, f.m3C, f.m40};
    words(w, 0x28, angles, 7);
    const Writer l = w.sub(0x44);
    floats(l, 0, f.lead.now, 3);
    l.f32(0xC, f.lead.m0C);
    const uint8_t flags[] = {f.lead.m10, f.lead.m11, f.lead.m12, f.lead.m13, f.lead.m14, f.lead.m15, f.lead.m16, f.lead.m17};
    l.bytes(0x10, flags, 8);
    l.u16(0x18, uint16_t(f.lead.room));
    l.u16(0x1A, uint16_t(f.lead.m1A));
    floats(l, 0x1C, f.lead.m1C, 3);
    floats(l, 0x28, f.lead.m28, 3);
    floats(l, 0x34, f.lead.m34, 3);
    floats(l, 0x40, f.lead.limit, 3);
    w.u32(0x90, rowAddress(f.row));
    w.u32(0x94, rowAddress(f.flatRow));
    w.u8(0x98, f.zoom.m00);
    const float zoom[] = {f.zoom.m04, f.zoom.distance, f.zoom.m0C, f.zoom.fov};
    floats(w, 0x9C, zoom, 4);
    w.u32(0xAC, uint32_t(f.zoom.m14));
    w.u32(0xB0, uint32_t(f.zoom.m18));
    w.u32(0xB4, f.zoom.owner == &f ? w.address() : 1);
    for (const FollowView::Bounds* b : {&f.boundsB8, &f.boundsDC}) {
        const Writer at = w.sub(b == &f.boundsB8 ? 0xB8 : 0xDC);
        floats(at, 0, b->min, 3);
        floats(at, 0xC, b->max, 3);
        at.f32(0x18, b->m18);
        at.u32(0x1C, uint32_t(b->m1C));
        at.f32(0x20, b->m20);
    }
    w.f32(0x100, f.m100);
    w.f32(0x104, f.m104);
    w.f32(0x108, f.m108);
    w.u32(0x110, uint32_t(f.heightStep));
    w.f32(0x114, f.heightFrom);
    w.f32(0x118, f.m118);
    w.f32(0x11C, f.m11C);
    w.f32(0x120, f.heightSteps);
    for (uint32_t i = 0; i < 3; ++i)
        w.u32(0x124 + 4 * i, uint32_t(f.m124[i]));
    const uint8_t bytes131[] = {f.m131, f.m132, f.cameraToo, f.m134, f.m135, f.m136, f.m137};
    w.bytes(0x131, bytes131, 7);
    w.u8(0x139, f.m139);
    w.u32(0x13C, uint32_t(f.m13C));
    w.u32(0x144, uint32_t(f.m144));
    w.u8(0x148, f.m148);
    floats(w, 0x158, f.m158, 3);
    const uint8_t bytes164[] = {f.m164, f.m165, f.m166, f.m167};
    w.bytes(0x164, bytes164, 4);
    w.u32(0x174, uint32_t(f.m174));
    w.u32(0x180, uint32_t(f.m180));
    w.u32(0x18C, uint32_t(f.m18C));
    w.u32(0x190, uint32_t(f.m190));
    floats(w, 0x198, f.held, 3);
    w.f32(0x1BC, f.m1BC);
    w.f32(0x1C0, f.flatDistance);
    w.f32(0x1C4, f.flatHeight);
    w.f32(0x1C8, f.flatFov);
    floats(w, 0x1CC, f.m1CC, 3);
    const bool touched = f.onTouched.object == &f && f.onTouched.method == &FollowView::touched;
    const bool crossed = f.onCrossed.object == &f && f.onCrossed.method == &FollowView::crossed;
    const uint32_t delegates[] = {0x006F4AF4, touched ? w.address() : 0, touched ? 0x38u : 0, touched ? 1u : 0,
                                  0x006F4AF4, crossed ? w.address() : 0, crossed ? 0x3Cu : 0, crossed ? 1u : 0};
    words(w, 0x1D8, delegates, 8);
    w.u8(0x220, f.m220);
    w.u32(0x224, uint32_t(f.m224));
    w.u16(0x228, uint16_t(f.m228));
    w.u8(0x22A, f.m22A);
    w.u8(0x22C, f.m22C);
    w.u8(0x22D, f.m22D);
    w.u8(0x22E, f.m22E);
    w.u8(0x248, f.m248);
    w.u8(0x249, f.m249);
    w.u8(0x24A, f.aboveTarget);
    w.f32(0x24C, f.m24C);
    w.u8(0x250, f.m250);
    w.f32(0x254, f.m254);
    w.u32(0x258, uint32_t(f.m258));
    w.f32(0x25C, f.m25C);
    w.u32(0x260, uint32_t(f.m260));
    w.u32(0x264, uint32_t(f.m264));
    w.u16(0x268, uint16_t(f.m268));
    w.u8(0x26A, f.m26A);
    floats(w, 0x290, f.moved, 3);
    w.u8(0x29C, f.m29C);
    w.u16(0x29E, uint16_t(f.m29E));
    w.u8(0x2A0, f.m2A0);
    w.u8(0x2A1, f.m2A1);
    w.u32(0x2B0, uint32_t(f.m2B0));
    w.u32(0x2B4, uint32_t(f.m2B4));
    w.u8(0x2B8, f.m2B8);
    w.f32(0x2C8, f.m2C8);
    w.f32(0x2CC, f.m2CC);
}

template <class T>
void ring(const Writer& w, const CameraStates::Ring<T>& r, uint32_t buffer) {
    w.u32(0, buffer);
    w.u32(4, uint32_t(r.most));
    w.u32(8, uint32_t(r.start));
    w.u32(0xC, uint32_t(r.count));
}

const FollowView* slot(const CameraStates& s, int i) { return s.views.buffer + i; }

uint32_t slotAddress(const CameraStates& s, const FollowView* f) {
    return f ? a3(&s) + kSlots + kSlotSize * uint32_t(f - s.views.buffer) : 0;
}

void states(BlockImage& img, const CameraStates& s) {
    const Writer w = img.block(&s);
    clear(w, s.k3dsSize);
    sound_image::disposer(w, 0x006D2468, s.disposer);
    w.u32(0x10, uint32_t(s.nextId));
    static const unsigned char kNone[sizeof(void*)] = {};
    for (int i = 0; i < s.kMost; ++i)
        if (std::memcmp(s.viewMemory[i], kNone, sizeof kNone))   // a view was made there
            follow(w.sub(kSlots + kSlotSize * uint32_t(i)), *slot(s, i));
    ring(w.sub(0xE24), s.views, w.address() + kSlots);
    w.u32(0xE34, slotAddress(s, s.current));
    for (uint32_t i = 0; i < 4; ++i) {
        pose(w.sub(0xE38 + 0x1C * i), s.poses[i]);
        floats(w, 0xEB8 + 0xC * i, s.vectors[i], 3);
    }
    ring(w.sub(0xEA8), s.poseRing, w.address() + 0xE38);
    ring(w.sub(0xEE8), s.vectorRing, w.address() + 0xEB8);
    w.u8(0xEF8, s.mEF8);
    w.u32(0xEFC, uint32_t(s.mEFC));
}

void view(BlockImage& img, const CameraView& v) {
    const Writer w = img.block(&v);
    clear(w, v.k3dsSize);
    sound_image::disposer(w, 0x006C57FC, v.disposer);
    projection(w.sub(0x10), v.projection, 0x006F6FFC);
    pose(w.sub(0xC8), v.pose);
    w.f32(0xE4, v.distance);
    w.f32(0xE8, v.fov);
    pose(w.sub(0xEC), v.from);
    w.u32(0x108, uint32_t(v.m108));
    w.u32(0x10C, uint32_t(v.m10C));
    w.u32(0x110, uint32_t(v.m110));
    lookAt(w.sub(0x114), v.lookAt, 0x006F5108);
    floats(w, 0x16C, v.eye, 3);
    floats(w, 0x178, v.target, 3);
    w.u32(0x184, a3(v.shakes));
    words(w, 0x188, v.m188, 4);
    for (const CameraView::Wanted* n : {&v.used, &v.wanted}) {
        const Writer at = w.sub(n == &v.used ? 0x198 : 0x1CC);
        at.f32(0, n->m14);
        at.f32(4, n->m1C);
        at.u32(8, uint32_t(n->m26));
    }
    words(w, 0x1A4, v.m1A4, 2);
    w.u8(0x1AC, v.started);
    floats(w, 0x1B0, v.poseEye, 3);
    floats(w, 0x1BC, v.poseTarget, 3);
    w.u32(0x1C8, a3(v.states));
    w.u32(0x1D8, rowAddress(v.row));
    w.f32(0x1DC, v.m1DC);
    w.u32(0x1E0, uint32_t(v.m1E0));
    floats(w, 0x1E4, v.m1E4, 2);
    floats(w, 0x1EC, v.m1EC, 2);
    w.u32(0x1F4, uint32_t(v.flat));
    if (v.shakes) {
        const Writer s = img.block(v.shakes);
        clear(s, v.shakes->k3dsSize);
        sound_image::disposer(s, 0x006E3498, v.shakes->disposer);
        s.u8(0x10, v.shakes->m10);
        for (uint32_t i = 0; i < 2; ++i) {
            const albw::CameraShakes::Shake& k = v.shakes->shakes[i];
            const Writer at = s.sub(0x14 + 0x18 * i);
            const uint32_t four[] = {k.m00, k.m04, k.m08, k.m0C};
            words(at, 0, four, 4);
            at.u16(0x10, k.m10);
            at.u16(0x12, k.m12);
            at.f32(0x14, k.m14);
        }
    }
    if (v.states)
        states(img, *v.states);
}

void image(BlockImage& img) {
    lookAt(img.at(kSet + 0x10), set()->lookAt, 0);
    projection(img.at(kSet + 0x68), set()->perspective, 0);
    img.at(kSet + 0x2C8).u32(0, set()->m2C8);
    if (const PlayCamera* const c = PlayCamera::sInstance) {
        const Writer w = img.block(c);
        clear(w, c->k3dsSize);
        sound_image::disposer(w, 0x006F80E8, c->singletonDisposer);
        w.u32(0x10, rowAddress(c->row));
        w.u32(0x18, a3(c->view));
        floats(w, 0x1C, c->m1C, 12);
        floats(w, 0x4C, c->m4C, 12);
        w.u32(0x7C, uint32_t(c->m7C));
        w.f32(0x80, c->distanceMore);
        w.f32(0x84, c->m84);
        w.u8(0x88, c->m88);
        w.u32(0x8C, uint32_t(c->m8C));
        w.u32(0x90, uint32_t(c->m90));
        const uint8_t bytes[] = {c->m94, c->free95, c->m96, c->m97, c->m98, c->m99};
        w.bytes(0x94, bytes, 6);
        w.u32(0x9C, uint32_t(c->m9C));
        words(w, 0xA0, c->mA0, 8);
        words(w, 0xC0, c->mC0, 8);
        w.u8(0xE1, c->mE1);
        w.u8(0xE2, c->mE2);
        pose(w.sub(0xE4), c->poseE4);
        if (c->view)
            view(img, *c->view);
    }
}

std::string all() {
    BlockImage img;
    image(img);
    std::ostringstream out;
    img.print(out);
    return out.str();
}

CameraView& theView() { return *PlayCamera::sInstance->view; }
CameraStates& theStates() { return *theView().states; }
FollowView& first() { return *theStates().views.buffer; }

float bitsFloat(uint32_t v) { return albw_f32_from_bits(v); }

using Setter = std::function<void(uint32_t)>;

Setter into(float& to) { return [&to](uint32_t v) { to = bitsFloat(v); }; }
Setter into(uint32_t& to) { return [&to](uint32_t v) { to = v; }; }
Setter into(int32_t& to) { return [&to](uint32_t v) { to = int32_t(v); }; }
Setter into(uint16_t& to) { return [&to](uint32_t v) { to = uint16_t(v); }; }
Setter into(int16_t& to) { return [&to](uint32_t v) { to = int16_t(v); }; }
Setter into(uint8_t& to) { return [&to](uint32_t v) { to = uint8_t(v); }; }

void put(const std::string& name, uint32_t v) {
    PlayCamera& c = *PlayCamera::sInstance;
    if (name == "view" || name == "row" || name == "shakes" || name == "states" || name == "buffer") {   // only ever to none
        if (name == "view")
            c.view = nullptr;
        else if (name == "row")
            c.row = nullptr;
        else if (name == "shakes")
            c.view->shakes = nullptr;
        else if (name == "buffer")
            c.view->states->views.buffer = nullptr;
        else
            c.view->states = nullptr;
        return;
    }
    CameraStates& s = theStates();
    FollowView& f = first();
    std::map<std::string, Setter> fields = {
        {"more", into(c.distanceMore)}, {"m84", into(c.m84)}, {"free", into(c.free95)}, {"e1", into(c.mE1)}, {"e2", into(c.mE2)},
        {"a3", into(c.mA0[3])}, {"c7", into(c.mC0[7])}, {"v10c", into(c.view->m10C)}, {"v110", into(c.view->m110)},
        {"look", into(c.view->lookAt.view[0])}, {"id", into(s.nextId)}, {"start", into(s.views.start)}, {"poses", into(s.poseRing.count)}, {"vectors", into(s.vectorRing.count)},
        {"pitch", into(f.pitch)}, {"yaw", into(f.yaw)}, {"flat", into(f.flat)}, {"m22", into(f.m22)}, {"height", into(f.height)},
        {"now0", into(f.lead.now[0])}, {"now1", into(f.lead.now[1])}, {"now2", into(f.lead.now[2])}, {"m58", into(f.lead.m14)},
        {"room", into(f.lead.room)}, {"in0", into(f.lead.m28[0])}, {"in1", into(f.lead.m28[1])}, {"in2", into(f.lead.m28[2])},
        {"too0", into(f.lead.m34[0])}, {"too1", into(f.lead.m34[1])}, {"too2", into(f.lead.m34[2])}, {"lim0", into(f.lead.limit[0])},
        {"lim1", into(f.lead.limit[1])}, {"lim2", into(f.lead.limit[2])}, {"m104", into(f.m104)}, {"step", into(f.heightStep)},
        {"from", into(f.heightFrom)}, {"steps", into(f.heightSteps)}, {"too", into(f.cameraToo)}, {"m137", into(f.m137)},
        {"held0", into(f.held[0])}, {"held2", into(f.held[2])}, {"above", into(f.aboveTarget)}, {"m250", into(f.m250)}, {"m264", into(f.m264)},
        {"moved0", into(f.moved[0])}, {"m29e", into(f.m29E)}, {"m2a0", into(f.m2A0)}, {"m2a1", into(f.m2A1)}, {"m2c8", into(f.m2C8)}};
    fields.at(name)(v);
}

void link(const std::vector<std::string>& w) {
    if (!w.empty() && w[0] == "no") {
        const std::map<std::string, std::function<void()>> parts = {
            {"link", [] { Link::sInstance = nullptr; }}, {"part18", [] { gLink.m18 = nullptr; }}, {"part28", [] { gLink.m28 = nullptr; }},
            {"player", [] { gLink.m10 = nullptr; }}, {"part5fc", [] { gPlayer.m5FC = nullptr; }}, {"part604", [] { gPlayer.m604 = nullptr; }},
            {"part614", [] { gPlayer.m614 = nullptr; }}, {"part618", [] { gPlayer.m618 = nullptr; }}};
        parts.at(w.at(1))();
        return;
    }
    gLink = Link();
    gPlayer = Link::Part10();
    gPart18 = {};
    gPart28 = {};
    gPart5FC = {};
    gPart604 = {};
    gPart614 = {};
    gPart618 = {};
    Link::sInstance = &gLink;
    gLink.m10 = &gPlayer;
    gLink.m18 = &gPart18;
    gLink.m28 = &gPart28;
    gPlayer.m5FC = &gPart5FC;
    gPlayer.m604 = &gPart604;
    gPlayer.m614 = &gPart614;
    gPlayer.m618 = &gPart618;
    std::map<std::string, Setter> fields = {
        {"flat", into(gPart28.m04)}, {"fx", into(gPart28.m08)}, {"fz", into(gPart28.m10)}, {"own", into(gPlayer.m5AC.m04)},
        {"p24", into(gPart5FC.m24)}, {"p2c", into(gPart5FC.m2C)}, {"t5c", into(gPart604.m5C)}, {"t324", into(gPart604.m324)},
        {"t328", into(gPart604.m328)}, {"kind", into(gPart614.m42)}, {"z2c", into(gPart618.m2C)}, {"px", into(gPart618.place[0])},
        {"py", into(gPart618.place[1])}, {"pz", into(gPart618.place[2])}, {"a3dc", into(gPlayer.m3DC)}, {"a3e4", into(gPlayer.m3E4)},
        {"way", into(gPlayer.m3E8)}, {"v0", into(gPart18.m4E4[0])}, {"v1", into(gPart18.m4E4[1])}, {"v2", into(gPart18.m4E4[2])}};
    for (const std::string& field : w) {
        const size_t eq = field.find('=');
        fields.at(field.substr(0, eq))(uint32_t(std::stoul(field.substr(eq + 1), nullptr, 16)));
    }
}

// A view that tells what is asked of it.
struct StandIn final : FollowView {
    using FollowView::FollowView;
    void told(const char* what) const {
        gLog += (gLog.empty() ? "" : " ") + std::string(what) + hex(uint32_t(static_cast<const FollowView*>(this) - theStates().views.buffer));
    }
    void leave() override {
        told("leave");
        if (!gTaken.empty()) {
            theStates().views.count -= gTaken.front();
            gTaken.erase(gTaken.begin());
        }
    }
    void resume() override { told("resume"); }
};
static_assert(sizeof(StandIn) == sizeof(FollowView), "it goes in a view's place");

std::string joined(const float* v, int n) {
    std::string out;
    for (int i = 0; i < n; ++i)
        out += (i ? "," : "") + hex(albw_f32_bits(v[i]));
    return out;
}

}  // namespace

bool playCameraStopLine(std::string& answer, std::string& blocks) {
    if (!gWatching)
        return false;
    answer = "-";
    blocks = all();
    return true;
}

void playCameraImage(BlockImage& img) { image(img); }

bool playCameraOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    static const char* const kOps[] = {"pvscreen", "pvrender", "pvrow",  "pvlink", "pvtell", "pvmake", "pvagain", "pvdrop",   "pvput",
                                       "pvback",   "pvplace",  "pvkind", "pvgo",   "pvreset", "pvflat", "pvhold",  "pvlead",   "pveye",
                                       "pvmore",   "pvshow",   "pvaround", "pvnear", "pvangle", "pvstack", "pvfull", "pvwatch"};
    if (std::none_of(std::begin(kOps), std::end(kOps), [&](const char* o) { return op == o; }))
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto f = [&](size_t i) { return bitsFloat(x(i)); };
    answer = "-";
    const auto shown = [&] {
        if (courseHeap())
            heaps.push_back(courseHeap());
        blocks = all();
    };
    if (op == "pvscreen") {
        sead::TaskRender* const task = gTask.clear();
        sead::TaskRender::sInstance = w.at(0) == "none" ? nullptr : task;
        if (w[0] != "none" && w[0] != "bare") {
            RenderViewport* const v = gScreen.clear();
            task->m1B0 = v;
            v->min[0] = f(0);
            v->min[1] = f(1);
            v->max[0] = f(2);
            v->max[1] = f(3);
        }
    } else if (op == "pvrender") {
        StereoCameraSet* const s = gSet.clear();
        RenderSingleton* const r = gSingleton.clear();
        const std::string what = w.empty() ? "" : w[0];
        r->stereoSets[0] = what == "bare" ? nullptr : s;
        RenderSingleton::sInstance = what == "none" ? nullptr : r;
        if (!what.empty() && what != "none" && what != "bare")
            s->m2C8 = x(0);
    } else if (op == "pvrow") {
        CameraValues::sInstance = w.at(0) == "none" ? nullptr : &gValues;
        if (w[0] == "none")
            return true;
        CameraRow& r = w[0] == "now" ? gValues.now : w[0] == "own" ? gValues.flatOwn : w[0] == "flat" ? gValues.flat : gValues.flatField;
        float* const to[] = {&r.pitch, &r.m04, &r.m08, &r.m0C, &r.m10, &r.m14, &r.distance, &r.m1C, &r.fov};
        for (size_t i = 0; i < 9; ++i)
            *to[i] = f(1 + i);
        r.steady = uint8_t(x(10));
        r.m25 = uint8_t(x(10) >> 8);
        r.m26 = int8_t(uint8_t(x(10) >> 16));
        r.m27 = uint8_t(x(10) >> 24);
    } else if (op == "pvlink") {
        link(w);
    } else if (op == "pvtell") {
        albw::CameraSubject s;
        Link::tellCamera(s);
        const uint32_t v[] = {s.m00, s.place == gPart618.place ? kPart618 + 0x14 : 0, albw_f32_bits(s.m08), s.way, albw_f32_bits(s.m10[0]),
                              albw_f32_bits(s.m10[1]), albw_f32_bits(s.m10[2]), s.m1C, s.m1E, s.m20 == &gPlayer.m5AC ? kPlayer + 0x5AC : 0,
                              s.m24, albw_f32_bits(s.floor), s.m2C};
        answer.clear();
        for (uint32_t e : v)
            answer += (answer.empty() ? "" : ",") + hex(e);
    } else if (op == "pvmake" || op == "pvagain") {
        if (op == "pvmake") {
            PlayCamera::sInstance = nullptr;
            PlayCamera::sSingletonDisposer_ = nullptr;
        }
        PlayCamera* got;
        {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            got = PlayCamera::createInstance(courseHeap());
        }
        if (got)
            gMade.push_back(got);
        shown();
        answer = hex(a3(got)) + "," + hex(a3(PlayCamera::sInstance)) + "," +
                 hex(PlayCamera::sSingletonDisposer_ ? PlayCamera::sSingletonDisposer_->objectAddress3ds : 0);
    } else if (op == "pvdrop") {
        auto* const d = w.empty() ? PlayCamera::sSingletonDisposer_ : &gMade.at(gMade.size() - 2)->singletonDisposer;
        d->~SingletonDisposer();
        if (courseHeap())
            heaps.push_back(courseHeap());
        answer = hex(a3(PlayCamera::sInstance)) + "," + (PlayCamera::sSingletonDisposer_ ? "1" : "0");
    } else if (op == "pvput") {
        put(w.at(0), x(1));
    } else if (op == "pvback") {
        PlayCamera::sInstance->setBack();
        shown();
    } else if (op == "pvplace") {
        PlayCamera::sInstance->placeForStage();
        shown();
    } else if (op == "pvkind") {
        answer = PlayCamera::outdoors() ? "1" : "0";
    } else if (op == "pvgo") {
        albw::CameraSubject s;
        Link::tellCamera(s);
        if (w.size() > 1)
            s.floor = f(1);
        first().place(theView().pose, x(0), s);
        shown();
    } else if (op == "pvreset") {
        first().reset(x(0));
        shown();
    } else if (op == "pvflat") {
        first().turnFlat();
        shown();
    } else if (op == "pvhold") {
        float v[9] = {};
        for (size_t i = 0; i < 6; ++i)
            v[i] = f(i);
        for (size_t i = 7; i < w.size(); ++i)
            v[i - 1] = f(i);
        first().hold(v, v + 3, w.size() > 7 ? v + 6 : nullptr, f(6));
        shown();
        answer = joined(v, 9);
    } else if (op == "pvlead") {
        float out[3] = {};
        uint8_t at = w.at(1) == "-" ? uint8_t(0) : uint8_t(x(1));
        first().lead.offset(out, x(0) != 0, w[1] == "-" ? nullptr : &at);
        answer = joined(out, 3) + "," + hex(at);
    } else if (op == "pveye") {
        first().putEye(theView().pose, x(0) != 0, f(1));
        shown();
    } else if (op == "pvmore") {
        answer = hex(albw_f32_bits(first().heightMore(x(0) != 0)));
    } else if (op == "pvshow") {
        if (w.empty() || w[0] == "proj")
            RenderSingleton::sInstance->usePerspective(theView().projection);
        if (w.empty() || w[0] == "look")
            RenderSingleton::sInstance->useLookAt(theView().lookAt);
        shown();
    } else if (op == "pvaround") {
        const float at[3] = {f(0), f(1), f(2)};
        float out[3];
        albw::placeAround(out, at, x(3), x(4), f(5));
        answer = joined(out, 3);
    } else if (op == "pvnear") {
        float v[3] = {f(0), f(1), f(2)};
        const float goal[3] = {f(3), f(4), f(5)};
        const bool there = albw::approach(v, goal, f(6), f(7), f(8));
        answer = (there ? "1," : "0,") + joined(v, 3);
    } else if (op == "pvangle") {
        answer = hex(sead::angleIdx(f(1), f(0)));
    } else if (op == "pvfull") {
        theStates().views.most = int32_t(x(0));
    } else if (op == "pvwatch") {
        gWatching = true;
    } else {   // 'pvstack'
        CameraStates& s = theStates();
        for (int i = 0; i < s.kMost; ++i)
            new (static_cast<void*>(s.viewMemory[i])) StandIn(0, 0);
        const int32_t count = int32_t(x(0)), start = int32_t(x(1));
        s.views.start = start;
        s.views.count = count;
        s.poseRing.count = int32_t(x(2));
        s.vectorRing.count = int32_t(x(3));
        const bool none = w.size() > 4 && w[4] == "none";
        s.current = count && !none ? s.views.buffer + (start + count - 1) % s.kMost : nullptr;
        gLog.clear();
        gTaken.clear();
        for (size_t i = 4; i < w.size() && !none; ++i)
            gTaken.push_back(int32_t(x(i)));
        s.leaveAll();
        answer = gLog + ";" + hex(uint32_t(s.views.count)) + "," + (s.current ? hex(uint32_t(s.current - s.views.buffer)) : "-") + "," +
                 hex(uint32_t(s.poseRing.count)) + "," + hex(uint32_t(s.vectorRing.count));
    }
    return true;
}

}  // namespace objtest
