// Our side of startup_title.py's op: the title and file select's own scene, the functions it calls with no port answered.
#ifndef ALBW_TESTS_OBJECTS_TITLE_OPS_H
#define ALBW_TESTS_OBJECTS_TITLE_OPS_H

#include <algorithm>
#include <cstring>
#include <iterator>
#include <new>
#include <string>
#include <vector>

#include "camera_tour_ops.h"
#include "e_image.h"
#include "file_button_ops.h"
#include "file_choice_ops.h"
#include "file_info_ops.h"
#include "file_list_image.h"
#include "file_way_ops.h"
#include "first_ops.h"
#include "game/app/engine_singleton.h"
#include "game/app/game_input.h"
#include "game/app/main_singletons.h"
#include "game/app/save_data.h"
#include "game/app/streetpass.h"
#include "game/common/file_select.h"
#include "game/common/file_select_list.h"
#include "game/common/layout_holder.h"
#include "game/common/object_0070a500.h"
#include "game/common/object_0070b800.h"
#include "game/common/object_0070b898.h"
#include "game/common/world_objects.h"
#include "game/common/object_0070bb18.h"
#include "game/sead/random.h"
#include "game/effect/effect_holder.h"
#include "game/graphics/render_singleton.h"
#include "game_ui_image.h"
#include "h_ops.h"
#include "layout_anim_ops.h"
#include "game/common/stage_object.h"
#include "platform/ctr/le_bytes.h"
#include "quiet_actor.h"
#include "tasks_image.h"
#include "world_ops.h"

namespace objtest {
namespace h_ops {

// A handler of the title's table (0x006A4970): none is virtual, so each is its address and 0.
inline uint32_t handlerAt(albw::StateMgr<albw::TaskFileSelect>::Func f) {
    using T = albw::TaskFileSelect;
    const struct {
        albw::StateMgr<T>::Func f;
        uint32_t at;
    } k[] = {{&T::enterStandby, 0x0029D0DC},       {&T::executeStandby, 0x0029B99C},     {&T::enterTriForce, 0x0029D104},
             {&T::executeTriForce, 0x0029CC38},    {&T::enterWait, 0x0029CBF8},          {&T::executeWait, 0x0029D438},
             {&T::enterLogoFadeOut, 0x0029D1C0},   {&T::executeLogoFadeOut, 0x0029D0E0}, {&T::enterFileSelect, 0x0029D1B4},
             {&T::executeFileSelect, 0x0029CC88}};
    if (!f)
        return 0;
    for (const auto& h : k)
        if (h.f == f)
            return h.at;
    std::fprintf(stderr, "title_ops: a handler of the title with no address\n");
    std::exit(2);
}

// The same for the room behind's (0x006A49D0).
inline uint32_t handlerAt(albw::StateMgr<albw::FileSelectRoom>::Func f) {
    using T = albw::FileSelectRoom;
    const struct {
        albw::StateMgr<T>::Func f;
        uint32_t at;
    } k[] = {{&T::executeSleep, 0x0029BCE4},       {&T::enterWait, 0x0029BFC8},          {&T::executeWait, 0x0029C5C8},
             {&T::enterFadeOut, 0x0029C0B8},       {&T::executeFadeOut, 0x0029BF74},     {&T::enterFadeOut2, 0x0029C3C4},
             {&T::executeFadeOut2, 0x0029BFA8},    {&T::enterChange, 0x0029C0A8},        {&T::executeChange, 0x0029BD08},
             {&T::enterPreFileChange, 0x0029C594}, {&T::executePreFileChange, 0x0029C3D8},
             {&T::enterFileChange, 0x0029C420},    {&T::executeFileChange, 0x0029C008}};
    if (!f)
        return 0;
    for (const auto& h : k)
        if (h.f == f)
            return h.at;
    std::fprintf(stderr, "title_ops: a handler of the room behind with no address\n");
    std::exit(2);
}

}  // namespace h_ops

namespace title_ops {

using h_ops::hx;
using h_ops::p3;
using W = BlockImage::Writer;
using albw::FileSelectScreens;

inline std::string gLog;
inline albw::TaskFileSelect* gTitle = nullptr;
inline bool gStopping = false;   // while a call runs: a stop answers with its name and line()
inline sead::Heap* gBefore = nullptr;   // the current heap a stop leaves
inline int gPlays = 0;           // the next stand-in screen's animation
inline bool gReached = false;
inline albw::Object00709DF8* gWorld = nullptr;   // the scene's, once it is made
inline albw::Object0070B728* gLive = nullptr;    // and its events
inline void keepWorld() {
    gWorld = albw::Object00709DF8::sInstance;
    gLive = albw::Object0070B728::sInstance;
}

inline sead::DelegateEvent<albw::Object0070B728Part44*> gEvent;

inline void log(uint32_t at, std::initializer_list<uint32_t> args) {
    gLog += ";" + hx(at);
    for (uint32_t a : args)
        gLog += "," + hx(a);
}

inline uint32_t crc(const void* p, size_t n) {
    uint32_t c = ~0u;
    for (size_t i = 0; i < n; ++i) {
        c ^= static_cast<const uint8_t*>(p)[i];
        for (int k = 0; k < 8; ++k)
            c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return ~c;
}

struct Logo : albw::TitleLogo {
    void setUp(sead::LoadedResource* model) override { log(1, {model != nullptr}); }
    void step() override { log(2, {uint8_t(state)}); }
};

// An exit handler: the title's own states have none, nor the room behind's.
struct Exits : albw::TaskFileSelect {
    void exit(int32_t next) { log(4, {static_cast<albw::TaskFileSelect*>(this) == gTitle, uint8_t(next)}); }
};
struct RoomExits : albw::FileSelectRoom {
    void exit(int32_t next) { log(4, {static_cast<albw::FileSelectRoom*>(this) == gTitle->room(), uint8_t(next)}); }
};

// Link, his Player, the camera's path and three areas' lights: the test's own, clear until a case says otherwise.
inline albw::Object0070FB60 gLink;
inline albw::Object0070FB60::Part10 gPlayer;
// The camera's animation: contents of 12 bytes, how long it is at +0x08.
struct MadeAnimation {
    uint8_t bytes[0x44] = {}, header[0x44] = {};
    albw::display::H3dResource file;
    MadeAnimation() {
        header[0x20] = sizeof bytes;
        file.header = header;
        file.contents = file.sections[0] = {bytes, 0x20000000};
    }
};
inline MadeAnimation gPath;
inline albw::Object70BB18Entry gAreas[3];
inline albw::Object006E757C gFirst[3];
inline albw::Object006E62DC gSecond[3];
inline bool gHasAreas = false;

struct Pass : albw::StreetPass {
    void takeShadows(const uint8_t* part) override {
        log(0x0019CDBC, {uint32_t(part - albw::SaveData::sInstance->current->bytes())});
    }
};
inline Pass gPass;

inline bool isWorld(const albw::Object00709DF8* w) { return w == albw::Object00709DF8::sInstance; }

inline void setPlay(albw::LayoutPlay& p) {
    p.index = int16_t(gPlays++);
    p.layout = anim_ops::gHolders.empty() ? nullptr : anim_ops::gHolders[0];
}

// A handler of the list's machines taken by one that notes where the machines stand.
struct Recorder : albw::FileSelectList {
    void enter() { log(5, {uint8_t(screenState.current), uint8_t(screenState.previous), screenState.count,
                           uint8_t(headLineState.current), uint8_t(headLineState.previous), headLineState.count}); }
    void leave(int32_t next) { log(6, {uint8_t(screenState.current), uint32_t(next)}); }
};

inline albw::FileSelectList& list() { return *static_cast<albw::FileSelectList*>(FileSelectScreens::sInstance->files); }

// Every change from every state, none before any included, to every state of the list's machine `which`, with each
// handler there is taken by the recorder's.
inline void walk(uint32_t which) {
    albw::StateMgr<albw::FileSelectList>& m = which ? list().headLineState : list().screenState;
    using Func = albw::StateMgr<albw::FileSelectList>::Func;
    using Exit = albw::StateMgr<albw::FileSelectList>::ExitFunc;
    std::vector<Func> enter(m.enter, m.enter + m.stateCount);
    std::vector<Exit> exit(m.exit, m.exit + m.stateCount);
    for (int i = 0; i < m.stateCount; ++i) {
        if (enter[i])
            m.enter[i] = static_cast<Func>(&Recorder::enter);
        if (exit[i])
            m.exit[i] = static_cast<Exit>(&Recorder::leave);
    }
    for (int from = -1; from < m.stateCount; ++from)
        for (int to = 0; to < m.stateCount; ++to) {
            m.current = int8_t(from);
            m.count = uint32_t(from + 7);
            m.changeState(int8_t(to));
            log(7, {uint8_t(m.current), uint8_t(m.previous), m.count});
        }
    std::copy(enter.begin(), enter.end(), m.enter);
    std::copy(exit.begin(), exit.end(), m.exit);
}

// A pane of the loaded layout file given another name, whatever its kind.
inline void rename(const std::string& layout, const std::string& from, const std::string& to) {
    const nw::lyt::ResPtr res = albw::Object70B898::sInstance->ring.getResourcePtr(
        0x626C7974, (layout + ".bflyt").c_str(), nullptr, 0x00404738);   // "blyt"
    uint32_t off = res.u16(6, 0);
    for (uint32_t i = 0, n = res.u16(0x10, 0); i < n; ++i, off += res.u32(off + 4, 0)) {
        const uint8_t* const kind = res.bytes(off, 4, 0);
        const bool pane = !std::memcmp(kind, "pan1", 4) || !std::memcmp(kind, "txt1", 4) || !std::memcmp(kind, "pic1", 4) ||
                          !std::memcmp(kind, "wnd1", 4) || !std::memcmp(kind, "bnd1", 4) || !std::memcmp(kind, "prt1", 4);
        if (!pane || std::strncmp(res.text(off + 0xC, 0), from.c_str(), 0x18) != 0)
            continue;
        uint8_t* const at = const_cast<uint8_t*>(res.bytes(off + 0xC, 0x18, 0));
        std::memset(at, 0, 0x18);
        std::memcpy(at, to.c_str(), to.size());
        gLog += ";renamed";
        return;
    }
}

template <class Node>
Node* screen(uint32_t at, void* block) {
    log(at, {sead::Heap::address3ds(block)});
    auto* const n = new (block) Node(0, sead::Heap::address3ds(block));
    if (anim_ops::gHolders.size() > 1)
        n->m1C = anim_ops::gHolders[1];
    setPlay(n->in);
    setPlay(n->out);
    return n;
}

// The title at work: the test's own, or the one the task manager is making, which the world is made for.
inline albw::TaskFileSelect* current() {
    return gTitle ? gTitle : static_cast<albw::TaskFileSelect*>(albw::Object00709DF8::sInstance->m14);
}

// What the world's makers that are not ported make, a race, and a StreetPass at play: startup_title.py's PART, ORDER, OTHER and PLAYING.
constexpr uint32_t kAt = 0x201E8000;
inline albw::Object00711010 gPart;
inline albw::Object007142C8 gOrder;
inline albw::Object0070D858 gOther;
inline albw::StreetPassMgr gPlaying;

inline const albw::FileSelectParts kReal = albw::gFileSelectParts;

// The camera's three are the game's own from here on.
inline void realTour() {
    albw::gFileSelectParts.startTour = kReal.startTour;
    albw::gFileSelectParts.stepCamera = kReal.stepCamera;
    albw::gFileSelectParts.leaveCamera = kReal.leaveCamera;
}

inline void standIn() {
    answerWorld({&gPart, kAt + 0x500, &gOrder, kAt + 0x600});
    albw::FileSelectParts& p = albw::gFileSelectParts;
    p.stepWorld = [](albw::Object00709DF8* w) { log(0x004EFB10, {isWorld(w)}); };
    p.roomReached = [](albw::Object00709DF8* w, const albw::Room& r, int32_t a, int32_t b) {
        log(0x004EF418, {isWorld(w), &r == &current()->roomE0, uint32_t(a), uint32_t(b)});
        return gReached;
    };
    p.makeLogo = [](void* block) -> albw::TitleLogo* {
        log(0x0025FCB4, {sead::Heap::address3ds(block)});
        static_assert(sizeof(Logo) == sizeof(albw::TitleLogo));
        return new (block) Logo();
    };
    p.finishLogo = [](albw::TitleLogo* l, bool now) { log(0x0025F9FC, {l == current()->logo, now}); };
    p.changeLogo = [](albw::TitleLogo* l, int8_t next) {
        log(0x006600C4, {l == current()->logo, uint8_t(next)});
        l->state = next;
    };
    p.startTour = [](albw::TaskFileSelect* t) { log(0x0029B9CC, {t == current()}); };
    gLink.m10 = &gPlayer;
    albw::Object0070FB60::sInstance = &gLink;
    p.stepCamera = [](albw::FileSelectCamera* c) { log(0x00122C78, {c == current()->camera, albw_f32_bits(c->m90)}); };
    p.leaveCamera = [](albw::FileSelectCamera* c) { log(0x00122E08, {c == current()->camera}); };
    p.fileSelect = [](albw::TaskFileSelect* t) { log(0x0029CC88, {t == current()}); };
    answerButtons();
    p.makeGuide = [](void* b) { return screen<albw::UiNode4B9A10>(0x00475CC4, b); };
    albw::SaveData::sNameFile = [](uint8_t* name) {
        log(0x00320DB0, {uint32_t(name - albw::SaveData::sInstance->current->bytes())});
    };
    answerWay();
}

inline std::string play(const albw::LayoutPlay& p) {
    return "/" + hx(uint16_t(p.mode)) + "," + hx(uint16_t(p.index)) + "," + hx(albw_f32_bits(p.from)) + "," + hx(p3(p.layout));
}

inline std::string node(const albw::UiNode4B9A10* n) {
    if (!n)
        return "-";
    std::string out = hx(p3(n)) + "," + hx(uint8_t(n->before)) + "," + hx(uint8_t(n->state)) + "," + hx(uint8_t(n->next)) + "," +
                      hx(n->m68) + play(n->in) + play(n->out);
    if (auto* const b = dynamic_cast<const albw::UiNode6F400C*>(n))
        out += play(b->m74) + play(b->m80);
    if (auto* const t = dynamic_cast<const albw::UiNode6F4070*>(n))
        out += play(t->held) + play(t->m80);
    if (auto* const l = dynamic_cast<const albw::TitleLogoNode*>(n))
        out += play(l->flash) + "/" + hx(l->stage) + "," + hx(l->m84);
    if (auto* const f = dynamic_cast<const albw::SelectFrameNode*>(n))
        out += play(f->waiting);
    return out;
}

// The animations' holders, then those of the title's three screens and the frame, whose animations and panes are their own.
inline std::string holders() {
    const size_t made = anim_ops::gHolders.size();
    if (const FileSelectScreens* f = FileSelectScreens::sInstance)
        for (const albw::UiNode4B9A10* n : {static_cast<const albw::UiNode4B9A10*>(f->title),
                                            static_cast<const albw::UiNode4B9A10*>(f->logo),
                                            static_cast<const albw::UiNode4B9A10*>(f->frame),
                                            static_cast<const albw::UiNode4B9A10*>(f->backdrop)})
            if (n && n->m1C)
                anim_ops::gHolders.push_back(n->m1C);
    const std::string out = anim_ops::state();
    anim_ops::gHolders.resize(made);
    return out;
}

// One of the title's three screens made by itself, in a block of the current heap, and all it made.
inline albw::UiNode* makeAlone(uint32_t which, uint32_t file, BlockImage& image) {
    if (which == 4) {
        void* const block = sead::allocFromCurrentHeap(albw::SelectFrameNode::k3dsSize, sizeof(albw::SelectFrameNode));
        auto* const n = new (block) albw::SelectFrameNode(sead::Heap::address3ds(block));
        file_button_image::frame(image, *n);
        return n;
    }
    if (which == 5) {
        auto* const n = albw::game_new<albw::FileButton>(uint8_t(file));
        file_button_image::button(image, *n);
        layout_build_image::leftInGivenBack(image, *n->m1C->layout);
        return n;
    }
    if (which == 6) {
        void* const block = sead::allocFromCurrentHeap(albw::FileSelectInfo::k3dsSize, sizeof(albw::FileSelectInfo));
        auto* const n = new (block) albw::FileSelectInfo(sead::Heap::address3ds(block));
        file_info_image::info(image, *n);
        layout_build_image::leftInGivenBack(image, *n->m1C->layout);
        return n;
    }
    if (which == 3) {
        void* const block = sead::allocFromCurrentHeap(albw::FileSelectList::k3dsSize, sizeof(albw::FileSelectList));
        auto* const n = new (block) albw::FileSelectList(sead::Heap::address3ds(block));
        file_list_image::list(image, *n);
        return n;
    }
    const uint32_t size = which == 1 ? albw::TitleLogoNode::k3dsSize : albw::UiNode6F4070::k3dsSize;
    void* const block = sead::allocFromCurrentHeap(size, sizeof(albw::TitleLogoNode));
    const uint32_t at = sead::Heap::address3ds(block);
    albw::UiNode4B9A10* made;
    if (which == 0) {
        auto* const n = new (block) albw::UiNode6F4070(at);
        const W w = image.block(n);
        game_ui_image::node4B9A10(image, w, *n, 0x006F4070, 0x006F40C4);
        game_ui_image::layoutPlay(w.sub(0x74), n->held);
        game_ui_image::layoutPlay(w.sub(0x80), n->m80);
        made = n;
    } else if (which == 1) {
        auto* const n = new (block) albw::TitleLogoNode(at);
        const W w = image.block(n);
        game_ui_image::node4B9A10(image, w, *n, 0x006F4328, 0x006F437C);
        game_ui_image::layoutPlay(w.sub(0x74), n->flash);
        w.u32(0x80, n->stage);
        w.u8(0x84, n->m84);
        made = n;
    } else {
        auto* const n = new (block) albw::UiNode6F400C(at);
        const W w = image.block(n);
        game_ui_image::node4B9A10(image, w, *n, 0x006F400C, 0x006F4060);
        game_ui_image::layoutPlay(w.sub(0x74), n->m74);
        game_ui_image::layoutPlay(w.sub(0x80), n->m80);
        made = n;
    }
    game_ui_image::layoutHolder(image, *made->m1C, game_ui_image::ring3ds());
    return made;
}

// The pane named `name` of the loaded layout file `layout` hidden (`how` 0), or given another name (1).
inline void patch(const std::string& layout, const std::string& name, uint32_t how) {
    const nw::lyt::ResPtr res = albw::Object70B898::sInstance->ring.getResourcePtr(
        0x626C7974, (layout + ".bflyt").c_str(), nullptr, 0x00404738);   // "blyt"
    uint32_t off = res.u16(6, 0);
    for (uint32_t i = 0, n = res.u16(0x10, 0); i < n; ++i, off += res.u32(off + 4, 0)) {
        if (std::memcmp(res.bytes(off, 4, 0), "pan1", 4) != 0 ||
            std::strncmp(res.text(off + 0xC, 0), name.c_str(), 0x18) != 0)
            continue;
        uint8_t* const at = const_cast<uint8_t*>(res.bytes(off + 8, 8, 0));
        if (how == 0)
            at[0] &= 0xFE;
        else
            at[4] = 'X';
        gLog += ";patched";
        return;
    }
}

inline std::string line() {
    std::string out = gLog;
    gLog.clear();
    if (const std::string made = takeWorldLog(); !made.empty())
        out += "|w" + made;
    const auto add = [&](std::initializer_list<uint32_t> v) {
        for (uint32_t w : v)
            out += "," + hx(w);
    };
    const albw::EngineSingleton& e = *albw::EngineSingleton::sInstance;
    out += "|e";
    add({e.m20, e.m25, albw::Singleton00712588::sInstance->m14[2]});
    if (const albw::TaskFileSelect* t = gTitle) {
        out += "|t";
        add({t->state.count, uint8_t(t->state.current), uint8_t(t->state.previous), uint8_t(t->roomE0.kind), uint32_t(t->roomE0.number),
             uint16_t(t->roomE0.m08), uint8_t(t->roomE0.m0A), t->slot13C, t->step, t->m140, t->m141, t->m142, t->m144, t->m145, t->m150,
             t->cameraFile != nullptr});
        if (const albw::FileSelectCamera* c = t->camera)
            add({albw_f32_bits(c->m90), c->m94, c->m95});
        if (const albw::TitleLogo* l = t->logo)
            add({uint8_t(l->state), l->m194, l->m195});
        if (const albw::FileSelectRoom* r = t->room()) {
            const auto& s = r->shown;
            const albw::ScreenCover& c = r->cover;
            out += "|r";
            add({r->state.count, uint8_t(r->state.current), uint8_t(r->state.previous), r->mE8, r->mE9, uint32_t(s.size),
                 uint32_t(s.first), uint32_t(s.count), c.m10, c.m12, c.m14, c.paused, c.m17, albw_f32_bits(c.inStep),
                 albw_f32_bits(c.outStep)});
            for (float f : c.color)
                add({albw_f32_bits(f)});
            for (int32_t i = 0; i < s.count && i < 10; ++i) {
                const albw::Room& at = s.at(i);
                add({uint8_t(at.kind), uint32_t(at.number), uint16_t(at.m08), uint8_t(at.m0A)});
            }
            if (const albw::FaderSet* f = albw::FaderSet::sInstance) {
                add({uint32_t(f->list.count), uint32_t(f->list.indexOf(&c.node))});
                if (f->tasks[5]) {   // the black fader: its last steps, and the times it is made ready with
                    const auto& black = *static_cast<const albw::SimpleFader*>(f->tasks[5]);
                    for (int32_t v : {black.m1D8, black.m1DC, black.m1E0, black.m1FC, black.m200, black.m204})
                        add({uint32_t(v)});
                }
            }
        }
        if (t->camera)
            add({bool(t->camera->animation), albw_f32_bits(t->camera->m8C)});
        add({t->listener.connected, uint32_t(gEvent.slots.count)});
    }
    if (albw::Object0070FB60::sInstance && gLink.m10) {
        out += "|l";
        for (float f : gPlayer.m368)
            add({albw_f32_bits(f)});
        add({albw_f32_bits(gPlayer.m3D0.m00), albw_f32_bits(gPlayer.m3D0.m04), albw_f32_bits(gPlayer.m3D0.m08), gPlayer.m3E8});
        for (int i = 0; gHasAreas && i < 3; ++i)
            for (const albw::Object006E62DC* o : {static_cast<const albw::Object006E62DC*>(&gFirst[i]),
                                                  static_cast<const albw::Object006E62DC*>(&gSecond[i])})
                for (float f : o->places[0])
                    add({albw_f32_bits(f)});
    }
    add({e.m1138, e.m113C, e.m1140, e.m1142});
    if (const albw::display::RenderSingleton* r = albw::display::RenderSingleton::sInstance) {
        out += "|r";
        add({r->m2C18[3], r->m2C18[7], uint32_t(r->poolB.array.ptrNum)});
    }
    if (const albw::SaveData* s = albw::SaveData::sInstance) {
        out += "|s";
        add({s->currentIndex, s->m9B8[0], s->m9B8[1], s->m9B8[2], s->m9B8[3], s->m9C8, crc(s->entries, sizeof s->entries)});
        if (s->current)
            add({crc(s->current->head, 0x40)});
    }
    if (const albw::effect::EffectHolder* h = albw::effect::EffectHolder::sInstance) {
        out += "|h";
        for (uint32_t i = 0; h->heaps && i < h->heapCount; ++i)
            add({h->heaps[i].heap != nullptr, h->system->resources[i] != nullptr});
    }
    if (const albw::Object70A500* o = albw::Object70A500::sInstance)
        if (o->pool40 && o->pool40->files) {
            out += "|b";
            for (int32_t i = 0; i < o->pool40->files->count; ++i)
                add({o->pool40->files->files[i] != nullptr});
        }
    if (const albw::Object0070B728* o = albw::Object0070B728::sInstance)
        out += "|f", add({crc(o->flags, sizeof o->flags), uint32_t(o->changed.slots.count)});
    if (const albw::Object007142C8* o = albw::Object007142C8::sInstance)
        out += "|o", add({crc(o->m136, sizeof o->m136)});
    if (const albw::Object0070D858* o = albw::Object0070D858::sInstance)
        out += "|d", add({crc(o->m10, sizeof o->m10), o->m2B4});
    if (const albw::Object0070C8E0* o = albw::Object0070C8E0::sInstance) {
        out += "|k";
        const int32_t kind = gWorld ? gWorld->room.kind : -1;
        if (uint32_t(kind) < 0x40)
            add({uint32_t(o->kinds[kind].m00), crc(o->kinds[kind].bits11C, sizeof o->kinds[kind].bits11C)});
        if (o->m40)
            add({crc(o->m40->bits11C, sizeof o->m40->bits11C)});
    }
    if (const FileSelectScreens* f = FileSelectScreens::sInstance)
        for (const albw::UiNode4B9A10* n : {static_cast<albw::UiNode4B9A10*>(f->title), static_cast<albw::UiNode4B9A10*>(f->logo),
                                            static_cast<albw::UiNode4B9A10*>(f->file), f->guide, static_cast<albw::UiNode4B9A10*>(f->files), static_cast<albw::UiNode4B9A10*>(f->frame), static_cast<albw::UiNode4B9A10*>(f->backdrop)})
            out += "|n" + node(n);
    if (const albw::Object70B800* ui = albw::Object70B800::sInstance)
        if (ui->capture)
            out += "|c" + hx(uint8_t(ui->capture->state)) + "," + hx(uint8_t(ui->capture->next)) + "," + hx(ui->capture->m8E);
    return out + holders();
}

inline void taskImage(BlockImage& image, const albw::TaskFileSelect& t) {
    const W w = writeSceneTask(image, t, 0x006DAA14, 0x0029D7E4);
    h_ops::stateMachine(image, w.sub(0xBC), t.state);
    w.u8(0xE0, uint8_t(t.roomE0.kind));
    w.u32(0xE4, uint32_t(t.roomE0.number));
    w.u16(0xE8, uint16_t(t.roomE0.m08));
    w.u8(0xEA, uint8_t(t.roomE0.m0A));
    w.u32(0xEC, p3(t.logo));
    w.u8(0xF0, t.step);
    w.u32(0xF4, p3(t.camera));
    w.u32(0xF8, 0);
    const W l = w.sub(0xFC);
    sound_image::disposer(l, 0x006F54BC, t.listener);
    l.u32(0x10, 0);
    l.u32(0x14, 0);
    l.u32(0x18, l.address());
    l.u32(0x1C, 0);
    l.u32(0x20, t.listener.handler == &t.listener.delegate ? l.address() + 0x24 : 1);
    l.u32(0x24, 0x006F7B0C);
    l.u32(0x28, w.address());
    l.u32(0x2C, 0x0029D164);
    l.u32(0x30, 0);
    l.u8(0x38, t.listener.connected);
    w.u32(0x138, p3(t.m138));
    w.u32(0x13C, t.slot13C);
    w.u8(0x140, t.m140);
    w.u8(0x141, t.m141);
    w.u16(0x142, t.m142);
    w.u8(0x144, t.m144);
    w.u8(0x145, t.m145);
    w.u8(0x150, t.m150);
    if (const albw::FileSelectCamera* c = t.camera) {
        const W b = image.block(c);
        const std::array<uint32_t, 0x26> words = tourWords(*c);
        for (uint32_t i = 0; i < 0x25; ++i)
            if (i != 2)
                b.u32(4 * i, words[i]);
        b.u16(0xA, c->handle.frames);
        b.u8(0x94, c->m94);
        b.u8(0x95, c->m95);
    }
}

inline void roomImage(BlockImage& image, const albw::FileSelectRoom& r) {
    const W w = image.block(&r);
    w.u32(0, p3(r.owner()));
    h_ops::stateMachine(image, w.sub(4), r.state);
    w.u32(0x28, w.address() + 0x38);
    w.u32(0x2C, uint32_t(r.shown.size));
    w.u32(0x30, uint32_t(r.shown.first));
    w.u32(0x34, uint32_t(r.shown.count));
    for (uint32_t i = 0; i < 10; ++i) {
        const albw::Room& at = r.shown.storage[i];
        const W b = w.sub(0x38 + 0xC * i);
        b.u8(0, uint8_t(at.kind));
        b.u32(4, uint32_t(at.number));
        b.u16(8, uint16_t(at.m08));
        b.u8(0xA, at.m0A);
    }
    const W c = w.sub(0xB0);
    sound_image::disposer(c, 0x006E4A50, r.cover);
    c.u16(0x10, r.cover.m10);
    c.u16(0x12, r.cover.m12);
    c.u16(0x14, r.cover.m14);
    c.u8(0x16, r.cover.paused);
    c.u8(0x17, r.cover.m17);
    c.f32(0x18, r.cover.inStep);
    c.f32(0x1C, r.cover.outStep);
    for (uint32_t i = 0; i < 4; ++i)
        c.f32(0x20 + 4 * i, r.cover.color[i]);
    c.u32(0x30, 0);
    c.u32(0x34, 0);
    w.u8(0xE8, r.mE8);
    w.u8(0xE9, r.mE9);
}

inline void screensImage(BlockImage& image, const FileSelectScreens& f) {
    const W w = image.block(&f);
    w.u32(0, 0x006DD908);
    sound_image::disposer(w.sub(4), 0x006EF770, f.singletonDisposer);
    w.u32(0x14, p3(f.title));
    w.u32(0x18, p3(f.logo));
    w.u32(0x1C, p3(f.file));
    w.u32(0x20, p3(f.guide));
    w.u32(0x24, p3(f.files));
    w.u32(0x28, p3(f.frame));
    w.u32(0x2C, p3(f.backdrop));
    e_image::words<FileSelectScreens>(image, 0x007142B0);
}

// The change of state of either machine made up: b with no enter (n), a with an exit (x), a logger (l).
template <class Owner>
void change(albw::StateMgr<Owner>& m, uint32_t a, uint32_t b, const std::string& how, typename albw::StateMgr<Owner>::ExitFunc exit) {
    const auto has = [&](char c) { return how.find(c) != std::string::npos; };
    static albw::StateTimeline logger;
    m.current = int8_t(a);
    m.timeline = has('l') ? &logger : nullptr;
    const auto enter = has('n') ? m.enter[b] : nullptr;
    if (has('n'))
        m.enter[b] = nullptr;
    if (has('x'))
        m.exit[a] = exit;
    m.changeState(int8_t(b));
    if (has('n'))
        m.enter[b] = enter;
    if (has('x'))
        m.exit[a] = nullptr;
}

// Nodes of the method tree put under others: startup_title.py's ATTACHED.
inline void attach() {
    const struct {
        int lock, above;
    } kAttached[] = {{0, -1}, {0, 0}, {0, 0}, {0, 0}, {0, 1}, {0, 1}, {0, 2}, {1, -1}, {1, 7}, {2, -1}, {2, 9}};
    sead::CriticalSection* locks[3] = {};
    for (int i = 0; i < 2; ++i) {
        void* const block = sead::allocFromCurrentHeap(0x40, sizeof(sead::CriticalSection));
        locks[i] = new (block) sead::CriticalSection(sead::Heap::address3ds(block));
    }
    std::vector<sead::MethodTreeNode*> n;
    std::vector<void*> blocks;
    for (size_t i = 0; i < std::size(kAttached); ++i)
        blocks.push_back(sead::allocFromCurrentHeap(sead::MethodTreeNode::k3dsSize, sizeof(sead::MethodTreeNode)));
    for (size_t i = 0; i < std::size(kAttached); ++i)
        n.push_back(new (blocks[i]) sead::MethodTreeNode(locks[kAttached[i].lock], sead::Heap::address3ds(blocks[i])));
    for (size_t i = 0; i < std::size(kAttached); ++i)
        if (kAttached[i].above >= 0)
            n[size_t(kAttached[i].above)]->attachChild(n[i]);
    n[7]->attachChild(n[0]);
    for (const sead::MethodTreeNode* a : n)
        gLog += ";" + h_ops::node(*a);
}

// The made-up stage of 'entrance' and actors of 'fields' (startup_title.py).
alignas(albw::StageObject) inline unsigned char gStage[sizeof(albw::StageObject)];

inline void setFields(const std::vector<uint32_t>& v) {
    static albw::Actor** const begin = albw::Object00706E20::sInstance->begin;
    static albw::Actor** const end = albw::Object00706E20::sInstance->end;
    static albw::ActorProfile field, other;
    static QuietActor<albw::ActorMapField> maps[8];
    static QuietActor<albw::Actor006F64F4> others[8];
    static albw::Actor* table[8];
    albw::Object00706E20& actors = *albw::Object00706E20::sInstance;
    actors.begin = v.empty() ? begin : table;
    actors.end = v.empty() ? end : table + v.size() / 5;
    field.id = 0x15B;
    other.id = 0x15C;
    for (size_t i = 0; i < v.size() / 5; ++i) {
        const uint32_t* const w = &v[5 * i];
        maps[i].m564 = uint8_t(w[1]);
        albw::Actor* const a = w[0] == 4 ? static_cast<albw::Actor*>(&others[i]) : &maps[i];
        a->profile = w[0] == 3 ? &other : &field;
        a->m2D7 = w[0] == 2;
        std::memcpy(a->m3D0, w + 2, 12);
        table[i] = w[0] ? a : nullptr;
    }
}

template <class X>
bool op(const std::string& name, const std::vector<std::string>& words, X x0, sead::Heap* heap, sead::TaskMgr* tm, std::string& answer,
        std::string& blocks) {
    if (name != "rtitle")
        return false;
    const std::string& verb = words.at(0);
    const auto x = [&](size_t i) { return x0(i + 1); };
    albw::TaskFileSelect* const t = gTitle;
    albw::SaveData* const save = albw::SaveData::sInstance;
    gBefore = sead::HeapMgr::getCurrentHeap();
    sead::ScopedCurrentHeapSetter current(heap);
    gStopping = true;
    if (verb == "on") {
        standIn();
    } else if (verb == "real" || verb == "entrance" || verb == "fields") {
        auto& stage = *reinterpret_cast<albw::StageObject*>(gStage);
        if (verb == "real") {
            realTour();
        } else if (verb == "fields") {
            std::vector<uint32_t> v;
            for (size_t i = 0; i + 1 < words.size(); ++i)
                v.push_back(x(i));
            setFields(v);
        } else {
            const bool none = words.at(1) == "none";
            albw::Object0070C8E0::sInstance->stage = none ? nullptr : &stage;
            for (size_t i = 0; i < 3 && !none; ++i)
                stage.entrances[0].position[i] = albw_f32_from_bits(x(i));
        }
        answer = "-";
        gStopping = false;
        return true;
    } else if (verb == "wide") {
        answer = albw::isWidePart(uint8_t(x(0))) ? "1" : "0";
        gStopping = false;
        return true;
    } else if (verb == "camera") {
        answer = tourText(*t->camera);
        gStopping = false;
        return true;
    } else if (verb == "start") {
        t->startTour();
    } else if (verb == "left") {
        for (uint32_t i = 0; i < x(0); ++i) {
            t->calcScene();
            const auto now = tourWords(*t->camera);
            log(crc(now.data(), sizeof now), {uint8_t(t->state.current), t->state.count, uint8_t(t->room()->state.current), t->room()->state.count});
        }
        gLog += "|a" + tourText(*t->camera);
    } else if (verb == "clear") {
        std::memset(save->entries, 0, sizeof save->entries);
    } else if (verb == "pass") {
        if (x(0) == 2)
            albw::StreetPassMgr::sTakeShadows = [](const uint8_t* part) { gPass.takeShadows(part); };
        else
            albw::StreetPass::sInstance = x(0) ? &gPass : nullptr;
    } else if (verb == "make") {
        sead::TaskBase::MakeArg make;
        make.heaps[0] = heap;
        sead::TaskFactoryArg arg{&make, tm, reinterpret_cast<const void*>(uintptr_t(0x1234))};
        gTitle = static_cast<albw::TaskFileSelect*>(albw::createTask00688340(&arg));
        BlockImage image;
        if (gTitle)
            taskImage(image, *gTitle);
        if (gTitle && gTitle->room())
            roomImage(image, *gTitle->room());
        blocks = h_ops::print(image);
        answer = hx(p3(gTitle)) + line();
        gStopping = false;
        return true;
    } else if (verb == "screen") {
        BlockImage image;
        const albw::UiNode* const n = makeAlone(x(0), x(1), image);
        blocks = h_ops::print(image);
        answer = hx(p3(n)) + line();
        gStopping = false;
        return true;
    } else if (verb == "rename") {
        rename(anim_ops::textOf(words.at(1)), anim_ops::textOf(words.at(2)), anim_ops::textOf(words.at(3)));
    } else if (verb == "walk") {
        walk(x(0));
    } else if (verb == "lchange") {   // the list's machine a from its state b to c, its handlers its own; d: a logger set
        static albw::StateTimeline logger;
        albw::StateMgr<albw::FileSelectList>& m = x(0) ? list().headLineState : list().screenState;
        m.current = int8_t(x(1));
        m.timeline = x(3) ? &logger : nullptr;
        m.changeState(int8_t(x(2)));
    } else if (verb == "lslot") {
        albw::UiNode4B9A10& n = list();
        if (x(0) == 0x34)
            n.hide();
    } else if (verb == "patch") {
        patch(anim_ops::textOf(words.at(1)), anim_ops::textOf(words.at(2)), x(2));
    } else if (verb == "take") {   // the title the task manager made
        gTitle = title_ops::current();
        keepWorld();
        answer = hx(p3(gTitle)) + "," + hx(gTitle->m60) + "," + hx(gTitle->state.current) + line();
        gStopping = false;
        return true;
    } else if (verb == "slot") {
        const bool had = FileSelectScreens::sInstance != nullptr;
        switch (x(0)) {
        case 0x10: t->pauseCalc(x(1) != 0); break;
        case 0x18: t->pauseTree(x(1) != 0); break;
        case 0x28:
            t->prepare();
            keepWorld();
            break;
        case 0x58: t->slot58(); break;
        case 0x50: gLog += ";" + hx(t->getMethodTreeNode(int32_t(x(1))) ? 1 : 0); break;
        case 0x60: t->enterScene(); break;
        case 0x64: t->calcScene(); break;
        case 0x68: t->exitScene(); break;
        case 0x6C: t->makeScene(); break;
        default: std::fprintf(stderr, "title_ops: no slot %x\n", x(0)); std::exit(2);
        }
        if (x(0) == 0x10 || x(0) == 0x18)
            gLog += ";" + hx(t->node.pauseFlag);
        if ((x(0) == 0x28 || x(0) == 0x6C) && !had) {
            BlockImage image;
            screensImage(image, *FileSelectScreens::sInstance);
            file_list_image::list(image, list());
            file_button_image::frame(image, *FileSelectScreens::sInstance->frame);
            blocks = h_ops::print(image);
        }
    } else if (verb == "middle") {   // the class between's own: its enter, its makeScene
        t->albw::SceneTask1E3228::enterScene();
        t->albw::SceneTask1E3228::makeScene();
    } else if (verb == "to") {
        t->state.changeState(int8_t(x(0)));
    } else if (verb == "change") {
        change(t->state, x(0), x(1), words.size() > 3 ? words[3] : "",
               static_cast<albw::StateMgr<albw::TaskFileSelect>::ExitFunc>(&Exits::exit));
    } else if (verb == "rchange") {
        change(t->room()->state, x(0), x(1), words.size() > 3 ? words[3] : "",
               static_cast<albw::StateMgr<albw::FileSelectRoom>::ExitFunc>(&RoomExits::exit));
    } else if (verb == "rto") {
        t->room()->state.changeState(int8_t(x(0)));
    } else if (verb == "rexec") {
        t->room()->state.count = x(1);
        (t->room()->*t->room()->state.execute[x(0)])();
    } else if (verb == "place") {   // 0x0029C430
        albw::Room at;
        at.kind = int8_t(x(0));
        at.number = int32_t(x(1));
        t->room()->giveEventFlags(at);
    } else if (verb == "cover") {
        t->room()->cover.start(x(0), x(1), x(2), x(3), uint8_t(x(4)), x(5) != 0);
    } else if (verb == "coverframe") {
        for (uint32_t i = 0; i < x(0); ++i)
            gLog += ";" + hx(t->room()->cover.finished());
    } else if (verb == "covergone") {
        t->room()->cover.~ScreenCover();
        gLog += ";" + hx(uint32_t(albw::FaderSet::sInstance->list.count));
        t->m138 = nullptr;
    } else if (verb == "grab") {
        albw::Object70B800::sInstance->takeCapture(x(0) != 0);
    } else if (verb == "fadeaway") {
        albw::Object70B800::sInstance->leaveCapture();
    } else if (verb == "putlink") {
        const float at[3] = {albw_f32_from_bits(x(0)), albw_f32_from_bits(x(1)), albw_f32_from_bits(x(2))};
        albw::Object0070FB60::putAt(at, x(3));
    } else if (verb == "again") {
        t->camera->restart();
    } else if (verb == "listen") {
        albw::Object0070B728::connect(albw::Object0070B728::sInstance, t->listener);
    } else if (verb == "exec") {
        (t->*t->state.execute[x(0)])();
    } else if (verb == "event") {
        t->listener.delegate.invoke(nullptr);
    } else if (verb == "gone") {   // the task destroyed, its listener in the test's event or not, or where it is (3)
        if (x(0) != 3)
            t->listener.release();
        if (x(0) == 1)
            gEvent.connect(&t->listener);
        else if (x(0) == 2)   // said to be in one, with none
            t->listener.connected = true;
        gLog += ";" + hx(uint32_t(gEvent.slots.count));
        t->~TaskFileSelect();
        gLog += ";" + hx(uint32_t(gEvent.slots.count));
        gTitle = nullptr;
    } else if (verb == "give") {
        gLog += ";" + hx(save->giveCurrent());
    } else if (verb == "hand") {
        gLog += ";" + hx(save->handOut());
    } else if (verb == "set") {
        gStopping = x(0) < 3;   // past the third slot only ours stops, with no line
        save->setCurrent(x(0));
    } else if (verb == "screens") {
        albw::FileSelectScreens::sInstance->makeScreens();
    } else if (verb == "order") {
        albw::Object007142C8::sInstance->load(save->current->bytes() + 0x360);
    } else if (verb == "frames") {
        for (uint32_t i = 0; i < x(0); ++i)
            albw::Object70B800::sInstance->stepNodes();
    } else if (verb == "attach") {
        attach();
    } else if (verb == "drop") {
        albw::Object70B800::sInstance->dropCapture(x(0) != 0);
    } else if (verb == "finish") {   // 0x001B6B38 on screen n, told to go (next v) from the state s
        FileSelectScreens& f = *FileSelectScreens::sInstance;
        albw::UiNode4B9A10* const all[] = {f.title, f.logo, f.file, f.guide, f.files, f.frame, f.backdrop};
        all[x(0)]->state = int8_t(x(1));
        all[x(0)]->next = int8_t(x(2));
        gLog += ";" + hx(all[x(0)]->finish());
    } else if (verb == "end") {   // 0x00231340 alone: a play of mode m, index i, with a layout or none
        albw::LayoutPlay p;
        p.mode = int16_t(x(0));
        p.index = int16_t(x(1));
        p.layout = x(2) ? anim_ops::gHolders.at(x(2) - 1) : nullptr;
        p.finish();
    } else if (verb == "put") {
        const std::string& what = words.at(1);
        const uint32_t v = x(1), v2 = x(2), v3 = x(3);
        albw::GameInput* const in = albw::GameInput::sInstance;
        if (what == "trig") in->wrapper(3)->base.padTrig = v;
        else if (what == "touch") in->wrapper(3)->base.pointerFlag = v;
        else if (what == "m25") albw::EngineSingleton::sInstance->m25 = uint8_t(v);
        else if (what == "m22") albw::EngineSingleton::sInstance->m22 = uint8_t(v);
        else if (what == "cur") albw::EngineSingleton::sInstance->m28 = v ? t : nullptr;
        else if (what == "logo") { t->logo->state = int8_t(v); t->logo->m194 = uint8_t(v2); t->logo->m195 = uint8_t(v3); }
        else if (what == "quiet") {   // a logger with nothing to tell (0x00352210 returns at once): the scene's (1), the room's (2)
            static albw::StateTimeline quiet;
            t->state.timeline = v & 1 ? &quiet : nullptr;
            t->room()->state.timeline = v & 2 ? &quiet : nullptr;
        }
        else if (what == "fast") t->room()->mE8 = uint8_t(v);
        else if (what == "path") {   // the camera's path: how long (none: ffffffff), and how far along it is
            std::memcpy(gPath.bytes + 8, &v, 4);
            t->camera->animation = v == 0xFFFFFFFF ? albw::display::H3dAnimationRef() : albw::display::H3dAnimationRef{&gPath.file, {0, 0}};
            t->camera->m8C = albw_f32_from_bits(v2);
        }
        else if (what == "seed") sead::GlobalRandom::sInstance->init(v);
        else if (what == "busy") { gWorld->m60 = uint8_t(v); gWorld->m61 = uint8_t(v2); }
        else if (what == "kind")   // the map's current kind, as the world's loader leaves it
            albw::Object0070C8E0::sInstance->m40 = &albw::Object0070C8E0::sInstance->kinds[v];
        else if (what == "at") { t->roomE0.kind = int8_t(v); t->roomE0.number = int32_t(v2); }
        else if (what == "slot") t->slot13C = v;
        else if (what == "story") {   // the event flag v of the chosen save: v2
            const uint32_t bit = albw::flagBit(uint16_t(v));
            uint8_t& byte = albw::SaveData::sInstance->files.slots[t->slot13C].bytes()[0x40 + (bit >> 3)];
            byte = uint8_t(v2 ? byte | 1u << (bit & 7) : byte & ~(1u << (bit & 7)));
        }
        else if (what == "shown") {   // the ring: its first and count, then each room
            auto& s = t->room()->shown;
            s.first = int32_t(v);
            s.count = int32_t(v2);
            for (int32_t i = 0; i < s.count; ++i) {
                s.at(i).kind = int8_t(x(3 + 2 * size_t(i)));
                s.at(i).number = int32_t(x(4 + 2 * size_t(i)));
            }
        }
        else if (what == "coverat") {   // its frames left, and whether it is held
            albw::ScreenCover& c = t->room()->cover;
            c.m10 = uint16_t(v);
            c.m12 = uint16_t(v2);
            c.m14 = uint16_t(v3);
            c.paused = uint8_t(x(4));
        }
        else if (what == "link") {   // 0 no object, 1 it and the Player, 2 it alone
            gLink.m10 = v == 1 ? &gPlayer : nullptr;
            albw::Object0070FB60::sInstance = v ? &gLink : nullptr;
        }
        else if (what == "areas") {   // n areas: the first with both its places' objects, then the second's, then the first's alone
            gHasAreas = true;
            for (int i = 0; i < 3; ++i) {
                static albw::Object70BB18Entry* all[3] = {&gAreas[0], &gAreas[1], &gAreas[2]};
                gAreas[i].m20 = i != 1 ? &gFirst[i] : nullptr;
                gAreas[i].m24 = i != 2 ? &gSecond[i] : nullptr;
                for (int k = 0; k < 2; ++k) {
                    albw::Object006E62DC& o = k == 0 ? static_cast<albw::Object006E62DC&>(gFirst[i]) : gSecond[i];
                    o.distance = 4.8f + float(i);
                    o.way[0] = 0.25f * float(i + 1), o.way[1] = -0.7f, o.way[2] = 0.1f + float(k);
                }
                albw::Object70BB18::sInstance->m98 = all;
            }
            albw::Object70BB18::sInstance->m90 = int32_t(v);
        }
        else if (what == "heard") {   // the listener said to be in a list (v), and in the event (v2)
            t->listener.release();
            if (v2) {
                t->listener.node.list = &gEvent.slots;
                gEvent.slots.pushBack(&t->listener.node);
            }
            t->listener.connected = v != 0;
        }
        else if (what == "reach") gReached = v != 0;
        else if (what == "here") { gWorld->room.kind = int8_t(v2); albw::Object00709DF8::sInstance = v ? gWorld : nullptr; }
        else if (what == "m144") t->m144 = uint8_t(v);
        else if (what == "step") t->step = uint8_t(v);
        else if (what == "stage") FileSelectScreens::sInstance->logo->stage = v;
        else if (what == "state") {   // screen v2's state and next
            FileSelectScreens& f = *FileSelectScreens::sInstance;
            albw::UiNode4B9A10* const all[] = {f.title, f.logo, f.file, f.guide, f.files, f.frame, f.backdrop};
            all[v]->state = int8_t(v2);
            all[v]->next = int8_t(v3);
        } else if (what == "capture") {
            albw::Object70B800::sInstance->capture->state = int8_t(v);
            albw::Object70B800::sInstance->capture->next = int8_t(v2);
            uint32_t& shown = albw::Object70B800::sInstance->capture->m18;
            shown = (shown & ~1u) | (v3 == 0);
        } else if (what == "flags") {   // the render singleton's +0x2C1B and +0x2C1F, and a count in its second pool
            albw::display::RenderSingleton& r = *albw::display::RenderSingleton::sInstance;
            r.m2C18[3] = uint8_t(v);
            r.m2C18[7] = uint8_t(v2);
            r.poolB.array.ptrNum = int32_t(v3);
        } else if (what == "objects") {   // the objects a save is handed out to: a bit each, else none
            albw::Object0070B728::sInstance = v & 1 ? gLive : nullptr;
            albw::Object00711010::sInstance = v & 2 ? &gPart : nullptr;
            albw::Object007142C8::sInstance = v & 4 ? &gOrder : nullptr;
            albw::Object0070D858::sInstance = v & 8 ? &gOther : nullptr;
            albw::StreetPassMgr::sPlay = v & 0x10 ? &gPlaying : nullptr;
        } else if (what == "maps") {   // the object at 0x0070C8E0, each kind with v maps, or none (ffffffff)
            static albw::Object0070C8E0 kinds;
            for (albw::MapKind& k : kinds.kinds)
                k.m00 = int32_t(v);
            kinds.m40 = &kinds.kinds[0];
            albw::Object0070C8E0::sInstance = v == 0xFFFFFFFF ? nullptr : &kinds;
        } else if (what == "lose") {   // a singleton taken away
            switch (v) {
            case 0: albw::FaderSet::sInstance = nullptr; break;
            case 1: albw::GameInput::sInstance = nullptr; break;
            case 2: albw::display::RenderSingleton::sInstance = nullptr; break;
            case 3: FileSelectScreens::sInstance = nullptr; break;
            case 4: t->camera = nullptr; break;
            case 5: t->m138 = nullptr; break;
            case 6: albw::Object70B800::sInstance->capture = nullptr; break;
            case 7: albw::Object70B800::sInstance = nullptr; break;
            case 8: t->logo = nullptr; break;
            case 9: albw::SaveData::sInstance = nullptr; break;
            case 0xA: albw::FaderSet::sInstance->tasks[2] = nullptr; break;
            case 0xB: albw::Object00709DF8::sInstance = nullptr; break;
            case 0xC: albw::Object0070B728::sInstance = nullptr; break;
            case 0xD: albw::Object70BB18::sInstance = nullptr; break;
            case 0xE: sead::GlobalRandom::sInstance = nullptr; break;
            case 0xF: t->room()->m00 = nullptr; break;
            }
        } else {
            std::fprintf(stderr, "title_ops: nothing called %s\n", what.c_str());
            std::exit(2);
        }
        answer = "-";
        gStopping = false;
        return true;
    } else if (!wayOp(verb, words, x, t, gLog) && !infoOp(verb, words, x, gLog) && !buttonOp(verb, words, x, gLog) && !choiceOp(verb, words, x, gLog)) {
        std::fprintf(stderr, "title_ops: no %s\n", verb.c_str());
        std::exit(2);
    }
    answer = line();
    gStopping = false;
    return true;
}

}  // namespace title_ops
}  // namespace objtest

#endif
