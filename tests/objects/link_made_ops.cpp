// Our side of link_made_read.py's operation, run from startup_cli.cpp.
#include "link_made_ops.h"

#include <cstdlib>
#include <cstring>
#include <new>
#include <sstream>
#include <variant>

#include "course_ops.h"
#include "game/actor/actor_profile.h"
#include "game/actor/actor_shadow.h"
#include "game/app/game_input.h"
#include "game/common/way_in_event.h"
#include "game/common/world_objects.h"
#include "game/effect/effect_links.h"
#include "game/effect/sound_links.h"
#include "game/common/object_0070a500.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/shadow_shapes.h"
#include "game/player/effect_slots.h"
#include "game/player/hit_receiver.h"
#include "game/player/link_models.h"
#include "game/player/player.h"
#include "game/player/player_host.h"
#include "game/player/player_model.h"
#include "game/player/player_parts.h"
#include "game/player/state_machine.h"
#include "game/sound/actor_sounds.h"
#include "game/sound/sound_system.h"
#include "hit_ops.h"
#include "life_ops.h"
#include "made_player.h"
#include "link_body_ops.h"
#include "link_events_ops.h"
#include "link_move_ops.h"
#include "sound_image.h"

namespace objtest {

namespace {

using namespace albw::player;
using albw::ActorShadow;
using albw::Object00706E20;
using albw::Object00711010;
using albw::Object0070FB60;
using albw::display::ModelInstance;
using Writer = BlockImage::Writer;

std::string gLog;
Bare<albw::GameInput> gInput;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }
void log(const std::string& text) { gLog += (gLog.empty() ? "" : " ") + text; }

Writer cleared(const Writer& w, uint32_t size) {
    const std::vector<uint8_t> zeros(size);
    w.bytes(0, zeros.data(), size);
    return w;
}
void floats(const Writer& w, uint32_t at, const float* from, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i)
        w.f32(at + 4 * i, from[i]);
}

// A frame of his machine, answered: what it calls is not ported.
void step(StateMachine& machine, HitReceiver* hits, uint32_t busy) {
    log("2927a0," + hex(a3(&machine)) + "," + hex(a3(hits)) + "," + hex(busy) + "," + hex(uint16_t(machine.slot ? machine.action().request : 0)));
}

void items(const Writer& w, const PlayerItems& p, uint32_t player) {
    w.u32(0x00, p.m00 ? player : 0);
    for (uint32_t i = 0; i < 5; ++i) {
        w.u32(0x04 + 4 * i, p.m04[i]);
        w.u32(0xDC + 4 * i, p.mDC[i]);
    }
    w.u32(0x18, p.m18);
    w.u8(0x20, p.m20);
    w.u8(0x21, p.m21);
    w.u8(0x24, p.m24);
    w.u8(0x25, p.m25);
    for (uint32_t i = 0; i < uint32_t(p.kItems); ++i)
        w.u32(0x28 + 4 * i, uint32_t(p.m28[i]));
    w.u16(0xF0, p.mF0);
    w.u32(0xF4, p.mF4);
    w.bytes(0xF8, p.mF8, sizeof p.mF8);
    w.u16(0x102, p.m102);
    w.u32(0x104, p.m104);
    w.u32(0x108, p.m108);
    w.bytes(0x10C, p.m10C, sizeof p.m10C);
    w.bytes(0x14C, p.m14C, sizeof p.m14C);
}

void contacts(BlockImage& img, const PlayerContacts& c) {
    const Writer w = cleared(img.block(&c), c.k3dsSize);
    for (uint32_t i = 0; i < 2; ++i) {
        sound_image::listImpl(img, w, 0x08 + 0x10 * i, c.lists08[i]);
        w.u32(0x14 + 0x10 * i, 0x70 + 8 * i);   // where the nodes are in what the list holds, once anything is
    }
    floats(w, 0x30, c.m30, 3);
    floats(w, 0x54, c.m54, 3);
    floats(w, 0x7C, c.m7C, 3);
    floats(w, 0x88, c.m88, 3);
    floats(w, 0x94, c.m94, 3);
    w.f32(0xA0, c.mA0);
    for (const auto& [l, at] : {std::pair<const PlayerContacts::List*, uint32_t>{&c.mA4, 0xA4}, {&c.m1DF0, 0x1DF0}}) {
        w.u32(at, uint32_t(l->count));
        w.u32(at + 4, uint32_t(l->room));
        w.u32(at + 8, l->data == l->items ? w.address() + at + 0xC : 0);
        for (uint32_t i = 0; i < uint32_t(PlayerContacts::kMost); ++i) {
            const Writer o = w.sub(at + 0xC + 0x9C * i);
            floats(o, 0x6C, l->items[i].m6C, 5);
            o.u8(0x90, l->items[i].m90);
            o.u8(0x91, l->items[i].m91);
            o.u8(0x92, l->items[i].m92);
        }
    }
    w.u32(0x3B3C, c.m3B3C);
    floats(w, 0x3B40, c.m3B40, 3);
    floats(w, 0x3B4C, c.m3B4C, 3);
    floats(w, 0x3B58, c.m3B58, 3);
    floats(w, 0x3B64, c.m3B64, 3);
    floats(w, 0x3B70, c.m3B70, 3);
    floats(w, 0x3B7C, c.m3B7C, 3);
    floats(w, 0x3B88, c.m3B88, 3);
    floats(w, 0x3B94, c.m3B94, 3);
    w.u32(0x3BA4, c.m3BA4);
    w.u32(0x3BA8, uint32_t(c.m3BA8));
    w.u16(0x3BAC, c.m3BAC);
    w.u8(0x3BAE, c.m3BAE);
    w.u32(0x3BB4, uint32_t(c.m3BB4.ptrNum));
    w.u32(0x3BB8, uint32_t(c.m3BB4.ptrNumMax));
    w.u32(0x3BBC, c.m3BB4.ptrs == c.m3BC0 ? w.address() + 0x3BC0 : 0);
    w.u8(0x3DC0, c.m3DC0);
    w.u8(0x3DC1, c.m3DC1);
}

void smallParts(BlockImage& img, const Player& p) {
    const uint32_t him = a3(&p);
    if (const PlayerPart5F8* const o = p.m5F8) {
        const Writer w = cleared(img.block(o), o->k3dsSize);
        sound_image::disposer(w, 0x006DD688, *o);
        w.f32(0x10, o->m10);
        w.f32(0x14, o->m14);
        w.u32(0x18, o->m18);
        w.u32(0x1C, o->m1C);
        w.u32(0x20, o->m20);
        w.f32(0x24, o->m24);
        w.f32(0x28, o->m28);
        w.f32(0x2C, o->m2C);
        floats(w, 0x30, o->m30, 2);
        w.u8(0x38, o->m38);
        w.u8(0x39, o->m39);
    }
    if (const PlayerPart5FC* const o = p.m5FC) {
        const Writer w = cleared(img.block(o), o->k3dsSize);
        sound_image::disposer(w, 0x006E0744, *o);
        w.u32(0x10, o->player == &p ? him : 0);
        w.u32(0x14, o->input && o->input == gameSlotHost().inputPart340() ? 1 : 0);
        w.u32(0x18, o->m18);
        w.u32(0x1C, o->m1C);
        w.u32(0x20, o->m20);
        w.f32(0x24, o->m24);
        w.f32(0x28, o->m28);
        w.u32(0x2C, o->m2C);
        w.f32(0x30, o->m30);
        w.f32(0x34, o->m34);
    }
    if (p.m604)
        linkMoveImage(img, *p.m604, p, {him, a3(p.m5F4), a3(p.m5FC)});
    if (const PlayerPart610* const o = p.m610) {
        const Writer w = cleared(img.block(o), o->k3dsSize);
        w.u32(0x00, 0x006E6DA8);
        w.u32(0x04, o->m04);
        w.u32(0x08, o->m08);
        w.u32(0x0C, o->m0C);
        w.u8(0x10, o->m10);
        w.u32(0x14, o->m14);
        w.u32(0x18, o->m18 ? 1 : 0);
        w.u32(0x1C, o->player == &p ? him : 0);
    }
    if (const PlayerPart618* const o = p.m618) {
        const Writer w = cleared(img.block(o), o->k3dsSize);
        sound_image::disposer(w, 0x006DD678, *o);
        w.u32(0x10, a3(o->part));
        floats(w, 0x14, o->place, 3);
        floats(w, 0x20, o->m20, 3);
        w.u8(0x2C, o->m2C);
        w.u8(0x2D, o->m2D);
        w.u32(0x30, o->m30);
    }
    if (const SlitImage* const o = p.m61C) {
        const Writer w = cleared(img.block(o), o->k3dsSize);
        w.u32(0x00, o->state.count);
        w.u8(0x04, uint8_t(o->state.current));
        w.u8(0x05, uint8_t(o->state.previous));
        w.u8(0x06, o->state.stateCount);
        w.u32(0x08, uint32_t(o->state.nameNum));
        w.u32(0x0C, o->state.names ? a3(o->state.names) + 8 : 0);   // past the array's count
        w.u32(0x14, o->state.owner == o ? w.address() : 0);
        w.u32(0x18, a3(o->state.enter));
        w.u32(0x1C, o->state.execute == o->state.enter + o->state.stateCount ? a3(o->state.enter) + 8 * o->state.stateCount : 0);
        w.u32(0x20, a3(o->state.exit));
        w.u32(0x24, a3(dynamic_cast<const void*>(o->set)));
        w.u32(0x28, a3(o->anim));
        w.u32(0x2C, o->frame);
        w.u32(0x30, o->fadeFrames);
        w.f32(0x34, o->fadeStep);
        w.u8(0x38, o->m38);
    }
}

// The address of an entry of the effects' pool.
uint32_t entryAt(const albw::PoolEntry40* e) {
    if (!e)
        return 0;
    const albw::PoolEntry40* const all = albw::Object70A500::sInstance->pool40->entries;
    return a3(all) + 8 + 0x40 * uint32_t(e - all);   // past the array's count
}

// The sword's action, kind 2's own.
void sword(BlockImage& img, const Writer& w, const SwordAction& s) {
    w.u32(0x70, a3(s.sword));
    w.u8(0x74, uint8_t(s.m74));
    shapeImage(w.sub(0x78), s.shape);
    if (!s.shape.updated)
        for (uint32_t i = 0; i < 3; ++i)
            w.u32(0xD0 + 4 * i, 0);
    const Writer t = w.sub(0xE4);
    sound_image::disposer(t, 0x006ED898, s.target);
    t.u32(0x10, s.target.shape == &s.shape ? w.address() + 0x78 : 0);
    t.u32(0x14, s.target.number);
    t.u16(0x18, s.target.room);
    t.u32(0x1C, s.target.listener == &s.told ? w.address() + 0x1AC : 0);
    const albw::HitInfo& hit = s.target.hit;
    const uint8_t from20[] = {hit.m0, hit.m1, uint8_t(hit.kind), hit.m3};
    t.bytes(0x20, from20, 4);
    floats(t, 0x24, hit.way, 3);
    t.u16(0x30, hit.m10);
    t.u16(0x32, hit.groups);
    t.f32(0x34, hit.m14);
    t.f32(0x38, s.target.m38);
    t.f32(0x3C, s.target.m3C);
    listMember(img, t.sub(0x40), s.target.node, t.address());
    listMember(img, t.sub(0x50), s.target.node50, t.address());
    t.u8(0x60, s.target.m60);
    t.u8(0x61, s.target.on);
    w.f32(0x148, s.m148);
    w.f32(0x14C, s.m14C);
    w.u32(0x150, uint32_t(s.m150));
    const uint8_t from154[] = {s.m154, s.m155, s.m156, s.m157, s.m158};
    w.bytes(0x154, from154, 5);
    w.u32(0x15C, uint32_t(s.m15C));
    w.u32(0x160, uint32_t(s.m160));
    floats(w, 0x164, s.m164, 3);
    floats(w, 0x170, s.m170, 3);
    w.u32(0x17C, uint32_t(s.m17C));
    floats(w, 0x180, s.m180, 3);
    const std::pair<const albw::EffectPlayed*, uint32_t> played[] = {{&s.swing, 0x18C}, {&s.spin, 0x194}, {&s.charge, 0x19C}, {&s.charged, 0x1A4}};
    for (const auto& [e, at] : played) {
        w.u32(at, entryAt(e->entry));
        w.u32(at + 4, e->entry ? e->id : 0);
    }
    w.u32(0x1AC, 0x006F4A64);
    w.u32(0x1B0, s.told.object == &s ? w.address() : 0);
    w.u32(0x1B4, s.told.method == &SwordAction::touches ? 0x0031EBA0 : 0);
    w.u32(0x1BC, uint32_t(s.m1BC));
    floats(w, 0x1C0, s.m1C0, 2);
    w.f32(0x1C8, s.m1C8);
}

// The action of the state he is in, in its block: what every kind has, and what kinds 0, 2, 8, 14 and 20 have of their own.
void action(BlockImage& img, const StateMachine& m, const Player& p) {
    const Writer w = cleared(img.block(m.slot), 0x1CC);
    constexpr uint32_t kTables[25] = {0x006E3098, 0x006E4984, 0x006E0754, 0x006E30C8, 0x006E49B4, 0x006DA434, 0x006E3038, 0x006E4A14, 0x006DD7E0, 0x006DD6F0, 0x006E6D18, 0x006E58E0, 0x006E49E4,
                                      0x006E3068, 0x006E8964, 0x006E6D78, 0x006DD7B0, 0x006E5910, 0x006DD750, 0x006DA464, 0x006DD720, 0x006DD810, 0x006DD780, 0x006E6D48, 0x006D6870};
    const StateAction& a = const_cast<StateMachine&>(m).action();
    const uint32_t him = a3(&p);
    w.u32(0x00, kTables[m.slot->index() - 1]);
    w.bytes(0x08, a.params.bytes, sizeof a.params.bytes);
    w.u16(0x04, uint16_t(a.request));
    w.bytes(0x08, a.params.bytes, sizeof a.params.bytes);
    w.u32(0x28, a.player == &p ? him : 0);
    w.u32(0x2C, a.machine == &m ? a3(&m) : 0);
    const std::pair<bool, uint32_t> own[] = {{a.position == p.m3D0, 0x3D0}, {a.m34 == p.m3DC, 0x3DC}, {a.m38 == p.m59C, 0x59C},
                                             {a.angle == &p.m3E8, 0x3E8},   {a.m40 == &p.m5AC, 0x5AC}, {a.m44 == &p.m620, 0x620}};
    for (uint32_t i = 0; i < 6; ++i)
        w.u32(0x30 + 4 * i, own[i].first ? him + own[i].second : 0);
    w.u32(0x48, a3(a.m48));
    w.u32(0x4C, a3(a.model));
    w.u32(0x50, a3(a.m50));
    w.u32(0x54, a3(a.m54));
    w.u32(0x58, a.m58);
    w.u32(0x5C, a.m5C);
    w.f32(0x60, a.m60);
    if (const auto* const wait = std::get_if<WaitAction>(m.slot)) {
        w.u8(0x70, wait->m70);
        w.u8(0x71, wait->m71);
        w.u8(0x74, wait->m74);
        w.u32(0x78, uint32_t(wait->m78));
        w.u32(0x7C, wait->m7C);
        w.u32(0x80, wait->m80);
        w.u32(0x84, wait->m84);
        w.f32(0x88, wait->m88);
    } else if (const auto* const stage = std::get_if<StageAction>(m.slot)) {
        const StageAction& s = *stage;
        floats(w, 0x70, s.m70, 3);
        floats(w, 0x7C, s.m7C, 3);
        const uint8_t from88[] = {s.m88, s.m89, s.m8A, s.m8B, s.m8C};   // +0x8D is left as its room had it
        w.bytes(0x88, from88, 5);
        w.u32(0x90, a3(s.m90));
        w.u32(0x94, s.m94);
        const float fromA0[] = {s.mA0, s.mA4, s.mA8, s.mAC};
        floats(w, 0xA0, fromA0, 4);
        w.u32(0xB0, s.mB0);
        w.u8(0xB4, s.mB4);
        const uint8_t fromB8[] = {s.mB8, s.mB9, s.mBA, s.mBB};
        w.bytes(0xB8, fromB8, 4);
        w.u32(0xBC, s.mBC);
        floats(w, 0xC0, s.mC0, 3);
        floats(w, 0xCC, s.mCC, 3);
        w.u32(0xD8, s.mD8);
        w.u32(0xDC, s.mDC);
        const uint8_t fromE0[] = {s.mE0, s.mE1, s.mE2, 0, s.mE4};
        w.bytes(0xE0, fromE0, 5);
        w.u32(0xE8, s.mE8);
        w.u8(0xEC, s.mEC);
        w.u16(0xEE, s.mEE);
        w.u32(0xF0, s.mF0.id);
        w.u16(0xF6, s.mF0.frames);
    } else if (const auto* const scene = std::get_if<SceneAction>(m.slot)) {
        const SceneAction& s = *scene;
        w.u32(0x70, s.rail ? 1 : 0);   // no rail is found here
        const uint8_t from74[] = {s.m74, s.m75, s.m76, s.m77, s.m78};
        w.bytes(0x74, from74, 5);
        w.u32(0x7C, s.m7C);
        floats(w, 0x80, s.m80, 3);
        w.f32(0x8C, s.m8C);
        w.u32(0x90, s.actor);
        floats(w, 0x94, s.m94, 3);
        w.u32(0xA0, s.mA0);
        w.f32(0xA4, s.mA4);
        floats(w, 0xA8, s.mA8, 3);
        w.u32(0xB4, s.mB4);
        const Writer cover = w.sub(0xB8);
        const albw::ScreenCover& c = s.cover;
        sound_image::disposer(cover, 0x006E6DEC, c);
        cover.u16(0x10, c.m10);
        cover.u16(0x12, c.m12);
        cover.u16(0x14, c.m14);
        cover.u8(0x16, c.paused);
        cover.u8(0x17, c.m17);
        cover.f32(0x18, c.inStep);
        cover.f32(0x1C, c.outStep);
        floats(cover, 0x20, c.color, 4);
        cover.u32(0x30, c.node.prev ? 1 : 0);
        cover.u32(0x34, c.node.next ? 1 : 0);
        cover.u32(0x38, s.cover.machine == &m ? a3(&m) : 0);
        cover.u32(0x3C, s.cover.place ? 1 : 0);
        const uint8_t fromF8[] = {uint8_t(s.mF8), s.mF9, s.mFA, s.mFB, s.mFC, s.mFD};
        w.bytes(0xF8, fromF8, 6);
        floats(w, 0x100, s.m100, 3);
        floats(w, 0x10C, s.m10C, 3);
        floats(w, 0x118, s.m118, 3);
        w.u16(0x124, uint16_t(s.m124));
        w.u32(0x128, uint32_t(s.m128));
        w.u8(0x12C, s.m12C);
    } else if (const auto* const cuts = std::get_if<SwordAction>(m.slot)) {
        sword(img, w, *cuts);
    } else if (const auto* const swims = std::get_if<SwimAction>(m.slot)) {
        w.u32(0x70, uint32_t(swims->m70));
        w.u32(0x74, uint32_t(swims->m74));
        w.u8(0x78, swims->m78);
    }
}

void machine(BlockImage& img, const StateMachine& m, const Player& p) {
    const Writer w = cleared(img.block(&m), m.k3dsSize);
    const uint32_t him = a3(&p);
    sound_image::disposer(w, 0x006DA494, m);
    w.u32(0x10, m.player == &p ? him : 0);
    w.u32(0x14, a3(m.m14));
    w.u32(0x18, a3(m.model));
    w.u32(0x1C, a3(m.m1C));
    w.u8(0x20, m.m20);
    const uint32_t from24[] = {m.m24, m.m28, m.m2C, m.m30, m.m34, m.m38, uint32_t(m.m3C)};
    for (uint32_t i = 0; i < 7; ++i)
        w.u32(0x24 + 4 * i, from24[i]);
    w.u16(0x40, uint16_t(m.previous));
    w.u16(0x42, uint16_t(m.current));
    w.u32(0x44, m.frames);
    w.u32(0x48, a3(m.slot));
    w.u32(0x4C, m.m4C == &p ? him : 0);
    w.u32(0x50, m.m50 == &m ? w.address() : 0);
    w.u32(0x54, m.m54 == &p ? him : 0);
    w.u32(0x58, m.m58 == &p ? him : 0);
    w.u32(0x5C, m.m5C);
    for (uint32_t i = 0; i < 7; ++i)
        w.u32(0x60 + 4 * i, a3(m.parts[i]));
    linkEventsImage(img, m.parts);
    w.u8(0x7C, m.m7C);
    w.u8(0x7E, m.m7E);
    w.u8(0x7F, m.m7F);
    w.u8(0x80, m.m80);
    w.u8(0x84, m.m84);
    w.u32(0x88, m.m88);
    w.f32(0x8C, m.m8C);
    w.u32(0x90, m.m90);
    const uint8_t from94[] = {m.m94, m.m95, m.m96, m.m97};
    w.bytes(0x94, from94, 4);
    w.u32(0x98, m.m98 == &m ? w.address() : 0);
    w.f32(0x9C, m.m9C);
    w.f32(0xA0, m.mA0);
    w.u32(0xA4, m.mA4);
    w.u32(0xA8, m.mA8);
    w.f32(0xAC, m.mAC);
    w.u8(0xB0, m.mB0);
    w.f32(0xB4, m.mB4);
    w.f32(0xB8, m.mB8);
    w.bytes(0xBC, m.mBC, sizeof m.mBC);
    w.u32(0xD4, a3(m.mD4));
    for (const auto& [r, at] : {std::pair<const StateMachine::Record*, uint32_t>{&m.mD8, 0xD8}, {&m.m114, 0x114}}) {
        w.bytes(at, r->b, 4);
        floats(w, at + 4, r->f, 6);
        w.u32(at + 0x1C, r->m1C);
        w.u16(at + 0x20, uint16_t(r->m20));
        for (uint32_t i = 0; i < 3; ++i)
            w.u16(at + 0x22 + 2 * i, uint16_t(r->m22[i]));
        w.u32(at + 0x28, r->m28);
        w.f32(at + 0x38, r->m38);
    }
    w.u8(0x150, m.m150);
    w.u8(0x154, m.m154);
    w.u32(0x158, m.m158);
    w.u16(0x15C, m.m15C);
    w.u8(0x15E, m.m15E);
    w.u8(0x160, m.m160);
    w.u8(0x161, m.m161);
    w.u8(0x164, m.m164);
    w.u32(0x168, m.m168);
    w.u16(0x16C, m.m16C);
    w.u8(0x16E, m.m16E);
    floats(w, 0x170, m.m170, 3);
    if (m.slot)
        action(img, m, p);
}

// A slot's vtable and its size, by what it is.
std::pair<uint32_t, uint32_t> kindOf(const EffectSlot& s, uint32_t at) {
    constexpr uint32_t kJoints[] = {0x006E88C4, 0x006E8914, 0x006E7FC0, 0x006E495C, 0x006E7F98, 0x006E992C, 0x006E58B8,
                                    0x006EA6D8, 0x006E9DD4, 0x006EAA68, 0x006E88EC, 0x006E6CC8, 0x006E7F70};
    if (const auto* const j = dynamic_cast<const EffectSlotJoint*>(&s))
        return {kJoints[uint32_t(j->kind)], at == 0x670 || at == 0x674 ? 0x20 : 0x1C};
    if (dynamic_cast<const EffectSlot6E6CF0*>(&s))
        return {0x006E6CF0, 0x2C};
    if (dynamic_cast<const EffectSlot6E6CA0*>(&s))
        return {0x006E6CA0, 0x30};
    if (dynamic_cast<const EffectSlot6E893C*>(&s))
        return {0x006E893C, 0x20};
    if (dynamic_cast<const EffectSlot6E8F7C*>(&s))
        return {0x006E8F7C, 0x20};
    if (dynamic_cast<const EffectSlot6E9904*>(&s))
        return {0x006E9904, 0x20};
    if (dynamic_cast<const EffectSlot6E7FE8*>(&s))
        return {0x006E7FE8, 0x2C};
    if (dynamic_cast<const EffectSlotLamp*>(&s))
        return {0x006E9954, 0x60};
    if (dynamic_cast<const EffectSlotBottle*>(&s))
        return {0x006E7F48, 0x20};
    if (dynamic_cast<const EffectSlotPair*>(&s))
        return {0x006EA700, 0x20};
    if (dynamic_cast<const EffectSlotFade*>(&s))
        return {0x006E6C78, 0x2C};
    std::abort();
}

void slot(BlockImage& img, const EffectSlot& s, uint32_t at, const Player& p) {
    const auto [vtable, size] = kindOf(s, at);
    const Writer w = cleared(img.block(&s), size);
    w.u32(0x00, vtable);
    w.u32(0x04, instance3(s.set));
    w.u32(0x08, s.owner == &p.part40C ? a3(&p) + 0x40C : 0);
    for (uint32_t i = 0; i < 3; ++i)
        w.u32(0x0C + 4 * i, s.words[i]);
    w.u8(0x18, s.m18);
    const auto four = [&](ModelInstance* const* sets) {
        for (uint32_t i = 0; i < 4; ++i)
            w.u32(0x1C + 4 * i, instance3(sets[i]));
    };
    if (const auto* const j = dynamic_cast<const EffectSlotJoint*>(&s)) {
        if (size == 0x20)
            w.u8(0x1C, j->eaten);
    } else if (const auto* const sword = dynamic_cast<const EffectSlot6E6CF0*>(&s)) {
        four(sword->sets);
    } else if (const auto* const shield = dynamic_cast<const EffectSlot6E7FE8*>(&s)) {
        four(shield->sets);
    } else if (const auto* const b1 = dynamic_cast<const EffectSlot6E893C*>(&s)) {
        w.u32(0x1C, a3(b1->anim));
    } else if (const auto* const b2 = dynamic_cast<const EffectSlot6E9904*>(&s)) {
        w.u32(0x1C, a3(b2->anim));
    } else if (const auto* const bottle = dynamic_cast<const EffectSlotBottle*>(&s)) {
        w.u32(0x1C, a3(bottle->anim));
    } else if (const auto* const a = dynamic_cast<const EffectSlot6E6CA0*>(&s)) {
        w.u32(0x1C, a3(a->bow));
        w.u32(0x20, uint32_t(a->joint));
        floats(w, 0x24, a->where, 3);
    } else if (const auto* const h = dynamic_cast<const EffectSlot6E8F7C*>(&s)) {
        w.u32(0x1C, uint32_t(h->hook));
    } else if (const auto* const l = dynamic_cast<const EffectSlotLamp*>(&s)) {
        w.u32(0x1C, 0x006EF844);
        w.u32(0x20, l->callback.owner == l ? w.address() : 0);
        w.u32(0x24, uint32_t(l->callback.joint));
        w.u32(0x28, a3(l->anim));
        w.u8(0x2C, l->joint94);
        w.u32(0x30, uint32_t(l->joint));
        w.u32(0x34, uint32_t(l->angle[0]));
        w.u32(0x38, uint32_t(l->angle[1]));
        floats(w, 0x3C, l->pos, 3);
        floats(w, 0x48, l->last, 3);
        floats(w, 0x54, l->prev, 3);
    } else if (const auto* const two = dynamic_cast<const EffectSlotPair*>(&s)) {
        w.u8(0x1C, two->side);
    } else if (const auto* const f = dynamic_cast<const EffectSlotFade*>(&s)) {
        w.u8(0x1C, f->side);
        floats(w, 0x20, f->spring, 2);
        w.u32(0x28, uint32_t(f->frames));
    }
}

}  // namespace

// Which of the two lists of the shadows it is in, and where from the front.
std::string shadowPlace(const albw::display::Shadow* s) {
    const auto* const shapes = albw::display::ShadowShapes::sInstance;
    std::string out;
    for (const sead::OffsetList& list : shapes->lists) {
        uint32_t i = 0;
        out += "/" + hex(uint32_t(list.count));
        for (const sead::ListNode* n = list.front(); n != list.end(); n = n->next, ++i)
            if (s && n == &s->node)
                out += ":" + hex(i);
    }
    return out;
}

namespace {

void shadow(BlockImage& img, const ActorShadow& s, uint32_t actor) {
    const Writer w = cleared(img.block(&s), s.k3dsSize);
    w.u32(0x00, actor);
    floats(w, 0x04, s.offset, 3);
    floats(w, 0x10, s.scale, 3);
    w.u32(0x1C, a3(s.shadow));
    const albw::display::Shadow* const d = s.shadow;
    if (!d)
        return;
    const auto* const ac = dynamic_cast<const albw::display::ShadowAC*>(d);
    const Writer o = cleared(img.block(d), ac ? 0xAC : 0xA8);
    sound_image::disposer(o, ac ? 0x006E6310 : 0x006DBB28, *d);
    o.u8(0x18, d->shape);
    floats(o, 0x1C, d->boxMin, 3);
    floats(o, 0x28, d->boxMax, 3);
    floats(o, 0x34, d->matrix, 12);
    floats(o, 0x64, d->rotation, 9);
    floats(o, 0x88, d->position, 3);
    floats(o, 0x94, d->scale, 3);
    const uint8_t last[] = {d->moved, d->shown, uint8_t(d->kind), d->seen};
    o.bytes(0xA0, last, 4);
    o.u16(0xA4, d->wait);
    o.u8(0xA6, d->boxOld);
    o.u8(0xA7, d->boxed);
    if (ac)
        o.u32(0xA8, ac->mA8);
}

const HitReceiver* gLeft;   // of the Link who is gone
ActorShadow* gShadow;   // one made alone ('lk shape', 'lk row')

Object00711010& links() { return *Object00711010::sInstance; }

// What an operation finds missing.
void gone(const std::string& what) {
    Player* const p = links().m14;
    if (what == "links")
        Object00711010::sInstance = nullptr;
    else if (what == "models")
        links().models = nullptr;
    else if (what == "sound")
        albw::sound::SoundSystem::sInstance = nullptr;
    else if (what == "events")
        albw::Object0070B728::sInstance = nullptr;
    else if (what == "knows")
        Object0070FB60::sInstance = nullptr;
    else if (what == "shapes")
        albw::display::ShadowShapes::sInstance = nullptr;
    else if (what == "him")
        links().m14 = nullptr;
    else if (what == "machine")
        p->m614 = nullptr;
    else if (what == "action")
        p->m614->slot = nullptr;
    else if (what == "model")
        p->model = nullptr;
    else if (what == "instance")
        p->model->instance = nullptr;
    else if (what == "shadow")
        gShadow->shadow = nullptr;
    else
        std::abort();
}

albw::Placement gEntry;
albw::Actor* gOf;
Player* gPlayer;

// The object that knows Link (0x0070FB60), as what each of its words is of him.
std::string knows() {
    const Object0070FB60* const l = Object0070FB60::sInstance;
    if (!l)
        return "-";
    const Player* const p = l->m10;
    const uint32_t him = a3(p);
    std::string out = hex(a3(l)) + "," + hex(him) + "," + hex(a3(l->m14)) + "," + hex(a3(l->m18));
    const std::pair<bool, uint32_t> own[] = {{p && l->m1C == p->m3D0, 0x3D0}, {p && l->m20 == p->m3DC, 0x3DC}, {p && l->m24 == &p->m3E8, 0x3E8},
                                             {p && l->m28 == &p->m5AC, 0x5AC}, {p && l->m2C == &p->m620, 0x620}};
    for (const auto& [is, at] : own)
        out += "," + hex(is ? him + at : 0);
    return out;
}

std::string after() {
    const auto* const sound = albw::sound::SoundSystem::sInstance;
    std::string out = ";" + gLog + ";" + hex(a3(dynamic_cast<const void*>(links().m14))) + ";" + knows() + ";" + (sound ? hex(a3(sound->player)) + "," + hex(a3(sound->part34->player)) : "0") + ";" +
                      (Object0070FB60::sSingletonDisposer_ ? "1" : "0");
    if (albw::display::ShadowShapes::sInstance)
        out += ";" + shadowPlace(gShadow ? gShadow->shadow : gPlayer && gPlayer->m60C ? gPlayer->m60C->shadow : nullptr);
    if (gPlayer && gPlayer->model && gPlayer->model->instance)
        out += ";" + hex(gPlayer->model->instance->flags);
    if (gPlayer && gPlayer->effects.m24) {   // where his sounds are
        const albw::SoundLink& sounds = *gPlayer->effects.m24;
        out += ";" + hex(uint32_t(sounds.placeCount));
        for (int32_t i = 0; i < sounds.placeCount; ++i)
            out += "," + hex(uint32_t(sounds.places[i].call)) + ":" + hex(a3(sounds.places[i].place));
    }
    gLog.clear();
    return out;
}

// All that a call leaves: what life_run.py's comparison has, and the shadow made alone.
void more(BlockImage& img) {
    if (gLeft && !gPlayer)   // what others hit of him stays in the lists it is in when he goes: his heap goes with him
        for (const auto& [t, at] : {std::pair<const albw::CollisionTarget*, uint32_t>{&gLeft->target, 0x264}, {&gLeft->paintingTarget, 0x2C8}}) {
            img.name(&t->node, a3(gLeft) + at + 0x40, sound_image::kNodes);
            img.name(&t->node50, a3(gLeft) + at + 0x50, sound_image::kNodes);
        }
    // The two lists he joins, of others' objects
    if (const auto* const events = albw::Object0070B728::sInstance)
        img.name(&events->changed.slots.startEnd, a3(events) + 0x38, sound_image::kNodes);
    if (const auto* const parts = albw::Object70A500::sInstance)
        for (const sead::ListNode* n = parts->list.front();; n = n->next) {
            const auto* const e = n == parts->list.end() ? nullptr : static_cast<const sead::TListMember<albw::ActorEffects>*>(n)->data;
            if (!e) {
                img.name(n, a3(parts) + 0x3C, sound_image::kNodes);
                break;
            }
            if (!gPlayer || e != &gPlayer->effects)
                img.name(n, e->objectAddress3ds + 0x10, sound_image::kNodes);
        }
    // The sound system's sound objects, of which those he starts are in a list of his
    if (const auto* const sound = albw::sound::SoundSystem::sInstance; sound && sound->pool38) {
        using Object = albw::sound::Entry109994;
        const auto& all = sound->pool38->entries;
        for (int32_t i = 0; i < all.size(); ++i)
            img.name(&all.at(i)->node20, a3(all.work) + uint32_t(i) * Object::k3dsSize + 0x20, sound_image::kNodes);
    }
    if (gShadow)
        shadow(img, *gShadow, gShadow->actor ? 1 : 0);
}

void state(std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    blocks = lifeState();
    heaps.push_back(courseHeap());
    if (gPlayer && gPlayer->heap && gPlayer->heap != courseHeap())
        heaps.push_back(gPlayer->heap);
}

void answered(std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    answer += after();
    state(blocks, heaps);
}

}  // namespace

Player* linkMade() { return gPlayer; }

void linkMadeState(std::string& blocks, std::vector<const sead::Heap*>& heaps) { state(blocks, heaps); }
void shadowImage(BlockImage& img, const ActorShadow& s, uint32_t actor) { shadow(img, s, actor); }
std::string& linkMadeLog() { return gLog; }
void linkMadeAnswered(std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) { answered(answer, blocks, heaps); }

void linkImage(BlockImage& img, const Writer& w, const Player& p) {
    items(w.sub(0x40C), p.part40C, w.address());
    w.u8(0x598, p.m598);
    w.u8(0x599, p.m599);
    w.u8(0x59A, p.m59A);
    floats(w, 0x59C, p.m59C, 4);
    w.bytes(0x5AC, p.m5AC.m00, 4);
    w.f32(0x5B0, p.m5AC.m04);
    floats(w, 0x5B4, p.m5AC.m08, 3);
    w.u32(0x5C0, p.m5AC.m14);
    floats(w, 0x5C4, p.m5AC.m18, 3);
    floats(w, 0x5D0, p.m5AC.m24, 3);
    floats(w, 0x5DC, p.m5AC.m30, 3);
    floats(w, 0x5E8, p.m5AC.m3C, 3);
    const void* const parts[] = {p.m5F4, p.m5F8, p.m5FC, p.model, p.m604, p.m608, p.m60C, p.m610, p.m614, p.m618, p.m61C};
    for (uint32_t i = 0; i < 11; ++i)
        w.u32(0x5F4 + 4 * i, a3(parts[i]));
    const uint32_t numbers[] = {p.m620, p.m624, p.m628, p.m62C};
    for (uint32_t i = 0; i < 4; ++i)
        w.u32(0x620 + 4 * i, numbers[i]);
    for (uint32_t i = 0; i < uint32_t(p.kSlots); ++i) {
        w.u32(0x630 + 4 * i, a3(p.m630[i]));
        if (p.m630[i])
            slot(img, *p.m630[i], 0x630 + 4 * i, p);
    }
    for (uint32_t i = 0; i < 3; ++i) {
        const ButtonSlot& b = p.m694[i];
        const Writer o = w.sub(0x694 + 0xC * i);
        o.u32(0, b.player == &p ? w.address() : 0);
        const uint8_t bytes[] = {uint8_t(b.number), uint8_t(b.m05), b.m06, b.m07, b.m08, b.m09};
        o.bytes(4, bytes, 6);
    }
    const uint8_t from6B9[] = {p.m6B9, p.m6BA, p.m6BB, p.m6BC, p.m6BD, p.m6BE, p.m6BF, p.m6C0, p.m6C1, p.m6C2, p.m6C3, p.m6C4, p.m6C5, p.m6C6, p.m6C7, p.m6C8};
    w.bytes(0x6B9, from6B9, sizeof from6B9);
    w.f32(0x6CC, p.m6CC);
    w.f32(0x6D0, p.m6D0);
    w.u32(0x6D4, entryAt(p.splash.entry));
    w.u32(0x6D8, p.splash.entry ? p.splash.id : 0);   // with no entry the original leaves what its stack had
    w.u32(0x6DC, entryAt(p.run.entry));
    w.u32(0x6E0, p.run.entry ? p.run.id : 0);
    w.u32(0x6E4, p.m6E4.m00 ? 1 : 0);
    floats(w, 0x6E8, p.m6E4.m04, 3);
    for (uint32_t i = 0; i < 3; ++i)
        w.u32(0x6F4 + 4 * i, p.m6E4.m10[i]);
    w.f32(0x700, p.m6E4.m1C);
    w.u8(0x704, uint8_t(p.m6E4.m20));
    w.bytes(0x705, p.m6E4.m21, 6);
    w.u8(0x70B, p.m6E4.m27);
    floats(w, 0x70C, p.m70C, 3);
    w.f32(0x718, p.m718);
    w.u32(0x71C, p.m71C);
    w.f32(0x720, p.m720);
    w.f32(0x724, p.m724);

    if (p.m5F4)
        contacts(img, *p.m5F4);
    smallParts(img, p);
    if (p.model)
        linkModelImage(img, *p.model);
    if (p.m608)
        hitReceiverImage(img, *p.m608, p, w.address());
    if (p.m614)
        machine(img, *p.m614, p);
    if (p.m60C)
        shadow(img, *p.m60C, w.address());
}

bool linkMadeOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "lk")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const sead::ScopedCurrentHeapSetter current(courseHeap());
    answer = "-";
    if (verb == "on") {
        gPlayer = nullptr;
        gShadow = nullptr;
        gLeft = nullptr;
        gLog.clear();
        albw::GameInput::sInstance = &gInput.clear();
        gInput->random.init(0x12345678, 0x9ABCDEF0, 0x0FEDCBA9, 0x87654321);
        Object0070FB60::sInstance = nullptr;   // 'lvheaps' and the like give their own
        albw::gEffectLinkParts.joint = [](albw::display::ModelInstance& model, const sead::SafeString& name) { return model.joint(name); };   // the game's
        gPlayerParts.stepMachine = step;
        static const bool shown = (alsoImage(more), true);
        (void)shown;
        return true;
    }
    if (verb == "gone") {
        gone(w.at(0));
        return true;
    }
    if (verb == "room") {   // the current heap with a free block of this size and no other
        const uint32_t room = courseHeap()->getMaxAllocatableSize(4);
        if (room > x(0))
            sead::allocFromHeap(room - x(0), courseHeap(), 4, room - x(0));
        answer = hex(courseHeap()->getMaxAllocatableSize(4));
        return true;
    }
    if (verb == "place") {   // of the place he gives his sounds, the matrix
        const float* const at = gPlayer->m408->placeOf(w.at(0).c_str());
        for (int i = 0; at && i < 12; ++i)
            answer += "," + hex(albw_f32_bits(at[i]));
        return true;
    }
    if (verb == "set") {
        albw::ActorShadowRow& r = albw::actorProfile(x(0))->shadows[x(1)];
        r.shape = int16_t(x(2));
        r.kind = uint8_t(x(3));
        for (uint32_t i = 0; i < 6; ++i)
            (i < 3 ? r.scale[i] : r.offset[i - 3]) = albw_f32_from_bits(x(4 + i));
        return true;
    }
    if (verb == "rows") {
        answer.clear();
        for (uint32_t id = 0; id < albw::kActorIds; ++id) {
            answer += id ? "/" : "";
            for (const albw::ActorShadowRow& r : albw::actorProfile(id)->shadows) {
                uint8_t b[0x1C] = {uint8_t(r.shape), uint8_t(uint16_t(r.shape) >> 8), r.m02, r.kind};
                std::memcpy(b + 4, r.scale, 12);
                std::memcpy(b + 0x10, r.offset, 12);
                for (const uint8_t v : b) {
                    char two[4];
                    std::snprintf(two, sizeof two, "%02x", v);
                    answer += two;
                }
            }
        }
        return true;
    }
    if (verb == "make") {
        Object00711010::makeLink(Object00711010::sInstance);
        gPlayer = links().m14;
    } else if (verb == "alone") {   // his constructor and his kind's maker, with the test's entry
        gEntry = {};
        gEntry.profile = albw::actorProfile(32);
        gPlayer = static_cast<Player*>(Player::make(gEntry));
        if (gPlayer)
            addMade(gPlayer);
        answer = hex(a3(gPlayer));
    } else if (verb == "effects") {
        gPlayer->startEffects();
    } else if (verb == "leave") {
        Object00711010::leaveLink(Object00711010::sInstance);
    } else if (verb == "drop") {
        dropMade(gPlayer);
        auto* const actors = Object00706E20::sInstance;
        if (w.empty()) {   // out of the list of the new ones, as he goes
            actors->fresh.erase(&gPlayer->node);
            actors->begin[0] = nullptr;
        }
        gLeft = gPlayer->m608;
        gPlayer->~Player();
        gPlayer = nullptr;
    } else if (verb == "knows") {
        Object0070FB60::createInstance(w.empty() ? nullptr : courseHeap());
    } else if (verb == "button") {
        ButtonSlot b;
        b.setUp(nullptr, int8_t(x(0)));
        answer = hex(uint8_t(b.number)) + "," + hex(uint8_t(b.m05));
    } else if (verb == "shape" || verb == "row") {
        gOf = new albw::Actor;   // the test's own, apart from the heap
        for (float& s : gOf->record.scale)
            s = 2.0f;
        if (verb == "shape") {
            void* const block = sead::allocFromCurrentHeap(0x20, sizeof(ActorShadow));
            gShadow = new (block) ActorShadow(gOf, x(0));
        } else {
            gShadow = ActorShadow::make(*albw::actorProfile(x(0)), gOf, x(1));
        }
    } else if (verb == "still") {
        gShadow->shadow->moved = 0;
    } else if (verb == "size") {
        gShadow->giveSize();
    } else if (verb == "list") {
        gShadow->setKind(int32_t(x(0)));
    } else {
        std::abort();
    }
    answered(answer, blocks, heaps);
    return true;
}

}  // namespace objtest
