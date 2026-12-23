// Our side of startup_play_screen.py's 'rpl' (which says what the words are): the play screen, its hearts and its keys.
#ifndef ALBW_TESTS_OBJECTS_PLAY_SCREEN_OPS_H
#define ALBW_TESTS_OBJECTS_PLAY_SCREEN_OPS_H

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "first_ops.h"
#include "game/common/object_00709df8.h"
#include "game/common/play_screen.h"
#include "game/layout/draw.h"
#include "game/layout/pane_walk.h"
#include "game/player/player.h"
#include "layout_anim_ops.h"
#include "window_ops.h"

namespace objtest {
namespace play_screen_ops {

using h_ops::hx;
using albw::PlayScreen;

inline PlayScreen* gScreen = nullptr;
inline albw::LayoutHolder* gMaking = nullptr;   // the screen's layout, from its first call for a gauge on
inline std::string gLog;
inline albw::player::Player& gPlayer = *::new albw::player::Player;   // never taken out: his end tells the sound system
inline albw::Object0070FB60 gLink;
inline albw::Object007142C8 gUi;
struct Guide : albw::UiNode {};
inline Guide gGuide;
inline albw::Object00709DF8 gRoom;
struct Noter : sead::IDelegate {
    void invoke() override { gLog += ";1"; }
};
inline Noter gNoter;

inline void note(uint32_t at, std::initializer_list<uint32_t> args) {
    gLog += ";" + hx(at);
    for (uint32_t a : args)
        gLog += "," + hx(a);
}
inline uint32_t crc(const std::string& s) { return window_ops::crc(s.data(), s.size()); }
inline uint32_t bits(float v) { return albw_f32_bits(v); }

inline albw::EnergyGauge* gaugeAt(int i) {
    return i < gScreen->gauges.array.ptrNum ? static_cast<albw::EnergyGauge*>(gScreen->gauges.array.ptrs[i]) : nullptr;
}
inline uint32_t which(const albw::EnergyGauge* g) {
    for (int i = 0; gScreen && g && i < 2; ++i)
        if (gaugeAt(i) == g)
            return uint32_t(i);
    return 9;
}

inline void answers(bool on) {
    static const albw::PlayScreenParts stops = albw::gPlayScreenParts;
    albw::gPlayScreenParts = stops;
    if (!on)
        return;
    albw::PlayScreenParts& p = albw::gPlayScreenParts;
    p.makeGauge = [](albw::LayoutHolder* screen, const sead::SafeString& name) -> albw::EnergyGauge* {
        void* const block = sead::allocFromCurrentHeap(albw::EnergyGauge::k3dsSize, sizeof(albw::EnergyGauge));
        if (!block)
            return nullptr;
        gMaking = gMaking ? gMaking : screen;
        note(0x0031C7D4, {screen == gMaking, window_ops::crc(name.cstr(), std::strlen(name.cstr()))});
        return new (block) albw::EnergyGauge(sead::Heap::address3ds(block));
    };
    p.makePrompt = [](albw::LayoutHolder* screen, const sead::SafeString& name) -> albw::ActionPrompt* {
        void* const block = sead::allocFromCurrentHeap(albw::ActionPrompt::k3dsSize, sizeof(albw::ActionPrompt));
        if (!block)
            return nullptr;
        note(0x00199554, {screen == gMaking, window_ops::crc(name.cstr(), std::strlen(name.cstr()))});
        return new (block) albw::ActionPrompt();
    };
    p.showGauge = [](albw::EnergyGauge* g, bool on_) { note(0x0031C064, {gScreen ? which(g) : g != nullptr, on_}); };
    p.setGauge = [](albw::EnergyGauge* g) { note(0x0031C3A4, {which(g)}); };
    p.asidePrompt = [](albw::ActionPrompt* q) { note(0x00199500, {q == gScreen->prompt}); };
    p.backPrompt = [](albw::ActionPrompt* q) { note(0x001994AC, {q == gScreen->prompt}); };
}

inline std::string node(const albw::UiNode& n) {
    return "," + hx(uint8_t(n.before)) + "." + hx(uint8_t(n.state)) + "." + hx(uint8_t(n.next)) + "." + hx(n.m18);
}
inline std::string play(const albw::LayoutPlay& p, const albw::LayoutHolder* h) {
    return "," + hx(uint16_t(p.mode)) + "." + hx(uint16_t(p.index)) + "." + hx(bits(p.from)) + "." + hx(p.layout ? p.layout == h : 2);
}
inline std::string anims(const albw::LayoutHolder* h) {
    if (!h)
        return ",-";
    std::string out = hx(h->flags);
    for (uint32_t i = 0; i < h->animCount; ++i) {
        const albw::LayoutAnim& a = h->anims[i];
        for (uint32_t v : {bits(a.frame), bits(a.lastFrame), bits(a.speed), bits(a.frames), uint32_t(a.turns), uint32_t(a.loop), uint32_t(a.started), uint32_t(a.playing)})
            out += "," + hx(v);
        out += "," + hx(bits(a.sentFrame));
        if (a.anim)
            out += "," + hx(bits(a.anim->frame)) + "," + hx(a.anim->enabled);
    }
    return "," + hx(crc(out));
}

inline std::vector<const nw::lyt::Pane*> panes(const nw::lyt::Layout& layout) {
    std::vector<const nw::lyt::Pane*> todo{layout.rootPane}, out;
    while (!todo.empty()) {
        const nw::lyt::Pane* const p = todo.back();
        todo.pop_back();
        out.push_back(p);
        for (const nw::lyt::ListLink* l = p->children.prev; l != &p->children; l = l->prev)
            todo.push_back(static_cast<const nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner);
    }
    return out;
}

inline nw::lyt::Pane* firstPicture() {
    for (const nw::lyt::Pane* p : panes(*gScreen->m1C->layout))
        if (p->typeInfo3ds() == 0x00714C94)
            return const_cast<nw::lyt::Pane*>(p);
    return nullptr;
}

// Heart i's part; from 0x300 on the screen's own parts, the tree's last first.
inline nw::lyt::GameParts* partOf(uint32_t i) {
    if (i < 0x300)
        return static_cast<nw::lyt::GameParts*>(static_cast<albw::StillHeart*>(gScreen->hearts->still.array.ptrs[i])->part);
    for (const nw::lyt::Pane* p : panes(*gScreen->m1C->layout))
        if (p->typeInfo3ds() == 0x0070B884 && i-- == 0x300)
            return static_cast<nw::lyt::GameParts*>(const_cast<nw::lyt::Pane*>(p));
    return nullptr;
}
// That part and the panes under it, the last of a pane's children first.
inline std::vector<nw::lyt::Pane*> inPart(uint32_t i) {
    const nw::lyt::Pane* const part = partOf(i);
    std::vector<nw::lyt::Pane*> out;
    for (const nw::lyt::Pane* p : panes(*gScreen->m1C->layout))
        for (const nw::lyt::Pane* up = p; up; up = up->parent)
            if (up == part)
                out.push_back(const_cast<nw::lyt::Pane*>(p));
    return out;
}
inline std::string bytesOf(const void* at, size_t n) {
    std::string out;
    char two[3];
    for (size_t i = 0; i < n; ++i) {
        std::snprintf(two, sizeof two, "%02x", static_cast<const uint8_t*>(at)[i]);
        out += two;
    }
    return out;
}

inline std::string state(bool whole) {
    if (!gScreen)
        return ";none";
    const PlayScreen& s = *gScreen;
    const albw::LayoutHolder* const main = s.m1C;
    const std::vector<const nw::lyt::Pane*> all = panes(*main->layout);
    const auto order = [&](const void* p) {
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i] == p)
                return uint32_t(i);
        return 0xFFFFu;
    };
    std::string out = ";s" + node(s);
    for (const albw::LayoutPlay* p : {&s.in, &s.out, &s.rowMove, &s.m11C, &s.upDown, &s.mask, &s.arrow, &s.arrowLoop})
        out += play(*p, main);
    for (uint32_t v : {uint32_t(s.m48.count), uint32_t(s.gauges.array.ptrNum), uint32_t(s.m174), uint32_t(s.otherKeys), uint32_t(s.firstKeys), uint32_t(s.flags),
                       uint32_t(uint8_t(s.powerUp)), s.gauge ? which(s.gauge) : 0xF})
        out += "," + hx(v);
    out += anims(main) + "," + hx(order(s.position));
    for (int i = 0; i < 2; ++i)
        if (const albw::EnergyGauge* const g = gaugeAt(i)) {
            out += ";g" + node(*g) + play(g->comeIn, g->m1C) + play(g->color, g->m1C) + play(g->action, g->m1C);
            for (uint32_t v : {uint32_t(uint8_t(g->state50)), uint32_t(g->follows), uint32_t(g->powersUp), uint32_t(g->m10 == &s)})
                out += "," + hx(v);
            out += anims(g->m1C);
            if (g->m1C) {
                std::string own;
                anim_ops::layoutState(own, *g->m1C->layout);
                out += "," + hx(crc(own));
            }
            if (const albw::Object0070B728* const e = albw::Object0070B728::sInstance)
                out += "," + hx(e->m44 == &g->event) + "," + hx(g->event.waits());
        }
    if (s.prompt)
        out += ";p" + node(*s.prompt) + "," + hx(s.prompt->flags);
    for (const albw::SmallKey* k : s.keys)
        if (k)
            out += ";k" + node(*k) + play(k->inOut, k->m1C) + play(k->look, k->m1C) + "," + hx(k->kind) + "," + hx(order(k->part)) + "," + hx(order(k->row)) + anims(k->m1C);
    for (const albw::FullHeartEffect& e : s.flashes)
        out += ";e" + node(e) + play(e.flash, e.m1C) + anims(e.flash.layout);
    if (s.hearts) {
        const auto& h = static_cast<const albw::PlayHeartRow&>(*s.hearts);
        out += ";h" + node(h) + play(h.move, main);
        for (uint32_t v : {uint32_t(h.still.array.ptrNum), uint32_t(h.at), uint32_t(h.to), uint32_t(h.shownMax), uint32_t(h.shownLife), bits(h.speed), uint32_t(h.flags),
                           uint32_t(uint8_t(h.reads)), uint32_t(h.flashes == s.flashes), window_ops::crc(h.places, sizeof h.places)})
            out += "," + hx(v);
        std::vector<const void*> parts;
        for (int i = 0; i < h.still.array.ptrNum; ++i)
            parts.push_back(static_cast<const albw::StillHeart*>(h.still.array.ptrs[i])->part);
        for (int i = 0; i < h.still.array.ptrNum; ++i) {
            const auto& k = *static_cast<const albw::StillHeart*>(h.still.array.ptrs[i]);
            out += ";" + hx(k.full) + node(k) + play(k.look, k.m1C) + anims(k.m1C);
            const auto& p = *static_cast<const nw::lyt::GameParts*>(k.part);
            for (uint32_t v : {order(&p), p.batch ? uint32_t(p.batch == h.fullOnes ? 0 : 1) : 2u, p.shown.max, uint32_t(p.drawnByFirst), uint32_t(p.drawsForOthers)})
                out += "," + hx(v);
        }
        const albw::FillingHeart& f = *h.filling;
        out += ";f" + node(f);
        for (const albw::LayoutPlay* p : {&f.in, &f.out, &f.change, &f.beat, &f.life, &f.m80, &f.m8C})
            out += play(*p, f.m1C);
        for (uint32_t v : {bits(f.speed), uint32_t(f.quarters), uint32_t(f.flags), f.heartState.count, uint32_t(uint8_t(f.heartState.current)), uint32_t(uint8_t(f.heartState.previous))})
            out += "," + hx(v);
        out += anims(f.m1C);
        for (const albw::PartsBatch* b : {h.fullOnes, h.emptyOnes}) {
            if (!b) {
                out += ";-";
                continue;
            }
            const auto index = [&](const void* p) {
                for (size_t i = 0; i < parts.size(); ++i)
                    if (parts[i] == p)
                        return uint32_t(i);
                return 0xFFu;
            };
            const auto part = [&](void* p) { return index(static_cast<const nw::lyt::Parts*>(static_cast<nw::lyt::GameParts*>(p))); };
            out += ";" + hx(b->first ? part(b->first) : 0xFE) + "," + hx(uint32_t(b->others.ptrNum)) + "," + hx(uint32_t(b->drawnNum)) + "," + hx(uint32_t(b->drawnMax));
            for (int i = 0; i < b->others.ptrNum; ++i)
                out += "." + hx(part(b->others.ptrs[i]));
        }
    }
    std::string own;
    uint32_t parts = 0;
    for (const nw::lyt::Pane* p : all) {
        if (p->typeInfo3ds() != 0x0070B884)
            continue;
        const auto& g = *static_cast<const nw::lyt::GameParts*>(p);
        const uint32_t batch = !g.batch ? 0 : s.hearts && g.batch == s.hearts->fullOnes ? 1 : s.hearts && g.batch == s.hearts->emptyOnes ? 2 : 9;
        own += hx(batch) + "," + hx(g.shown.max) + "," + hx(g.drawnByFirst) + "," + hx(g.drawsForOthers) + ";";
        ++parts;
    }
    out += ";" + hx(parts) + "," + hx(crc(own));
    std::string log;
    anim_ops::layoutState(log, *main->layout);
    out += ";";
    if (whole) {
        for (size_t at = 0; at != std::string::npos;) {
            const size_t end = log.find(';', at);
            out += hx(crc(log.substr(at, end == std::string::npos ? end : end - at)) & 0xFFFF) + ".";
            at = end == std::string::npos ? end : end + 1;
        }
    } else {
        out += hx(crc(log));
    }
    for (const auto& list : albw::Object70B800::sInstance->mF1C) {
        out += "," + hx(uint32_t(list.array.ptrNum));
        for (int32_t i = 0; i < list.array.ptrNum && i < 4; ++i)
            out += "." + hx(list.array.ptrs[i] == main);
    }
    if (const albw::sound::SoundSystem* const y = albw::sound::SoundSystem::sInstance; y && y->ring40) {
        out += ";r";
        for (uint32_t v : y->ring40->m68)
            out += "," + hx(v);
    }
    return out;
}

inline void steps(uint32_t n) {
    for (uint32_t i = 0; i < n; ++i) {
        for (auto& list : albw::Object70B800::sInstance->mF1C)
            list.array.ptrNum = 0;
        gScreen->step();
        gScreen->update();
        if (i < n - 1)
            gLog += state(false);
    }
}

[[noreturn]] inline void unknown(const std::string& what) {
    std::fprintf(stderr, "pl: nothing called %s\n", what.c_str());
    std::exit(2);
}

inline uint32_t runDo(const std::string& what) {
    PlayScreen& s = *gScreen;
    if (what == "back") s.bringBack();
    else if (what == "leave") s.leave();
    else if (what == "arrive") return s.arrive();
    else if (what == "finish") return s.finish();
    else if (what == "hide") s.hide();
    else if (what == "in") s.startIn();
    else if (what == "shown") s.shown();
    else if (what == "setup") s.setUp();
    else if (what == "keys") s.followKeys();
    else if (what == "room") s.showForRoom();
    else if (what == "place") s.placeMade();
    else if (what == "hearts") s.readHeartsAgain();
    else if (what == "fails") s.gaugeFails();
    else if (what == "bring") s.bringGauge();
    else if (what == "point") s.pointAtGauge();
    else if (what == "start") s.startGauge();
    else if (what == "away") s.leaveGauge();
    else if (what == "power") s.stepPowerUp();
    else unknown(what);
    return 0;
}

inline uint32_t runRow(const std::string& what, uint32_t a, uint32_t b) {
    auto& h = static_cast<albw::PlayHeartRow&>(*gScreen->hearts);
    if (what == "setall") h.setAll();
    else if (what == "follow") h.follow();
    else if (what == "arrive") h.arrive();
    else if (what == "flash") h.flash(int32_t(a));
    else if (what == "goto") h.goTo(int32_t(a));
    else if (what == "place") h.HeartRow::placeRow();
    else if (what == "placeown") h.placeRow();
    else if (what == "reads") return h.HeartRow::readsLife();
    else if (what == "move") h.setMove(a ? gScreen->m1C : nullptr, int16_t(b));
    else if (what == "update") h.update();
    else if (what == "step") h.step();
    else if (what == "in") h.startIn();
    else if (what == "ended") return h.inEnded();
    else if (what == "shown") h.shown();
    else if (what == "out") h.startOut();
    else if (what == "hide") h.hide();
    else if (what == "life") return uint32_t(h.life());
    else if (what == "most") return uint32_t(h.maxLife());
    else unknown(what);
    return 0;
}

inline bool op(const std::string& op_, const std::vector<std::string>& w, sead::Heap* heap, sead::TaskMgr* tm, std::string& answer) {
    if (op_ != "rpl")
        return false;
    const auto x = [&](size_t i) { return i < w.size() ? uint32_t(std::stoul(w[i], nullptr, 16)) : 0u; };
    const auto f = [&](size_t i) {
        const uint32_t v = x(i);
        float out;
        std::memcpy(&out, &v, 4);
        return out;
    };
    const std::string& verb = w.at(0);
    const std::string what = w.size() > 1 ? w[1] : "";
    PlayScreen* const s = gScreen;
    albw::PlayHeartRow* const h = s ? static_cast<albw::PlayHeartRow*>(s->hearts) : nullptr;
    gLog.clear();
    const auto still = [&](uint32_t i) { return static_cast<albw::StillHeart*>(h->still.array.ptrs[i]); };
    const auto say = [&](uint32_t got, bool whole = false) { answer = hx(got) + gLog + state(whole) + ";" + hx(heap->getFreeSize()); };
    answer = "-";
    sead::ScopedCurrentHeapSetter current(heap);

    if (verb == "answers") {
        answers(x(1));
    } else if (verb == "names") {   // ours are made as they are used
    } else if (verb == "link") {
        using Link = albw::Object0070FB60;
        Link::sInstance = what == "none" ? nullptr : &gLink;
        gLink.m10 = nullptr;
        if (what == "none" || what == "nobody")
            return true;
        gLink.m10 = &gPlayer;
        gPlayer.m598 = uint8_t(x(1));
        gPlayer.m599 = uint8_t(x(2));
        gPlayer.part40C.m25 = uint8_t(x(3));
        gPlayer.part40C.m24 = uint8_t(x(4));
        gPlayer.part40C.m28[0x26] = int32_t(x(5));
    } else if (verb == "events") {
        if (w.size() < 2)
            albw::Object0070B728::createInstance(nullptr);
        else if (what == "none")
            albw::Object0070B728::sInstance = nullptr;
        else
            albw::Object0070B728::sInstance->setFlag(0xEC, x(1) != 0);
    } else if (verb == "guide") {
        albw::Object007142C8::sInstance = what == "none" ? nullptr : &gUi;
        gUi.itemGuide = nullptr;
        if (what != "none" && what != "bare") {
            gGuide.state = int8_t(x(1));
            gGuide.next = int8_t(x(2));
            gUi.itemGuide = &gGuide;
        }
    } else if (verb == "room") {
        albw::Object00709DF8::sInstance = what == "none" ? nullptr : &gRoom;
        if (what != "none") {
            gRoom.room.kind = int8_t(x(1));
            gRoom.room.number = int32_t(x(2));
        }
    } else if (verb == "gauge") {
        albw::EnergyGauge& g = *gaugeAt(int(x(1)));
        g.m1C = g.comeIn.layout = anim_ops::gHolders.at(x(2) - 1);
        g.comeIn.index = 0;
    } else if (verb == "stand") {
        gaugeAt(int(x(1)))->state50 = int8_t(x(2));
    } else if (verb == "put") {
        const auto set = [&](const char* name, auto& field) {
            if (what == name)
                field = static_cast<std::remove_reference_t<decltype(field)>>(x(2));
            return what == name;
        };
        bool done = set("flags", s->flags) || set("power", s->powerUp) || set("other", s->otherKeys) || set("first", s->firstKeys) || set("state", s->state) ||
            set("next", s->next) || (s->gauge && set("follows", s->gauge->follows));
        if (what == "speed" || what == "fspeed") {
            (what == "speed" ? h->speed : h->filling->speed) = f(2);
            done = true;
        }
        done = done || set("at", h->at) || set("to", h->to) || set("most", h->shownMax) || set("life", h->shownLife) || set("hflags", h->flags) || set("reads", h->reads) ||
            set("moves", h->move.index) || set("quarters", h->filling->quarters) || set("fflags", h->filling->flags) || set("fstate", h->filling->state) ||
            set("bindex", h->filling->beat.index) || set("kindex", s->keys[0]->inOut.index) ||
            set("hbits", h->m18) || set("fbits", h->filling->m18) || set("sbits", still(0)->m18) || set("sstate", still(0)->state) || set("snext", still(0)->next) || set("room", h->fullOnes->others.ptrNumMax) || set("measured", h->fullOnes->drawnMax) ||
            set("fnext", h->filling->next) || set("machine", h->filling->heartState.current) || set("hstate", h->state) || set("hnext", h->next);
        if (!done)
            unknown(what);
    } else if (verb == "anim") {
        albw::LayoutAnim& a = s->m1C->anims[x(1)];
        if (x(2) == 0x35)
            a.playing = uint8_t(x(3));
        else
            (x(2) == 0x14 ? a.frame : x(2) == 0x1C ? a.speed : a.frames) = f(3);
    } else if (verb == "lose") {
        if (what == "hearts") s->hearts = nullptr;
        else if (what == "gauge") s->gauge = nullptr;
        else if (what == "prompt") s->prompt = nullptr;
        else if (what == "position") s->position = nullptr;
        else if (what == "flashes") h->flashes = nullptr;
        else if (what == "sound") albw::sound::SoundSystem::sInstance = nullptr;
        else if (what == "ring") albw::sound::SoundSystem::sInstance->ring40 = nullptr;
        else if (what == "stills") h->still.array.ptrNum = 0;
        else if (what == "gauges") s->gauges.array.ptrNum = 0;
        else if (what == "beat") h->filling->beat.layout = nullptr;
        else if (what == "batch") (x(2) ? h->emptyOnes : h->fullOnes) = nullptr;
        else if (what == "away") h->fullOnes->drawn = nullptr;
        else if (what == "first") h->fullOnes->first = nullptr;
        else if (what == "bytes") static_cast<nw::lyt::GameParts*>(still(x(2))->part)->shown = {};
        else if (what == "under") h->m10 = nullptr;
        else if (what == "moves") h->move.layout = nullptr;
        else if (what == "flash") s->flashes[x(2)].m1C = nullptr;
        else if (what == "root") (w.at(2) == "still" ? still(x(3))->m1C : w[2] == "fill" ? h->filling->m1C : s->flashes[x(2)].m1C)->layout->rootPane = nullptr;
        else if (what == "holder") still(x(2))->m1C = nullptr;
        else unknown(what);
    } else {
        first_ops::gStopState = tm;
        if (verb == "event") {
            albw::Object0070B728& e = *albw::Object0070B728::sInstance;
            if (what == "ask") {
                e.m10 = 1;
                answer = hx(e.ask(&s->gauge->event));
            } else if (what == "run") {
                e.m44 = &s->gauge->event;
            } else if (what == "note") {
                s->gauge->event.onEnd = &gNoter;
            } else if (what == "endnone") {
                answer = hx(e.endOrWithdraw(nullptr));
            } else {
                unknown(what);
            }
        } else if (verb == "make") {
            void* const block = sead::allocFromCurrentHeap(PlayScreen::k3dsSize, sizeof(PlayScreen));
            gMaking = nullptr;
            gScreen = new (block) PlayScreen(sead::Heap::address3ds(block));
            say(0, true);
        } else if (verb == "see") {
            say(0, true);
        } else if (verb == "steps") {
            steps(x(1));
            say(0);
        } else if (verb == "do") {
            say(runDo(what));
        } else if (verb == "row") {
            say(runRow(what, x(2), x(3)));
        } else if (verb == "fill") {
            albw::FillingHeart& k = *h->filling;
            uint32_t got = 0;
            if (what == "reset") k.reset(x(2), x(3) != 0, x(4) != 0);
            else if (what == "beat") k.setBeating(x(2) != 0, f(3));
            else if (what == "in") k.startIn();
            else if (what == "ended") got = k.inEnded();
            else if (what == "begin") k.startShown();
            else if (what == "shown") k.shown();
            else if (what == "hide") k.hide();
            else if (what == "sound") k.sound();
            else if (what == "to") k.heartState.changeState(int8_t(x(2)));
            else unknown(what);
            say(got);
        } else if (verb == "flash") {
            albw::FullHeartEffect& e = s->flashes[x(1)];
            if (w.at(2) == "in") e.startIn();
            else if (w[2] == "hide") e.hide();
            else if (w[2] == "setup") e.setUp(s->m1C, sead::SafeString(w.at(3).c_str()));
            else unknown(w[2]);
            say(0);
        } else if (verb == "batch") {
            albw::PartsBatch& b = *h->fullOnes;
            const uint32_t i = x(2);
            nw::lyt::Pane* const root = still(0)->m1C->layout->rootPane;
            nw::lyt::Pane* const part = i == 0xFF ? nullptr : i == 0x100 ? root : i == 0x200 ? firstPicture() : what == "new" || what == "clear" ? nullptr : partOf(i);
            if (what == "first") b.setFirst(part);
            else if (what == "add") b.add(part);
            else if (what == "clear") b.clear();
            else if (what == "new") h->emptyOnes = albw::game_new<albw::PartsBatch>(int32_t(i));
            else unknown(what);
            say(0);
        } else if (verb == "rooms") {
            for (const nw::lyt::Pane* p : panes(*s->m1C->layout))
                if (p->typeInfo3ds() == 0x0070B884)
                    static_cast<nw::lyt::GameParts*>(const_cast<nw::lyt::Pane*>(p))->roomForShown();
            say(0);
        } else if (verb == "bare") {
            still(x(1))->part->childCount = 0;
            static_cast<nw::lyt::GameParts*>(still(x(1))->part)->roomForShown();
            say(0);
        } else if (verb == "adopt") {
            nw::lyt::Pane* const to = inPart(x(1)).at(1);
            nw::lyt::Pane* const p = partOf(x(2));
            p->parent->removeChild(p);
            to->appendChild(p);
        } else if (verb == "orphan") {
            nw::lyt::Pane* const p = inPart(x(1)).at(x(2));
            p->parent->removeChild(p);
        } else if (verb == "lead") {
            h->fullOnes->first = partOf(x(1));
        } else if (verb == "measure") {
            albw::PartsBatch& b = *h->fullOnes;
            const int32_t kept = b.others.ptrNum;
            b.others.ptrNum = int32_t(x(1));
            b.measure();
            b.others.ptrNum = kept;
            answer = hx(uint32_t(b.drawnNum));
        } else if (verb == "pane") {
            nw::lyt::Pane& p = *inPart(x(1)).at(x(2));
            const std::string& field = w.at(3);
            float* const floats[] = {&p.translate[0], &p.translate[1], &p.translate[2], &p.rotate[0], &p.rotate[1], &p.rotate[2], &p.scale[0], &p.scale[1]};
            static const char* const kNames[] = {"tx", "ty", "tz", "rx", "ry", "rz", "sx", "sy"};
            bool done = true;
            if (field == "flags") p.flags = uint8_t(x(4));
            else if (field == "alpha") p.alpha = uint8_t(x(4));
            else if (field == "by") static_cast<nw::lyt::GameParts&>(p).drawnByFirst = uint8_t(x(4));
            else if (field == "for") static_cast<nw::lyt::GameParts&>(p).drawsForOthers = uint8_t(x(4));
            else if (field == "origin") p.basePosition = uint8_t(x(4));
            else if (field == "colors") for (uint32_t i = 0; i < 4; ++i) dynamic_cast<nw::lyt::Picture&>(p).vtxColors[i] = x(4) + i;
            else done = false;
            for (int i = 0; i < 8; ++i)
                if (field == kNames[i]) {
                    *floats[i] = f(4);
                    done = true;
                }
            if (!done)
                unknown(field);
        } else if (verb == "matrix") {
            const std::vector<nw::lyt::Pane*> all = inPart(x(1));
            auto& part = static_cast<nw::lyt::GameParts&>(*all[0]);
            nw::lyt::Pane* const parent = part.parent;
            const uint32_t how = x(2);
            nw::lyt::MatrixContext context(albw::Object70B800::sInstance->matrices);
            context.alpha = f(3);
            context.locationAdjust[0] = 1.5f;
            context.locationAdjust[1] = 0.75f;
            context.adjusts = how & 1;
            context.invisible = how & 2;
            context.transparent = how & 4;
            context.influenced = how & 8;
            if (how & 0x10)
                part.parent = nullptr;
            part.calculateMtx(context, how & 0x20);
            part.parent = parent;
            answer.clear();
            for (const nw::lyt::Pane* p : all) {
                answer += ";" + hx(p->flags) + "," + hx(p->globalAlpha);
                for (float v : p->mtx)
                    answer += "," + hx(bits(v));
            }
            answer += ";" + hx(part.shown.num) + ":" + bytesOf(part.shown.bytes, part.shown.num);
        } else if (verb == "shown") {
            uint8_t bytes[0x40] = {};
            nw::lyt::GameParts::Shown out{0, x(5), bytes};
            nw::lyt::ShownWalk walk(&out);
            for (int i = 0; i < 0x40; ++i)
                walk.own[i] = int8_t(5 + i);
            walk.room = int32_t(x(2));
            walk.start = int32_t(x(3));
            walk.num = int32_t(x(4));
            walk.run(*inPart(x(1))[0]);
            answer = hx(uint32_t(walk.start)) + "," + hx(uint32_t(walk.num)) + "," + hx(out.num) + ";" + bytesOf(walk.own, 0x40) + ";" + bytesOf(bytes, 0x40);
        } else if (verb == "other") {
            albw::PartsBatch& b = *h->fullOnes;
            float mtx[12];
            for (int i = 0; i < 12; ++i)
                mtx[i] = float(i) + 0.5f;
            const int32_t kept = b.drawnNum;
            b.drawnNum = int32_t(x(3));
            answer = hx(b.placeOther(mtx, x(1), x(2)));
            b.drawnNum = kept;
            for (float v : mtx)
                answer += "," + hx(bits(v));
        } else if (verb == "still") {
            albw::showRoot(*still(x(1)), x(2) != 0);
            say(0);
        } else if (verb == "beat") {
            h->filling->beat.setSpeed(f(1));
            say(0);
        } else if (verb == "quiet") {   // 0x00352210 returns at once
            static albw::StateTimeline quiet;
            h->filling->heartState.timeline = &quiet;
        } else {
            unknown(verb);
        }
        first_ops::gStopState = nullptr;
    }
    return true;
}

}  // namespace play_screen_ops
}  // namespace objtest

#endif
