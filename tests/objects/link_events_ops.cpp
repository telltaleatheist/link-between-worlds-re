// Our side of the operations of tests/objects/link_events.py.
#include "link_events_ops.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <sstream>
#include <type_traits>

#include "block_image.h"
#include "course_ops.h"
#include "crt/arm_float.h"
#include "game/app/engine_singleton.h"
#include "game/common/actors.h"
#include "game/common/fader_set.h"
#include "game/common/not_ported.h"
#include "game/common/play_camera.h"
#include "game/effect/effect_holder.h"
#include "game/message/msg_mgr.h"
#include "game/player/player_events.h"
#include "game/sead/exp_heap.h"
#include "play_camera_ops.h"
#include "sound_image.h"

namespace objtest {

namespace {

using namespace albw;
using namespace albw::player;
using Event = Object0070B728Part44;
using Events = Object0070B728;
using W = BlockImage::Writer;
using sound_image::a3;
using sound_image::PmfName;

// link_events.py's addresses.
constexpr uint32_t kAt = 0x202F0000, kEvents = kAt + 0x200, kOthers = kAt + 0x400, kTold = kAt + 0x1500;
constexpr int kBase = 7;
constexpr uint32_t kSizes[8] = {0x108, 0xB0, 0x334, 0x10C, 0x84, 0x28C, 0x2F8, 0xAC};

// An object whose constructor needs what the tests do not have: its bytes, cleared.
template <class T>
struct Cleared {
    alignas(T) unsigned char bytes[sizeof(T)] = {};
    T* get() { return reinterpret_cast<T*>(bytes); }
};

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}

std::string gSaid;
void said(const std::string& line) { gSaid += (gSaid.empty() ? "" : " ") + line; }

struct Told final : sead::IDelegate {
    explicit Told(const char* name_) : name(name_) {}
    void invoke() override { said(name); }
    const char* name;
} gStart("start"), gOver("over");
uint32_t gAnswer = 0;
struct Checks final : sead::IDelegateR1<bool, const Actor&> {
    bool invoke(const Actor& actor) override {
        said("check:" + hex(actor.m2CC));
        return gAnswer != 0;
    }
} gCheck;

Events gEvents;
Event gOthers[16];
int gOtherCount = 0;
Cleared<effect::EffectHolder> gEffects;
Cleared<MsgMgr> gText;
Cleared<EngineSingleton> gEngine;
Cleared<FaderSet> gFaders;
Cleared<MsgMgr::Shown> gShownBytes;
MsgMgr::Shown& gShown = *gShownBytes.get();
void* gMade[8] = {};   // the machine's seven words, and the event of 'lebase'
bool gLive[8] = {};

Event* event(uint32_t i) {
    switch (i) {
    case 0: return static_cast<CameraEvent*>(gMade[0]);
    case 1: return static_cast<WaitEvent*>(gMade[1]);
    case 2: return static_cast<GoingDownEvent*>(gMade[2]);
    case 3: return static_cast<ItemGotEvent*>(gMade[3]);
    case 4: return static_cast<WayInEvent*>(gMade[4]);
    case 5: return static_cast<BellEvent*>(gMade[5]);
    case 6: return static_cast<NumberedTalkEvent*>(gMade[6]);
    default: return static_cast<ActorsEvent*>(gMade[7]);
    }
}

Talk* talkOf(uint32_t i) {
    if (i == 5)
        return &static_cast<BellEvent*>(gMade[5])->talk;
    return i == 2 || i == 6 ? &static_cast<OwnTalkEvent*>(event(i))->ownTalk : nullptr;
}

// Where ours stops in 'leupto': thrown out of the stop, so what was done before it can be looked at.
struct Stopped {
    uint32_t address;
};
uint32_t gUpTo = 0;

// --- what is compared ---

uint32_t eventAt(const Event* e) {
    if (e >= gOthers && e < gOthers + 16)
        return kOthers + 0x40 * uint32_t(e - gOthers);
    return e ? e->objectAddress3ds : 0;
}

std::string state() {
    std::string out = gSaid;
    if (Events::sInstance) {
        const auto list = [&](const sead::ListImpl& l, uint32_t head, auto at) {
            out += ";" + hex(uint32_t(l.count));
            for (const sead::ListNode* n = l.front(); n != l.end(); n = n->next)
                out += "," + hex(at(n));
            out += "," + hex(l.back() == l.end() ? head : at(l.back()));
        };
        for (uint32_t q = 0; q < 2; ++q)
            list(gEvents.queues[q], kEvents + 0x14 + 0x10 * q,
                 [&](const sead::ListNode* n) { return eventAt(static_cast<const sead::TListNode<Event>*>(n)->data) + 0x20 + 8 * q; });
        list(gEvents.changed.slots, kEvents + 0x38, [](const sead::ListNode* n) {
            return static_cast<const sead::TListMember<Events::Event::Slot>*>(n)->data->objectAddress3ds + 0x10;
        });
        out += ";" + hex(eventAt(gEvents.m44)) + "," + hex(gEvents.m10);
    }
    out += ";";
    if (const effect::EffectHolder* const fx = effect::EffectHolder::sInstance)
        for (int i = 0; i < 12; ++i)
            out += hex(fx->uses[i].flag);
    else
        out += "-";
    out += ";";
    if (MsgMgr::sInstance && MsgMgr::sInstance->m64) {
        uint32_t open = gShown.open == reinterpret_cast<Talk*>(&gOthers) ? kOthers : 0;
        for (uint32_t i : {2u, 5u, 6u})
            if (gMade[i] && gShown.open == talkOf(i))
                open = talkOf(i)->objectAddress3ds - 0xC;
        out += hex(open);
    } else {
        out += "-";
    }
    return out;
}

void look(W w, uint32_t off, const PlacedLook& l) { w.bytes(off, &l, sizeof l); }

template <class T, size_t N>
void floats(W w, uint32_t off, const T (&f)[N]) {
    for (uint32_t i = 0; i < N; ++i)
        w.f32(off + 4 * i, f[i]);
}

// The events' object whose lists they are in, and where the original has it.
const Events* gOf = &gEvents;
uint32_t gOfAt = kEvents;

// What is in every event. `whole`: what nothing has written is 0, as the heap's memory was; else it is left unmarked.
void baseImage(W w, uint32_t vtable, const Event& e) {
    sound_image::disposer(w, vtable, e);
    w.u8(0x10, e.m10);
    w.u8(0x11, e.m11);
    w.u8(0x12, e.m12);
    w.u8(0x13, uint8_t(e.m13));
    w.u32(0x14, !e.onStart ? 0 : kTold);
    w.u32(0x18, !e.onEnd ? 0 : kTold + 8);
    w.u32(0x1C, !e.onCheck ? 0 : kTold + 0x10);
    for (uint32_t q = 0; q < 2; ++q)
        for (uint32_t end = 0; end < 2; ++end) {
            const sead::ListNode* const n = end ? e.nodes[q].next : e.nodes[q].prev;
            const bool head = n == &gOf->queues[q].startEnd;
            w.u32(0x20 + 8 * q + 4 * end, !n ? 0 : head ? gOfAt + 0x14 + 0x10 * q : eventAt(static_cast<const sead::TListNode<Event>*>(n)->data) + 0x20 + 8 * q);
        }
}

void actorsImage(W w, uint32_t vtable, const ActorsEvent& e, bool whole) {
    baseImage(w, vtable, e);
    const uint32_t places = w.address() + 0x4C;
    const auto place = [&](const ActorsEvent::Listed* p) { return p ? places + 12 * uint32_t(p - e.storage) : 0; };
    const auto node = [&](const sead::ListNode* n) {
        return !n ? 0 : n == &e.list.startEnd ? w.address() + 0x34 : place(static_cast<const sead::TListNode<ActorsEvent::Listed>*>(n)->data) + 4;
    };
    w.u32(0x30, e.actor);
    w.u32(0x34, node(e.list.startEnd.prev));
    w.u32(0x38, node(e.list.startEnd.next));
    w.u32(0x3C, uint32_t(e.list.count));
    w.u32(0x40, place(e.free));
    w.u32(0x44, place(e.places));
    w.u32(0x48, uint32_t(e.capacity));
    for (uint32_t i = 0; i < ActorsEvent::kListed; ++i) {
        const ActorsEvent::Listed& p = e.storage[i];
        w.u32(0x4C + 12 * i, p.node.next ? p.number : place(p.nextFree));
        if (whole) {
            w.u32(0x50 + 12 * i, node(p.node.prev));
            w.u32(0x54 + 12 * i, node(p.node.next));
        }
    }
}

void viewImage(W w, uint32_t off, const ViewHandle& v) {
    w.u32(off, uint32_t(v.id));
    w.u16(off + 6, v.frames);
}

void cameraImage(W w, uint32_t vtable, const CameraEvent& e, bool whole) {
    actorsImage(w, vtable, e, whole);
    viewImage(w, 0xAC, e.view);
    if (whole)
        floats(w, 0xB4, e.place);
    look(w, 0xC0, e.look);
    w.u16(0xEC, e.frames);
    w.f32(0xF0, e.moveX);
    w.f32(0xF4, e.moveZ);
    w.u8(0xF8, e.ending);
    w.u8(0xF9, e.letViewGo);
    w.u8(0xFA, e.toLook);
    w.u8(0xFB, e.looksAtStart);
    floats(w, 0xFC, e.limits);
}

// A listener with its delegate inside: +0x18 to itself, and the list it is in, if any.
template <class T>
void slotImage(W w, const EventSlot<T>& s, uint32_t delegateVtable, uint32_t object, uint32_t method, uint32_t adjust) {
    sound_image::disposer(w, 0x006F54BC, s);
    for (uint32_t end = 0; end < 2; ++end) {
        const sead::ListNode* const n = end ? s.node.next : s.node.prev;
        const bool head = n == &gOf->changed.slots.startEnd;
        w.u32(0x10 + 4 * end, !n ? 0 : head ? gOfAt + 0x38 : static_cast<const sead::TListMember<Events::Event::Slot>*>(n)->data->objectAddress3ds + 0x10);
    }
    w.u32(0x18, s.node.data->objectAddress3ds);
    w.u32(0x1C, s.node.list == &gOf->changed.slots ? gOfAt + 0x38 : 0);
    w.u32(0x20, s.handler == &s.delegate ? w.address() + 0x24 : 0);
    w.u32(0x24, delegateVtable);
    w.u32(0x28, s.delegate.object ? object : 0);
    w.u32(0x2C, method);
    w.u32(0x30, adjust);
    w.u8(0x38, s.connected);
}

void talkImage(W w, const Talk& t, uint32_t onBranch, uint32_t onCall, bool whole) {
    w.u32(0, 0x006E861C);
    w.u32(4, 0);
    w.u32(8, t.fileEntries);
    sound_image::disposer(w.sub(0xC), 0x006E8674, t);
    for (uint32_t i = 0; i < 3; ++i)
        w.u32(0x1C + 4 * i, uint32_t(reinterpret_cast<uintptr_t>(t.m1C[i])));
    viewImage(w, 0x28, t.view);
    viewImage(w, 0x30, t.viewToo);
    if (whole)
        floats(w, 0x38, t.place);
    look(w, 0x44, t.look);
    w.u16(0x70, t.m70);
    w.f32(0x74, t.moveX);
    w.f32(0x78, t.moveZ);
    w.u16(0x7C, t.wait);
    w.u16(0x7E, t.m7E);
    w.u32(0x80, 0);
    w.f32(0x84, t.m84);
    w.u32(0x88, 0);
    if (whole)
        w.u32(0x8C, t.m8C);
    w.u8(0x90, t.m90);
    const W c = w.sub(0x94);
    sound_image::disposer(c, 0x006EC888, t.cover);
    c.u16(0x10, t.cover.m10);
    c.u16(0x12, t.cover.m12);
    c.u16(0x14, t.cover.m14);
    c.u8(0x16, t.cover.paused);
    c.u8(0x17, t.cover.m17);
    c.f32(0x18, t.cover.inStep);
    c.f32(0x1C, t.cover.outStep);
    floats(c, 0x20, t.cover.color);
    c.u32(0x30, 0);
    c.u32(0x34, 0);
    c.u8(0x38, t.cover.gone);
    c.u32(0x3C, 0);
    const uint8_t bytes[] = {t.mD4, t.mD5, t.mD6, t.untilEvent, t.eventSeen, t.ownsFile, t.mDA, t.mDB, t.mDC, t.mDD};
    w.bytes(0xD4, bytes, sizeof bytes);
    w.u32(0xE0, t.mE0);
    w.u32(0xE4, t.mE4);
    w.u32(0xE8, 0);
    w.u16(0xEC, t.first);
    w.u16(0xEE, t.now);
    w.u32(0xF0, 0);
    slotImage(w.sub(0xF4), t.slot, 0x006F7B24, w.address(), 0x3C, 1);   // its slot +0x3C, whatever its class
    w.u32(0x130, onBranch);
    w.u32(0x134, onCall);
    w.u8(0x138, t.m138);
    w.u32(0x13C, t.m13C);
    w.u16(0x140, t.m140);
    w.u8(0x142, t.m142);
    w.u8(0x144, t.m144);
    w.u8(0x145, uint8_t(t.answer));
    w.u8(0x146, t.m146);
}

// The machine's own 0x24 bytes; its three blocks too when it was just made.
template <class T, class F, class X, size_t N, size_t M>
void statesImage(BlockImage& img, W w, const StateMgr<T>& s, const PmfName<F> (&names)[N], const PmfName<X> (&exits)[M], bool whole) {
    if (!whole) {
        sound_image::stateMgr(img, w, s, names, exits);
        return;
    }
    w.u32(0, s.count);
    w.u8(4, uint8_t(s.current));
    w.u8(5, uint8_t(s.previous));
    w.u8(6, s.stateCount);
    w.u32(8, uint32_t(s.nameNum));
    w.u32(0xC, a3(s.names) + 8);
    w.u32(0x14, w.address() - (std::is_same<T, BellEvent>::value ? 0x250 : 0x108));
    w.u32(0x18, a3(s.enter));
    w.u32(0x1C, a3(s.enter) + 8u * s.stateCount);
    w.u32(0x20, a3(s.exit));
}

using B = BellEvent;
const PmfName<void (B::*)()> kBell[] = {
    {&B::executeWait, 0x0023004C},      {&B::enterUi, 0x0022FA14},   {&B::executeUi, 0x0022FFE0},   {&B::enterSwingBell, 0x0022FF04},
    {&B::executeSwingBell, 0x0022FE54}, {&B::enterWarp, 0x0022FD8C}, {&B::executeWarp, 0x00230050}, {&B::enterTakeOff, 0x0022FE74},
    {&B::executeTakeOff, 0x0022FAE8},   {&B::enterEnd, 0x00165E20},  {&B::executeEnd, 0x00230044},  {&B::enterMiss, 0x0022FD88},
    {&B::executeMiss, 0x00230048}};
const PmfName<void (B::*)(int32_t)> kBellExits[] = {{&B::exitWarp, 0x0022FD5C}};
using T4 = TalkEvent;
const PmfName<void (T4::*)()> kTalk[] = {{&T4::executeNormal, 0x002307DC}, {&T4::executeCameraMove, 0x002307E0}, {&T4::executeWait, 0x00230D78},
                                         {&T4::executePop, 0x00230D40}};
const PmfName<void (T4::*)(int32_t)> kTalkExits[] = {{nullptr, 0}};

// Which of the two delegates after +0x2D8 a talk's pointer is to.
void ownTalkImage(BlockImage& img, W w, uint32_t vtable, const OwnTalkEvent& e, const void* branch, const void* call, bool whole) {
    cameraImage(w, vtable, e, whole);
    img.name(static_cast<const TalkEvent*>(&e), w.address());
    statesImage(img, w.sub(0x108), e.states, kTalk, kTalkExits, whole);
    if (whole)
        w.u32(0x12C, e.wait);
    w.u8(0x130, e.m130);
    w.u8(0x131, e.m131);
    w.u32(0x134, e.number);
    w.u32(0x138, 0x006F5C98);
    w.u32(0x13C, w.address() + 0x144);
    w.u32(0x140, 0x40);
    w.u8(0x144, uint8_t(e.name.buffer[0]));
    w.u8(0x144 + 0x3F, uint8_t(e.name.buffer[0x3F]));
    talkImage(w.sub(0x184), e.ownTalk, e.ownTalk.onBranch == branch ? w.address() + 0x2D8 : 0, e.ownTalk.onCall == call ? w.address() + 0x2E8 : 0, whole);
}

template <class D>
void delegate(W w, uint32_t vtable, const D& d, const void* object, uint32_t at, uint32_t method) {
    w.u32(0, vtable);
    w.u32(4, d.object == object ? at : 0);
    w.u32(8, d.method ? method : 0);
    w.u32(0xC, 0);
}

void wayInImage(W w, const WayInEvent& e, bool whole) {
    baseImage(w, 0x006DE7F0, e);
    viewImage(w, 0x30, e.view);
    if (whole)
        floats(w, 0x38, e.place);
    look(w, 0x44, e.look);
    w.u32(0x70, uint32_t(e.room));
    w.u32(0x74, uint32_t(e.roomBefore));
    w.u32(0x78, uint32_t(e.frames));
    const uint8_t bytes[] = {e.m7C, e.ending, e.letViewGo, e.eyeViewsMade, e.m80};
    w.bytes(0x7C, bytes, sizeof bytes);
}

void image(BlockImage& img, uint32_t i, bool whole) {
    W w = img.block(gMade[i]);
    if (whole) {
        const std::vector<uint8_t> clear(kSizes[i], 0);
        w.bytes(0, clear.data(), kSizes[i]);
    }
    switch (i) {
    case 0:
        cameraImage(w, 0x006C88BC, *static_cast<const CameraEvent*>(event(0)), whole);
        break;
    case 1: {
        const auto& e = *static_cast<const WaitEvent*>(event(1));
        actorsImage(w, 0x006DE704, e, whole);
        w.u16(0xAC, e.frames);
        w.u8(0xAE, e.needsCamera);
        break;
    }
    case 2: {
        const auto& e = *static_cast<const GoingDownEvent*>(event(2));
        ownTalkImage(img, w, 0x006EE364, e, &e.onBranched, &e.onCalled, whole);
        const uint8_t bytes[] = {e.m2CC, e.m2CD, e.m2CE, e.m2CF};
        w.bytes(0x2CC, bytes, sizeof bytes);
        w.u32(0x2D0, e.m2D0);
        w.u8(0x2D4, e.m2D4);
        delegate(w.sub(0x2D8), 0x006F4E24, e.onBranched, &e, w.address(), 0x00502948);
        delegate(w.sub(0x2E8), 0x006F4CC8, e.onCalled, &e, w.address(), 0x005027FC);
        slotImage(w.sub(0x2F8), e.slot, 0x006F7BA8, w.address(), 0x00502B40, 0);
        break;
    }
    case 3: {
        const auto& e = *static_cast<const ItemGotEvent*>(event(3));
        cameraImage(w, 0x006CEE60, e, whole);
        w.u32(0x108, e.heap ? e.heap->objectAddress3ds : 0);
        break;
    }
    case 4:
        wayInImage(w, *static_cast<const WayInEvent*>(event(4)), whole);
        break;
    case 5: {
        const auto& e = *static_cast<const BellEvent*>(event(5));
        cameraImage(w, 0x006D3A4C, e, whole);
        img.name(&e, w.address());
        talkImage(w.sub(0x108), e.talk, 0, e.talk.onCall == &e.onCalled ? w.address() + 0x27C : 0, whole);
        statesImage(img, w.sub(0x250), e.states, kBell, kBellExits, whole);
        w.u8(0x274, e.m274);
        w.u8(0x275, e.m275);
        w.u8(0x276, e.m276);
        w.u32(0x278, e.irene);
        delegate(w.sub(0x27C), 0x006F47DC, e.onCalled, &e, w.address(), 0x0022FA4C);
        break;
    }
    case 6: {
        const auto& e = *static_cast<const NumberedTalkEvent*>(event(6));
        ownTalkImage(img, w, 0x006DE740, e, &e.onBranched, &e.onCalled, whole);
        w.u32(0x2CC, e.which);
        w.u32(0x2D0, e.m2D0);
        w.u8(0x2D4, e.m2D4);
        w.u8(0x2D5, e.m2D5);
        delegate(w.sub(0x2D8), 0x006F4DF4, e.onBranched, &e, w.address(), 0x002FCF0C);
        delegate(w.sub(0x2E8), 0x006F4A04, e.onCalled, &e, w.address(), 0x002FCDE0);
        break;
    }
    default:
        actorsImage(w, 0x006D3A94, *static_cast<const ActorsEvent*>(event(kBase)), whole);
    }
}

// The machine's constructor as far as its events go: the allocation `fail` answered null.
struct Maker : LinkEventsMaker {
    int left;
    void* allocate(uint32_t size) { return left-- == 0 ? nullptr : LinkEventsMaker::allocate(size); }
};

void giveField(uint32_t i, const std::string& k, uint32_t v) {
    Event& e = *event(i);
    if (k == "start") {
        e.onStart = v ? &gStart : nullptr;
        return;
    }
    if (k == "over") {
        e.onEnd = v ? &gOver : nullptr;
        return;
    }
    if (k == "check") {
        e.onCheck = v == 2 ? nullptr : &gCheck;
        gAnswer = v;
        return;
    }
    std::map<std::string, float*> f;
    std::map<std::string, uint8_t*> b = {{"m10", &e.m10}, {"m12", &e.m12}};
    std::map<std::string, uint16_t*> h;
    std::map<std::string, uint32_t*> n;
    std::map<std::string, int32_t*> s;
    if (i != 4)
        n["actor"] = &static_cast<ActorsEvent&>(e).actor;
    if (i != 1 && i != 4 && i != kBase) {
        CameraEvent& c = static_cast<CameraEvent&>(e);
        f = {{"x", &c.place[0]}, {"y", &c.place[1]}, {"z", &c.place[2]}, {"fov", &c.look.fov}, {"distance", &c.look.distance},
             {"movex", &c.moveX}, {"movez", &c.moveZ}, {"limit0", &c.limits[0]}};
        b.insert({{"ending", &c.ending}, {"letgo", &c.letViewGo}, {"tolook", &c.toLook}, {"atstart", &c.looksAtStart}});
        h = {{"back", &c.view.frames}, {"frames", &c.frames}};
        n["pitch"] = &c.look.pitch;
        s["id"] = &c.view.id;
    }
    if (i == 1) {
        h["left"] = &static_cast<WaitEvent&>(e).frames;
        b["needs"] = &static_cast<WaitEvent&>(e).needsCamera;
    }
    if (i == 5)
        n["irene"] = &static_cast<BellEvent&>(e).irene;
    if (i == 2 || i == 6) {
        n["wait"] = &static_cast<TalkEvent&>(e).wait;
        b["m130"] = &static_cast<TalkEvent&>(e).m130;
    }
    if (i == 6) {
        b["m2d4"] = &static_cast<NumberedTalkEvent&>(e).m2D4;
        b["m2d5"] = &static_cast<NumberedTalkEvent&>(e).m2D5;
    }
    if (Talk* const t = talkOf(i)) {
        b.insert({{"owns", &t->ownsFile}, {"until", &t->untilEvent}});
        h.insert({{"tback", &t->view.frames}, {"tback2", &t->viewToo.frames}});
        s.insert({{"tid", &t->view.id}, {"tid2", &t->viewToo.id}});
        const std::map<std::string, void**> p = {{"m1c", &t->m1C[0]}, {"m20", &t->m1C[1]}, {"m24", &t->m1C[2]}};
        if (p.count(k)) {
            *p.at(k) = reinterpret_cast<void*>(uintptr_t(v));
            return;
        }
    }
    if (f.count(k))
        *f.at(k) = albw_f32_from_bits(v);
    else if (b.count(k))
        *b.at(k) = uint8_t(v);
    else if (h.count(k))
        *h.at(k) = uint16_t(v);
    else if (n.count(k))
        *n.at(k) = v;
    else if (s.count(k))
        *s.at(k) = int32_t(v);
    else
        std::abort();
}

void handler(const std::string& op, uint32_t i, uint32_t s) {
    const auto call = [&](auto& e) {
        if (op == "leenter")
            (e.*e.states.enter[s])();
        else if (op == "lerun")
            (e.*e.states.execute[s])();
        else
            (e.*e.states.exit[s])(0);
    };
    if (i == 5)
        call(*static_cast<BellEvent*>(event(5)));
    else
        call(static_cast<TalkEvent&>(*event(i)));
}

}  // namespace

void linkEventsImage(BlockImage& img, void* const (&parts)[7]) {
    void* kept[8];
    std::copy(gMade, gMade + 8, kept);
    std::copy(parts, parts + 7, gMade);
    gOf = Events::sInstance ? Events::sInstance : &gEvents;
    gOfAt = a3(Events::sInstance);
    for (uint32_t i = 0; i < 7; ++i)
        if (parts[i])
            image(img, i, true);
    for (const sead::ListNode* n = gOf->changed.slots.front(); n != gOf->changed.slots.end(); n = n->next)   // the others there name them
        img.name(n, static_cast<const sead::TListMember<Events::Event::Slot>*>(n)->data->objectAddress3ds + 0x10, sound_image::kNodes);
    std::copy(kept, kept + 8, gMade);
    gOf = &gEvents;
    gOfAt = kEvents;
}

bool linkEventsOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    if (op.compare(0, 2, "le") != 0)
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    void* before[8] = {};
    const auto shown = [&](bool whole) {
        BlockImage img;
        for (uint32_t i = 0; i < 8; ++i)
            if (gLive[i] && gMade[i] != before[i])
                image(img, i, whole);
        if (whole)
            playCameraImage(img);
        std::ostringstream out;
        img.print(out);
        blocks = out.str();
        answer += ";" + state();
        heaps.push_back(courseHeap());
    };
    const auto run = [&](auto call) {
        gSaid.clear();
        {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            try {
                answer = call();
                if (gUpTo)
                    std::abort();
            } catch (const Stopped& stop) {
                answer = stop.address == gUpTo ? "-" : "stopped at " + hex(stop.address);
            }
        }
        shown(true);
    };
    const auto plain = [&](auto call) {
        run([&] {
            call();
            return std::string("-");
        });
    };
    const auto yes = [](bool b) { return std::string(b ? "1" : "0"); };
    const auto made = [&](auto call) {
        gSaid.clear();
        std::memcpy(before, gMade, sizeof before);
        {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            call();
        }
        answer.clear();
        for (uint32_t i = 0; i < 8; ++i) {
            gLive[i] = gMade[i] != nullptr;
            answer += (i ? "," : "") + hex(gMade[i] ? a3(gMade[i]) : 0);
        }
        shown(false);
    };
    answer = "-";
    if (op == "leready") {
        Events::sInstance = &gEvents;
        effect::EffectHolder::sInstance = gEffects.get();
        for (int i = 0; i < 12; ++i)
            gEffects.get()->uses[i].flag = 7;
        MsgMgr::sInstance = gText.get();
        EngineSingleton::sInstance = gEngine.get();
        if (!FaderSet::sInstance)
            FaderSet::sInstance = gFaders.get();
        new (&FaderSet::sInstance->list) sead::ListImpl;
        return true;
    }
    if (op == "leseven") {
        made([&] {
            Maker maker;
            maker.left = w.empty() ? -1 : int(x(0));
            void* parts[kLinkEvents] = {};
            makeLinkEvents(maker, parts);
            std::memcpy(gMade, parts, sizeof parts);
        });
        return true;
    }
    if (op == "lebase") {
        made([&] {
            void* const block = sead::allocFromCurrentHeap(0xAC, sizeof(ActorsEvent));
            gMade[kBase] = block ? new (block) ActorsEvent(a3(block), x(0), int8_t(uint8_t(x(1))), uint8_t(x(2))) : nullptr;
        });
        return true;
    }
    if (op == "leevents") {
        Events::sInstance = w.at(0) == "none" ? nullptr : &gEvents;
        gEvents.m44 = w[0] == "none" || w[0] == "idle" ? nullptr : event(x(0));
        return true;
    }
    if (op == "lemay") {
        gEvents.m10 = uint8_t(x(0));
        return true;
    }
    if (op == "leengine") {
        gEngine.get()->m25 = uint8_t(x(0));
        return true;
    }
    if (op == "lelack") {
        if (w.at(0) == "effects")
            effect::EffectHolder::sInstance = nullptr;
        else if (w[0] == "camera")
            PlayCamera::sInstance = nullptr;
        else if (w[0] == "engine")
            EngineSingleton::sInstance = nullptr;
        else
            MsgMgr::sInstance = nullptr;
        return true;
    }
    if (op == "letext") {
        gText.get()->m64 = &gShown;
        gShown.open = w.at(0) == "-" ? nullptr : w[0] == "x" ? reinterpret_cast<Talk*>(&gOthers) : talkOf(x(0));
        gShown.m18 = uint8_t(x(1));
        return true;
    }
    if (op == "lequeue") {
        Event* e = w.at(1) == "x" ? &gOthers[gOtherCount++] : event(x(1));
        if (w[1] == "x")
            e->m10 = uint8_t(x(2));
        gEvents.queues[x(0)].pushBack(&e->nodes[x(0)]);
        return true;
    }
    if (op == "leupto") {
        gUpTo = x(0);
        setStopHook([](uint32_t address, bool) { throw Stopped{address}; });
        const bool known = linkEventsOp(text.substr(text.find(w.at(1))), answer, blocks, heaps);
        setStopHook(nullptr);
        gUpTo = 0;
        return known;
    }
    if (op == "lewaits") {
        run([&] {
            if (!Events::sInstance)
                std::abort();
            return yes(Events::sInstance->cameraEventWaits());
        });
        return true;
    }
    if (op == "letold") {
        plain([&] { gEvents.changed.fire(event(x(0))); });
        return true;
    }
    if (op == "leall") {
        gSaid.clear();
        for (int i = 0; i < 8; ++i)
            gLive[i] = false;
        courseHeap()->freeAll();
        for (void*& p : gMade)
            p = nullptr;
        answer = "-;" + state();
        heaps.push_back(courseHeap());
        return true;
    }
    if (op == "lejoin") {
        plain([&] { Events::listen(Events::sInstance, static_cast<GoingDownEvent*>(event(2))->slot); });
        return true;
    }
    const uint32_t i = x(0);
    Event& e = *event(i);
    CameraEvent* const camera = i == 1 || i == 4 || i == kBase ? nullptr : static_cast<CameraEvent*>(&e);
    Talk* const talk = talkOf(i);
    if (op == "leput") {
        for (size_t k = 1; k + 1 < w.size(); k += 2)
            giveField(i, w[k], x(k + 1));
    } else if (op == "lelist") {
        plain([&] {
            ActorsEvent& a = static_cast<ActorsEvent&>(e);
            for (size_t k = 1; k < w.size(); ++k) {
                ActorsEvent::Listed* const p = a.free;
                a.free = p->nextFree;
                p->number = x(k);
                a.list.pushBack(&p->node);
            }
        });
    } else if (op == "lestart") {
        plain([&] { e.start(); });
    } else if (op == "lepause") {
        plain([&] { e.interrupted(); });
    } else if (op == "leresume") {
        plain([&] { e.resumed(); });
    } else if (op == "lestep") {
        run([&] { return yes(e.step()); });
    } else if (op == "leend") {
        plain([&] { e.end(); });
    } else if (op == "lewithdraw") {
        plain([&] { e.withdrawn(); });
    } else if (op == "leforget") {
        plain([&] { e.forgotten(); });
    } else if (op == "legone") {
        plain([&] {
            gLive[i] = false;
            e.~Object0070B728Part44();
        });
    } else if (op == "lecheck" || op == "lecommon") {
        static Actor actor;
        actor.m2CC = x(1);
        run([&] { return yes(op == "lecheck" ? e.checkActor(actor) : e.Event::checkActor(actor)); });
    } else if (op == "leplain") {
        run([&] { return yes(camera->askPlain()); });
    } else if (op == "leask" || op == "lelook") {
        const size_t at = op == "lelook" ? 4 : 1;
        float limits[3] = {}, place[3];
        for (size_t k = 0; k < 3; ++k) {
            if (at == 4)
                limits[k] = albw_f32_from_bits(x(1 + k));
            place[k] = albw_f32_from_bits(x(at + k));
        }
        uint32_t words[11];
        for (size_t k = 0; k < 11; ++k)
            words[k] = x(at + 3 + k);
        PlacedLook to;
        std::memcpy(&to, words, sizeof words);
        if (at == 1)
            run([&] { return yes(camera->askLook(place, to)); });
        else
            plain([&] { camera->lookAt(place, to, limits); });
    } else if (op == "letalk") {
        run([&] { return hex(static_cast<TalkEvent&>(e).talk()->objectAddress3ds - 0xC); });
    } else if (op == "leleave") {
        plain([&] { talk->leave(); });
    } else if (op == "lechange") {
        plain([&] { talk->eventChanged(&e); });
    } else if (op == "lecover") {
        plain([&] { talk->cover.ended(); });
    } else if (op == "leenter" || op == "lerun" || op == "leexit") {
        plain([&] { handler(op, i, x(1)); });
    } else if (op == "lebranch") {
        run([&] { return hex(uint32_t(talk->onBranch->invoke(x(1), x(2)))); });
    } else if (op == "lecall") {
        run([&] { return hex(uint32_t(talk->onCall->invoke(x(1)))); });
    } else {
        return false;
    }
    return true;
}

}  // namespace objtest
