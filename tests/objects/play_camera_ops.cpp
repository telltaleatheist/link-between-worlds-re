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
#include "follow_ops.h"
#include "made_player.h"
#include "game/common/fader_set.h"
#include "game/common/game_tables.h"
#include "game/common/play_camera.h"
#include "game/common/world_objects.h"
#include "game/engine/mtx_math.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/viewport.h"
#include "game/sead/mathf.h"
#include "game/sead/task_scene.h"
#include "game/sound/sound_parts.h"
#include "game/sound/sound_system.h"
#include "renew.h"
#include "sound_image.h"

namespace objtest {

namespace {

using albw::CameraPose;
using albw::CameraRow;
using albw::CameraState;
using albw::CameraStates;
using albw::CameraValues;
using albw::CameraView;
using albw::FaderSet;
using albw::FollowView;
using albw::PlacedView;
using albw::PlayCamera;
using albw::display::RenderSingleton;
using albw::display::RenderViewport;
using albw::display::StereoCameraSet;
using Link = albw::Object0070FB60;
using Writer = BlockImage::Writer;

// play_camera_read.py's addresses.
constexpr uint32_t kAt = 0x20360000, kValues = kAt, kSet = kAt + 0x4000, kPlayer = kAt + 0x5100, kPart618 = kAt + 0x6380;
constexpr uint32_t kSlots = 0x14, kSlotSize = 0x2D0, kSingleton = kAt + 0x1000, kStubTable = kAt + 0x7000;
constexpr uint32_t kEars = kAt + 0x7300, kListener = kAt + 0x7400, kEngine = kAt + 0x7500;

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
Cleared<albw::sound::SoundSystem> gSound;
Cleared<albw::sound::Part1064F8> gEars;
Cleared<albw::sound::Part109D78> gEngine;
albw::sound::Params10C5EC gListener;
Cleared<FaderSet> gFaders;
Cleared<sead::Task> gIdle, gNotIdle;
CameraValues gValues;
Link gLink;
Kept<albw::player::Player> gPlayer;
albw::player::PlayerPart604 gPart18;
albw::player::WallWay gPart28;
Bare<albw::player::PlayerPart5FC> gPart5FC;
albw::player::PlayerPart604 gPart604;
MadeMachine gPart614;
Bare<albw::player::PlayerPart618> gPart618;
std::vector<PlayCamera*> gMade;
bool gWatching = false;
std::string gLog;
std::vector<int32_t> gTaken;
std::vector<CameraPose> gPoses;
bool gLast = false;
int32_t gHandles[8] = {};   // the numbers of the views laid over the first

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
    const CameraValues* const made = CameraValues::sInstance;   // the game's own, or the test's
    const bool own = made && made != &gValues && (r == &made->now || r == &made->flatOwn || r == &made->flat || r == &made->flatField);
    const CameraValues& v = own ? *made : gValues;
    const uint32_t at = own ? a3(made) : kValues;
    return !r ? 0 : at + (r == &v.now ? 0x10 : r == &v.flatOwn ? 0x538 : r == &v.flat ? 0x560 : 0x588);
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

void placed(const Writer& w, const PlacedView& p) {
    w.u32(0, 0x006DDE40);
    w.u32(4, uint32_t(p.id));
    w.u32(8, p.pitch);
    w.u32(0xC, p.yaw);
    floats(w, 0x10, p.from, 3);
    w.f32(0x1C, p.fromShare);
    floats(w, 0x20, p.target, 3);
    w.f32(0x2C, p.seen.fov);
    w.u32(0x30, p.seen.pitch);
    w.u32(0x34, p.seen.yaw);
    w.f32(0x38, p.seen.distance);
    w.f32(0x3C, p.seen.stereo.depth);
    w.f32(0x40, p.seen.stereo.strength);
    w.u32(0x44, uint32_t(p.seen.stereo.m08));
    floats(w, 0x48, p.seen.offset, 3);
    w.u16(0x54, p.seen.m28);
    w.u16(0x56, p.seen.m2A);
    w.f32(0x58, p.distanceMore);
    w.f32(0x5C, p.depthMore);
}

bool standsIn(const FollowView& f);

void follow(const Writer& w, const FollowView& f) {
    w.u32(0, standsIn(f) ? kStubTable : 0x006E3450);
    w.u32(4, uint32_t(f.id));
    w.u32(8, f.pitch);
    w.u32(0xC, f.yaw);
    floats(w, 0x10, f.from, 3);
    w.f32(0x1C, f.fromShare);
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
        at.f32(0x18, b->share);
        at.u32(0x1C, b->rank);
        at.f32(0x20, b->most);
    }
    w.f32(0x100, f.m100);
    w.f32(0x104, f.m104);
    w.f32(0x108, f.m108);
    w.f32(0x10C, f.m10C);
    w.u32(0x110, uint32_t(f.heightStep));
    w.f32(0x114, f.heightFrom);
    w.f32(0x118, f.m118);
    w.f32(0x11C, f.m11C);
    w.f32(0x120, f.heightSteps);
    for (uint32_t i = 0; i < 3; ++i)
        w.u32(0x124 + 4 * i, uint32_t(f.m124[i]));
    const uint8_t bytes131[] = {f.m131, f.m132, f.cameraToo, f.m134, f.m135, f.m136, f.m137, f.m138};
    w.bytes(0x131, bytes131, 8);
    w.u8(0x139, f.m139);
    w.u32(0x13C, uint32_t(f.m13C));
    w.u32(0x144, uint32_t(f.m144));
    w.u8(0x148, f.m148);
    floats(w, 0x14C, f.m14C, 3);
    floats(w, 0x158, f.m158, 3);
    const uint8_t bytes164[] = {f.m164, f.m165, f.m166, f.m167};
    w.bytes(0x164, bytes164, 4);
    floats(w, 0x168, f.m168, 3);
    w.bytes(0x178, f.m178, 5);
    w.f32(0x184, f.m184);
    w.f32(0x188, f.m188);
    w.f32(0x194, f.m194);
    floats(w, 0x1A4, f.m1A4, 3);
    w.u8(0x22B, f.m22B);
    floats(w, 0x230, f.m230, 3);
    floats(w, 0x2BC, f.m2BC, 3);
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
    floats(w, 0x23C, f.m23C, 3);
    w.u8(0x248, f.m248);
    w.u8(0x249, f.m249);
    w.u8(0x24A, f.aboveTarget);
    w.f32(0x24C, f.m24C);
    w.u8(0x250, f.m250);
    w.f32(0x254, f.m254);
    w.u32(0x258, uint32_t(f.m258));
    w.f32(0x25C, f.turnShare);
    w.u32(0x260, uint32_t(f.m260));
    w.u32(0x264, f.tower ? kFollowTower : 0);
    w.u16(0x268, uint16_t(f.m268));
    w.u8(0x26A, f.m26A);
    floats(w, 0x290, f.moved, 3);
    w.u8(0x29C, f.m29C);
    w.u8(0x29D, f.m29D);
    w.u16(0x29E, uint16_t(f.m29E));
    w.u8(0x2A0, f.m2A0);
    w.u8(0x2A1, f.m2A1);
    floats(w, 0x2A4, f.m2A4, 3);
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

uint32_t slotOf(const CameraStates& s, const CameraState* v) {
    return uint32_t(reinterpret_cast<const CameraStates::Slot*>(v) - s.slots);
}
uint32_t slotAddress(const CameraStates& s, const CameraState* v) { return v ? a3(&s) + kSlots + kSlotSize * slotOf(s, v) : 0; }

void states(BlockImage& img, const CameraStates& s) {
    const Writer w = img.block(&s);
    clear(w, s.k3dsSize);
    sound_image::disposer(w, 0x006D2468, s.disposer);
    w.u32(0x10, uint32_t(s.nextId));
    static const unsigned char kNone[sizeof(void*)] = {};
    for (int i = 0; i < s.kMost; ++i)
        if (std::memcmp(s.slots[i].bytes, kNone, sizeof kNone)) {   // a view was made there
            const Writer at = w.sub(kSlots + kSlotSize * uint32_t(i));
            CameraState* const v = const_cast<CameraStates&>(s).slots[i].view();
            if (const auto* const p = dynamic_cast<PlacedView*>(v))
                placed(at, *p);
            else
                follow(at, *static_cast<FollowView*>(v));
        }
    ring(w.sub(0xE24), s.views, w.address() + kSlots);
    w.u32(0xE34, slotAddress(s, s.current));
    for (uint32_t i = 0; i < 4; ++i) {
        pose(w.sub(0xE38 + 0x1C * i), s.poses[i]);
        const Writer look = w.sub(0xEB8 + 0xC * i);
        look.f32(0, s.looks[i].depth);
        look.f32(4, s.looks[i].strength);
        look.u32(8, uint32_t(s.looks[i].m08));
    }
    ring(w.sub(0xEA8), s.poseRing, w.address() + 0xE38);
    ring(w.sub(0xEE8), s.lookRing, w.address() + 0xEB8);
    w.u8(0xEF8, s.mEF8);
    w.u32(0xEFC, uint32_t(s.fromLeft));
    floats(w, 0xF00, s.from, 3);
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
    w.u32(0x188, uint32_t(v.keep));
    for (const albw::StereoLook* n : {&v.fromLook, &v.used, &v.wanted}) {
        const Writer at = w.sub(n == &v.fromLook ? 0x18C : n == &v.used ? 0x198 : 0x1CC);
        at.f32(0, n->depth);
        at.f32(4, n->strength);
        at.u32(8, uint32_t(n->m08));
    }
    w.u32(0x1A4, v.pitch);
    w.u32(0x1A8, v.yaw);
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
        s.u8(0x10, v.shakes->running);
        for (const albw::FadingWave* k : {&v.shakes->upDown, &v.shakes->sideways}) {
            const Writer at = s.sub(k == &v.shakes->upDown ? 0x14 : 0x2C);
            at.u16(0, k->length);
            at.u16(2, k->delay);
            at.f32(4, k->size);
            at.f32(8, k->speed);
            at.u8(0xC, k->m0C);
            at.u8(0xD, k->cosine);
            at.bytes(0xE, k->m0E, 2);
            at.u16(0x10, k->left);
            at.u16(0x12, k->delayLeft);
            at.f32(0x14, k->value);
        }
    }
    if (v.states)
        states(img, *v.states);
}

void image(BlockImage& img) {
    lookAt(img.at(kSet + 0x10), set()->lookAt, 0);
    projection(img.at(kSet + 0x68), set()->perspective, 0);
    img.at(kSet + 0x2C8).u32(0, set()->m2C8);
    const Writer eyes = img.at(kSet + 0x7F8);
    clear(eyes, 0x14);
    eyes.f32(0, set()->m7F8);
    eyes.f32(4, set()->m7FC);
    eyes.u8(8, set()->m800);
    eyes.f32(0xC, set()->m804);
    eyes.f32(0x10, set()->m808);
    const RenderSingleton& render = *reinterpret_cast<RenderSingleton*>(gSingleton.bytes);
    const Writer lean = img.at(kSingleton + 0x2B68), depths = img.at(kSingleton + 0x2C10);
    floats(lean, 0, render.m2B68, 3);
    floats(lean, 0xC, render.m2B74, 3);
    lean.u32(0x18, render.m2B80);
    floats(lean, 0x1C, render.m2B84, 9);
    depths.f32(0, render.m2C10);
    depths.f32(4, render.m2C14);
    depths.bytes(8, render.m2C18, 8);
    if (albw::sound::SoundSystem::sInstance == reinterpret_cast<albw::sound::SoundSystem*>(gSound.bytes)) {
        const auto& ears = *reinterpret_cast<albw::sound::Part1064F8*>(gEars.bytes);
        const auto& engine = *reinterpret_cast<albw::sound::Part109D78*>(gEngine.bytes);
        const Writer e = img.at(kEars + 0x2C), l = img.at(kListener), n = img.at(kEngine + 0x20);
        clear(e, 0x78);
        floats(e, 0, ears.matrix, 12);
        floats(e, 0x30, ears.m5C, 12);
        floats(e, 0x64, ears.m90, 4);
        e.u8(0x74, ears.mA0);
        e.u8(0x75, ears.mA1);
        e.u8(0x76, ears.mA2);
        clear(l, 0x64);
        floats(l, 0, gListener.m00, 18);
        l.u8(0x60, gListener.m60);
        n.f32(0, engine.m20);
        n.f32(4, engine.m24);
    }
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
CameraState& slotView(uint32_t i) { return *theStates().slots[i].view(); }
FollowView& first() { return static_cast<FollowView&>(slotView(0)); }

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
    if (name == "view" || name == "row" || name == "shakes" || name == "states" || name == "buffer" || name == "vrow") {   // only ever to none
        if (name == "view")
            c.view = nullptr;
        else if (name == "row")
            c.row = nullptr;
        else if (name == "vrow")
            c.view->row = nullptr;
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
        {"look", into(c.view->lookAt.view[0])}, {"id", into(s.nextId)}, {"start", into(s.views.start)}, {"poses", into(s.poseRing.count)}, {"vectors", into(s.lookRing.count)}, {"posesat", into(s.poseRing.start)}, {"vectorsat", into(s.lookRing.start)},
        {"count", into(s.views.count)}, {"ef8", into(s.mEF8)}, {"m99", into(c.m99)}, {"m9c", into(c.m9C)}, {"m108", into(f.m108)}, {"m1bc", into(f.m1BC)},
        {"pitch", into(f.pitch)}, {"yaw", into(f.yaw)}, {"flat", into(f.flat)}, {"m22", into(f.m22)}, {"height", into(f.height)},
        {"now0", into(f.lead.now[0])}, {"now1", into(f.lead.now[1])}, {"now2", into(f.lead.now[2])}, {"m58", into(f.lead.m14)},
        {"room", into(f.lead.room)}, {"in0", into(f.lead.m28[0])}, {"in1", into(f.lead.m28[1])}, {"in2", into(f.lead.m28[2])},
        {"too0", into(f.lead.m34[0])}, {"too1", into(f.lead.m34[1])}, {"too2", into(f.lead.m34[2])}, {"lim0", into(f.lead.limit[0])},
        {"lim1", into(f.lead.limit[1])}, {"lim2", into(f.lead.limit[2])}, {"m104", into(f.m104)}, {"step", into(f.heightStep)},
        {"from", into(f.heightFrom)}, {"steps", into(f.heightSteps)}, {"too", into(f.cameraToo)}, {"m137", into(f.m137)},
        {"held0", into(f.held[0])}, {"held2", into(f.held[2])}, {"above", into(f.aboveTarget)}, {"m250", into(f.m250)}, {"m264", [&f](uint32_t v) { f.tower = v ? &followTower() : nullptr; }},
        {"moved0", into(f.moved[0])}, {"m29e", into(f.m29E)}, {"m2a0", into(f.m2A0)}, {"m2a1", into(f.m2A1)}, {"m2c8", into(f.m2C8)},
        {"m34", into(f.m34)}, {"m38", into(f.m38)}, {"m3c", into(f.m3C)}, {"m40", into(f.m40)}, {"m54", into(f.lead.m10)},
        {"m135", into(f.m135)}, {"m136", into(f.m136)}, {"m148", into(f.m148)}, {"m164", into(f.m164)}, {"m228", into(f.m228)},
        {"m22a", into(f.m22A)}, {"m248", into(f.m248)}, {"m254", into(f.m254)}, {"m25c", into(f.turnShare)}, {"m29c", into(f.m29C)},
        {"m29d", into(f.m29D)}, {"m2b0", into(f.m2B0)}, {"m2b4", into(f.m2B4)}, {"m2b8", into(f.m2B8)}};
    CameraView& w = *c.view;
    const std::map<std::string, Setter> more = {
        {"m8c", into(c.m8C)}, {"m90", into(c.m90)}, {"m96", into(c.m96)}, {"mode", into(w.m108)}, {"keep", into(w.keep)},
        {"started", into(w.started)}, {"m1dc", into(w.m1DC)}, {"m1e0", into(w.m1E0)}, {"vflat", into(w.flat)}, {"vfov", into(w.fov)},
        {"left", into(s.fromLeft)}, {"running", into(w.shakes->running)}, {"frames", into(w.shakes->upDown.length)},
        {"lastlook0", into(w.fromLook.depth)}, {"lastlook1", into(w.fromLook.strength)}, {"lastlook2", into(w.fromLook.m08)},
        {"used0", into(w.used.depth)}, {"used1", into(w.used.strength)}, {"used2", into(w.used.m08)},
        {"wanted0", into(w.wanted.depth)}, {"wanted1", into(w.wanted.strength)}, {"wanted2", into(w.wanted.m08)}};
    fields.insert(more.begin(), more.end());
    const auto three = [&](const std::string& of, float* at, int from) {
        for (int i = 0; i < 3; ++i)
            fields.insert({of + std::to_string(from + i), into(at[i])});
    };
    three("pose", w.pose.eye, 0);
    three("pose", w.pose.target, 3);
    fields.insert({"pose6", into(w.pose.fov)});
    three("last", w.from.eye, 0);
    three("last", w.from.target, 3);
    fields.insert({"last6", into(w.from.fov)});
    three("eye", w.poseEye, 0);
    three("target", w.poseTarget, 0);
    three("back", s.from, 0);
    three("from", f.m14C, 0);
    three("seen", f.m158, 0);
    three("tower", f.m23C, 0);
    three("heldfrom", f.m2A4, 0);
    fields.at(name)(v);
}

void link(const std::vector<std::string>& w) {
    if (!w.empty() && w[0] == "no") {
        const std::map<std::string, std::function<void()>> parts = {
            {"link", [] { Link::sInstance = nullptr; }}, {"part18", [] { gLink.m18 = nullptr; }}, {"part28", [] { gLink.m28 = nullptr; }},
            {"player", [] { gLink.m10 = nullptr; }}, {"part5fc", [] { gPlayer->m5FC = nullptr; }}, {"part604", [] { gPlayer->m604 = nullptr; }},
            {"part614", [] { gPlayer->m614 = nullptr; }}, {"part618", [] { gPlayer->m618 = nullptr; }}};
        parts.at(w.at(1))();
        return;
    }
    renew(gLink);
    gPlayer.renew();
    renew(gPart18);
    gPart28 = {};
    gPart5FC.clear();
    renew(gPart604);
    gPart614.renew();
    gPart618.clear();
    Link::sInstance = &gLink;
    gLink.m10 = &gPlayer.get();
    gLink.m18 = &gPart18;
    gLink.m28 = &gPart28;
    gPlayer->m5FC = &gPart5FC.get();
    gPlayer->m604 = &gPart604;
    gPlayer->m614 = &gPart614.get();
    gPlayer->m618 = &gPart618.get();
    std::map<std::string, Setter> fields = {
        {"flat", into(gPart28.m04)}, {"fx", into(gPart28.m08[0])}, {"fz", into(gPart28.m08[2])}, {"own", into(gPlayer->m5AC.m04)},
        {"p24", into(gPart5FC->m24)}, {"p2c", into(gPart5FC->m2C)}, {"t5c", into(gPart604.m5C)}, {"t324", into(gPart604.ground.flags)},
        {"t328", into(gPart604.ground.m04)}, {"kind", into(gPart614->current)}, {"z2c", into(gPart618->m2C)}, {"px", into(gPart618->place[0])},
        {"py", into(gPart618->place[1])}, {"pz", into(gPart618->place[2])}, {"a3dc", into(gPlayer->m3DC[0])}, {"a3e4", into(gPlayer->m3DC[2])},
        {"way", into(gPlayer->m3E8)}, {"v0", into(gPart18.m4E4[0])}, {"v1", into(gPart18.m4E4[1])}, {"v2", into(gPart18.m4E4[2])}};
    for (const std::string& field : w) {
        const size_t eq = field.find('=');
        fields.at(field.substr(0, eq))(uint32_t(std::stoul(field.substr(eq + 1), nullptr, 16)));
    }
}

// A view that tells what is asked of it.
struct StandIn final : FollowView {
    using FollowView::FollowView;
    void told(const char* what) const { gLog += (gLog.empty() ? "" : " ") + std::string(what) + hex(slotOf(theStates(), this)); }
    void step(CameraPose& pose, const albw::CameraSubject& subject) override {
        told("step");
        gLog += ":" + hex(subject.way) + "," + hex(albw_f32_bits(fromShare));
        if (gLast)
            theStates().current = nullptr;
        else if (!gPoses.empty()) {
            pose = gPoses.front();
            gPoses.erase(gPoses.begin());
        }
        gLast = false;
    }
    void leave() override {
        told("leave");
        if (!gTaken.empty()) {
            theStates().views.count -= gTaken.front();
            gTaken.erase(gTaken.begin());
        }
    }
    void resume() override { told("resume"); }
    float ownDistance() const override { return m1BC; }
};
static_assert(sizeof(StandIn) == sizeof(FollowView), "it goes in a view's place");

bool standsIn(const FollowView& f) { return dynamic_cast<const StandIn*>(&f) != nullptr; }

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

std::vector<uint8_t> followViewBytes(const CameraStates& s, const FollowView& f, const CameraPose& at) {
    BlockImage img;
    const uint32_t start = slotAddress(s, &f);
    const Writer w = img.at(start);
    clear(w, kSlotSize + 0x1C);
    follow(w, f);
    pose(w.sub(kSlotSize), at);
    std::ostringstream out;
    img.print(out);
    const std::string text = out.str();   // "B<address>:<bytes>:<marks>"
    std::vector<uint8_t> bytes;
    for (size_t i = text.find(':') + 1; bytes.size() < kSlotSize + 0x1C; i += 2)
        bytes.push_back(uint8_t(std::stoul(text.substr(i, 2), nullptr, 16)));
    return bytes;
}

bool playCameraOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    static const char* const kOps[] = {"pvscreen", "pvrender", "pvrow",  "pvlink", "pvtell", "pvmake", "pvagain", "pvdrop",   "pvput",
                                       "pvback",   "pvplace",  "pvkind", "pvgo",   "pvreset", "pvflat", "pvhold",  "pvlead",   "pveye",
                                       "pvmore",   "pvshow",   "pvaround", "pvnear", "pvangle", "pvstack", "pvfull", "pvwatch",
                                       "pvstep",   "pvplaced", "pvcurrent", "pvstand", "pvpose", "pvshake", "pvfader", "pvsound",
                                       "pvlean",   "pvhear",   "pvtan",  "pvis",   "pvlook", "pvasked", "pvlookon", "pvaway",  "pvresume", "pvall",  "pvhandle"};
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
        const uint32_t v[] = {s.m00, s.place == gPart618->place ? kPart618 + 0x14 : 0, albw_f32_bits(s.m08), s.way, albw_f32_bits(s.m10[0]),
                              albw_f32_bits(s.m10[1]), albw_f32_bits(s.m10[2]), s.m1C, s.m1E, s.m20 == &gPlayer->m5AC ? kPlayer + 0x5AC : 0,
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
    } else if (op == "pvstep") {
        for (size_t i = 0; i + 1 < w.size(); i += 2)
            put(w[i], x(i + 1));
        gLog.clear();
        PlayCamera::sInstance->step();
        shown();
        answer = gLog.empty() ? "-" : gLog;
    } else if (op == "pvplaced") {
        const float at[3] = {f(1), f(2), f(3)};
        const albw::PlacedLook seen{f(4), x(5), x(6), f(7), {f(8), f(9), int32_t(x(10))}, {f(11), f(12), f(13)}, 0, 0};
        float depth = 0.0f;
        auto* const p = new (static_cast<void*>(theStates().slots[x(0)].bytes)) PlacedView(int32_t(x(0)), at, {}, depth, 0, 0.0f, 0.0f);
        p->seen = seen;
        p->pitch = seen.pitch;
        p->yaw = seen.yaw;
        theStates().current = p;
    } else if (op == "pvlook" || op == "pvasked" || op == "pvlookon") {
        const size_t from = op == "pvlookon" ? 1 : 6;
        const float at[3] = {f(from), f(from + 1), f(from + 2)};
        const size_t k = from + 3;
        const albw::PlacedLook look{f(k), x(k + 1), x(k + 2), f(k + 3), {f(k + 4), f(k + 5), int32_t(x(k + 6))},
                                    {f(k + 7), f(k + 8), f(k + 9)}, uint16_t(x(k + 10)), uint16_t(x(k + 10) >> 16)};
        int32_t& handle = gHandles[x(0)];
        bool done;
        if (op == "pvlook") {
            const float limits[3] = {f(3), f(4), f(5)};
            done = theView().lookTo(handle, at, look, int32_t(x(1)), int32_t(x(2)), limits);
        } else if (op == "pvasked") {   // as Link's states ask, which hear nothing back
            const float limits[3] = {f(3), f(4), f(5)};
            albw::player::StateMachineHost& host = albw::player::gameHost();
            albw::ViewHandle asked;
            asked.id = handle;
            host.call120FBC(host.object708998()->view, &asked, at, &look, x(1), x(2), limits);
            handle = asked.id;
            done = false;
        } else {
            done = theView().lookOn(handle, at, look);
        }
        shown();
        answer = std::string(done ? "1," : "0,") + hex(uint32_t(handle));
    } else if (op == "pvaway") {
        int32_t& handle = gHandles[x(0)];
        gLog.clear();
        const bool done = theView().lookAway(handle, int32_t(x(1)), int32_t(x(2)));
        if (w.size() < 4)
            shown();
        answer = std::string(done ? "1," : "0,") + hex(uint32_t(handle)) + ";" + gLog;
    } else if (op == "pvresume") {
        albw::FollowView& view = first();
        PlayCamera* const made = PlayCamera::sInstance;
        PlayCamera::sInstance = w.empty() ? made : nullptr;
        view.resume();
        PlayCamera::sInstance = made;
        shown();
    } else if (op == "pvall") {
        shown();
    } else if (op == "pvhandle") {
        gHandles[x(0)] = int32_t(x(1));
    } else if (op == "pvcurrent") {
        theStates().current = w.at(0) == "none" ? nullptr : &slotView(x(0));
    } else if (op == "pvstand") {
        const StandIn like(0, 0);   // the view there keeps all it holds and takes the stand-in's table, as on the other side
        std::memcpy(theStates().slots[x(0)].bytes, static_cast<const void*>(&like), sizeof(void*));
        gPoses.clear();
    } else if (op == "pvpose" && w.at(0) == "none") {
        gLast = true;
    } else if (op == "pvpose") {
        CameraPose p;
        for (size_t i = 0; i < 3; ++i) {
            p.eye[i] = f(i);
            p.target[i] = f(3 + i);
        }
        p.fov = f(6);
        gPoses.push_back(p);
    } else if (op == "pvshake") {
        albw::CameraShakes& s = *theView().shakes;
        const bool side = w.at(0) == "side";
        albw::FadingWave k;
        k.length = k.left = uint16_t(x(1));
        k.size = f(2);
        k.speed = f(3);
        k.cosine = uint8_t(x(4));
        k.delay = k.delayLeft = uint16_t(x(5));
        (side ? s.sideways : s.upDown) = k;
        s.running |= side ? 2 : 1;
    } else if (op == "pvfader") {
        FaderSet* const s = gFaders.clear();
        FaderSet::sInstance = w.at(0) == "none" ? nullptr : s;
        if (w[0] == "none")
            return true;
        for (auto*& t : s->tasks)
            t = gIdle.clear();
        sead::Task* const other = gNotIdle.clear();
        if (w[0] == "hole") {
            s->tasks[x(1)] = nullptr;
        } else {
            s->tasks[x(0)] = other;
            other->m1E9 = uint8_t(x(1));
            s->list.count = int32_t(x(2));
        }
    } else if (op == "pvsound") {
        albw::sound::SoundSystem* const s = gSound.clear();
        albw::sound::Part1064F8* const ears = gEars.clear();
        albw::sound::Part109D78* const engine = gEngine.clear();
        albw::sound::SoundSystem::sInstance = w.at(0) == "none" ? nullptr : s;
        new (&gListener) albw::sound::Params10C5EC();
        gListener.m60 = 0;
        if (w[0] == "none" || w[0] == "bare")
            return true;
        s->part34 = ears;
        ears->mA0 = uint8_t(x(0));
        gListener.m60 = uint8_t(x(1));
        ears->params = w.size() > 2 && w[2] == "noears" ? nullptr : &gListener;
        ears->part18 = w.size() > 2 && w[2] == "no18" ? nullptr : engine;
    } else if (op == "pvlean") {
        for (size_t i = 0; i < 12; ++i)
            theView().lookAt.view[i] = f(i);
        RenderSingleton::sInstance->leanTo(theView().lookAt);
        shown();
    } else if (op == "pvhear") {
        CameraView& v = theView();
        for (size_t i = 0; i < 3; ++i) {
            v.poseEye[i] = f(i);
            v.poseTarget[i] = f(3 + i);
        }
        v.fov = f(6);
        albw::sound::SoundSystem::sInstance->part34->hearFrom(v.poseEye, v.poseTarget, v.fov);
        shown();
    } else if (op == "pvtan") {
        answer = hex(albw_f32_bits(albw::angle_table_tangent(albw::gameTables().sinCos, x(0))));
    } else if (op == "pvis") {
        CameraState* const v = &slotView(x(0));
        const bool is = w.at(1) == "placed" ? dynamic_cast<PlacedView*>(v) != nullptr : w[1] == "follow" ? dynamic_cast<FollowView*>(v) != nullptr : true;
        answer = is ? "1" : "0";
    } else {   // 'pvstack'
        CameraStates& s = theStates();
        for (int i = 0; i < s.kMost; ++i)
            new (static_cast<void*>(s.slots[i].bytes)) StandIn(0, 0);
        const int32_t count = int32_t(x(0)), start = int32_t(x(1));
        s.views.start = start;
        s.views.count = count;
        s.poseRing.count = int32_t(x(2));
        s.lookRing.count = int32_t(x(3));
        const bool none = w.size() > 4 && w[4] == "none";
        s.current = count && !none ? s.slots[(start + count - 1) % s.kMost].view() : nullptr;
        gLog.clear();
        gTaken.clear();
        for (size_t i = 4; i < w.size() && !none; ++i)
            gTaken.push_back(int32_t(x(i)));
        s.leaveAll();
        answer = gLog + ";" + hex(uint32_t(s.views.count)) + "," + (s.current ? hex(slotOf(s, s.current)) : "-") + "," +
                 hex(uint32_t(s.poseRing.count)) + "," + hex(uint32_t(s.lookRing.count));
    }
    return true;
}

}  // namespace objtest
