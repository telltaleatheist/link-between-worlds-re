// Our side of the operation of tests/objects/link_step_read.py: Link's own step and its answers.
#include "link_step_ops.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>

#include "crt/arm_float.h"
#include "game/collision/wall_shapes.h"
#include "game/common/object_0070a500.h"
#include "game/common/object_00709df8.h"
#include "game/effect/effect_links.h"
#include "game/effect/sound_links.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/player/effect_slots.h"
#include "game/player/flat_link.h"
#include "game/player/player.h"
#include "game/player/player_model.h"
#include "game/player/player_step.h"
#include "game/player/state_machine.h"
#include "course_ops.h"
#include "link_frame_ops.h"
#include "link_made_ops.h"
#include "link_move_ops.h"
#include "links_ops.h"

namespace objtest {

namespace {

using namespace albw::player;
using albw::WallMemory;
using albw::display::ColorPair;

const PlayerParts gGame = gPlayerParts;   // as the game has them, before any test
const StepParts gGameStep = gStepParts;
std::map<std::string, std::vector<std::vector<std::string>>> gSays;
uint32_t gStandIn;   // 1: what a wall found leaves is cleared before the state is compared
sead::ListNode gNodes[6];
std::vector<albw::LineAnswer> gTells;   // what the ball's listener is told next

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
uint32_t number(const std::string& s) { return uint32_t(std::stoul(s, nullptr, 16)); }
std::string words(const float* v, int n) {
    std::string out;
    for (int i = 0; i < n; ++i)
        out += (i ? "," : "") + hex(albw_f32_bits(v[i]));
    return out;
}
std::string word(float v) { return words(&v, 1); }

void put(const std::string& name, uint32_t v) {
    Player& p = *linkMade();
    PlayerContacts* const c = p.m5F4;
    const std::map<std::string, std::pair<void*, size_t>> own = {
        {"wall0", {&p.m5AC.m00[0], 1}}, {"wall2", {&p.m5AC.m00[2], 1}}, {"wall3", {&p.m5AC.m00[3], 1}}, {"wall14", {&p.m5AC.m14, 4}},
        {"fixed", {&p.m6C6, 1}}, {"clothes", {&p.part40C.m28[0x1F], 4}}, {"previous", {p.m614 ? &p.m614->previous : nullptr, 2}},
        {"seen", {p.model ? &p.model->m104 : nullptr, 4}}, {"flatkind", {p.m604->m28 ? &p.m604->m28->mC8 : nullptr, 1}},
        {"lastx", {&p.m368[0], 4}}, {"lasty", {&p.m368[1], 4}}, {"lastz", {&p.m368[2], 4}}};
    const auto it = own.find(name);
    if (it != own.end()) {
        std::memcpy(it->second.first, &v, it->second.second);
        return;
    }
    if (name.compare(0, 3, "c3b") == 0) {
        const uint32_t at = number(name.substr(1));
        float* const threes[] = {c->m3B40, c->m3B4C, c->m3B58, c->m3B64, c->m3B70, c->m3B7C, c->m3B88, c->m3B94};
        if (at < 0x3BA0)
            threes[(at - 0x3B40) / 12][(at - 0x3B40) % 12 / 4] = albw_f32_from_bits(v);
        else if (at == 0x3BA4)
            c->m3BA4 = v;
        else if (at == 0x3BA8)
            c->m3BA8 = int32_t(v);
        else if (at == 0x3BAC)
            c->m3BAC = uint16_t(v);
        else if (at == 0x3BAE)
            c->m3BAE = uint8_t(v);
        else if (at == 0x3BB4)
            c->m3BB4.ptrNum = int32_t(v);
        else
            std::abort();
        return;
    }
    if (name[0] == 'm' && name.find_first_not_of("0123456789abcdef", 1) == std::string::npos && name != "m20" && name != "m7c" && name != "mcd" &&
        linkMovePut(*p.m604, number(name.substr(1)), v))
        return;
    linkFramePut(name, p, v);
}

// What `call` was given noted, with his place and speed, and its next answer done.
uint32_t called(const std::string& call, const std::string& given, float* out = nullptr) {
    const Player& p = *linkMade();
    linksLog() += (linksLog().empty() ? "" : " ") + call + ":" + given + ":" + words(p.m3D0, 3) + "," + words(p.m3DC, 3);
    auto& says = gSays[call];
    if (says.empty())
        return 0;
    const std::vector<std::string> w = says[0];
    if (says.size() > 1)
        says.erase(says.begin());
    uint32_t back = 0;
    for (size_t i = 0; i < w.size(); i += 2) {
        if (w[i] == "ret") {
            back = number(w[i + 1]);
        } else if (w[i] == "out") {
            for (size_t k = 0; out && k < 3; ++k)
                out[k] = albw_f32_from_bits(number(w[i + 1 + k]));
            i += 2;
        } else if (w[i] == "tell") {
            const auto v = [&](size_t k) { return number(w.at(i + 1 + k)); };
            albw::LineAnswer a;
            for (size_t k = 0; k < 3; ++k) {
                a.normal[k] = albw_f32_from_bits(v(k));
                a.place[k] = albw_f32_from_bits(v(3 + k));
            }
            a.m1C = albw_f32_from_bits(v(6));
            a.kind = uint16_t(v(7));
            a.m24 = v(8);
            a.number = v(9);
            gTells.push_back(a);
            i += 9;
        } else {
            put(w[i], number(w[i + 1]));
        }
    }
    return back;
}

std::string searched(const WallSearch& s, const PlayerContacts& found) {
    const uint32_t m64[] = {s.m64[0], s.m64[1]};
    std::string out = words(s.at, 3) + "," + words(s.axes[0], 9) + "," + words(s.moves, 2) + "," + words(s.m38, 3) + "," + word(s.m44) + "," + word(s.m48) + "," +
                      word(s.m4C) + "," + words(s.m50, 2) + "," + words(s.m58, 2) + "," + word(s.m60) + "," + hex(m64[0]) + "," + hex(m64[1]) + "," + word(s.m6C) + "," +
                      word(s.m70) + "," + hex(uint32_t(s.count)) + "," + hex(uint32_t(s.room)) + "," + hex(s.m90) + ",";
    char flags[12];
    std::snprintf(flags, sizeof flags, "%02x%02x%02x%02x,", s.m94, s.m95, s.flat, s.free);
    return out + flags + (s.moved ? words(s.moved, 3) : "-") + "," + (!s.m9C ? "0" : s.m9C == &found.m3BA4 ? std::to_string(0x3BA4) : "?") + "," +
           (!s.mA0 ? "0" : s.mA0 == &found.m3BA8 ? std::to_string(0x3BA8) : "?");
}

void answers() {
    gStepParts.gatherFaces = [](const FacesQuestion& q) { called("faces", hex(q.number) + "," + hex(q.kinds) + "," + words(q.to, 3) + "," + words(q.from, 3) + "," + words(q.m2C, 4)); };
    gStepParts.line = [](const albw::LineQuery& q, uint32_t layers) {
        if (q.place || q.m08 || q.number || q.m10 != 0xFFFF || q.mask != 0xFF || q.m18 || q.m24 != 0.0f || q.m29 != 1 || layers != 0xF)
            std::abort();
        return called("line", hex(q.listener == &linkMade()->m604->ask3417D8) + "," + words(q.to, 3) + "," + words(q.from, 3) + "," + hex(q.gathered)) != 0;
    };
    gStepParts.ball = [](const albw::LineQuery& q, float least, float most) {
        const PlayerPart604& moves = *linkMade()->m604;
        if (q.m08 || q.m10 != 0xFFFF || q.m18 || q.m24 != 0.0f || (q.listener && q.listener != &moves.told && q.listener != &moves.ask3417D0))
            std::abort();
        gTells.clear();
        const bool met = called("ball", (q.place ? words(q.place, 3) : "-") + "," + hex(q.listener != nullptr) + "," + hex(q.number) + "," + hex(q.mask) + "," + words(q.to, 3) + "," + words(q.from, 3) + "," +
                                            hex(q.gathered) + "," + hex(q.m29) + "," + word(q.m2C) + "," + words(q.m30, 3) + "," + word(least) + "," + word(most) + "," + hex(moves.m164),
                                q.place) != 0;
        if (q.listener)
            for (const albw::LineAnswer& a : gTells)
                q.listener->met(a);
        return met;
    };
    gStepParts.stand = [](PlayerPart604::Ground& ground, const albw::LineAnswer& on, int32_t below) {
        called("stand", hex(&ground == &linkMade()->m604->ground) + "," + words(on.normal, 3) + "," + word(on.m1C) + "," + hex(on.kind) + "," + hex(on.number) + "," + hex(uint32_t(below)));
    };
    gStepParts.balls = [](PlayerPart604&, int32_t a, int32_t b) { called("balls", hex(uint32_t(a)) + "," + hex(uint32_t(b))); };
    gStepParts.ballsAndEdge = [](PlayerPart604&) { called("edge", ""); };
    gStepParts.corner = [](PlayerPart604&) { called("corner", ""); };
    gStepParts.groundSound = [](uint8_t kind) { called("sound", hex(kind)); };
    gStepParts.search = [](PlayerContacts& found, WallSearch& search) { called("search", searched(search, found)); };
    gStepParts.flatMove = [](PlayerPart604&) { called("flatmove", ""); };
    gStepParts.flatPlace = [](PlayerPart604&) { called("flatplace", ""); };
    gStepParts.flatTurn = [](const WallWay&, float out[3], const float at[3], const WallWay&) { called("turn", words(at, 3), out); };
    gStepParts.flatSize = [](FlatLink&, WallSearch&, int32_t state, int32_t side, float speed, uint16_t kind) {
        called("size", hex(uint32_t(state)) + "," + hex(uint32_t(side)) + "," + word(speed) + "," + hex(kind));
    };
    gStepParts.flatMade = [](FlatLink&) { called("made", ""); };
    gStepParts.flatAhead = [](PlayerContacts&, float out[3], int32_t side, float far) { return called("ahead", hex(uint32_t(side)) + "," + word(far), out) != 0; };
}

std::vector<ColorPair*> colors() {
    const Player& p = *linkMade();
    std::vector<ColorPair*> out{p.model && p.model->instance ? p.model->instance->colors : nullptr};
    for (const EffectSlot* const s : p.m630)
        out.push_back(s && s->set ? s->set->colors : nullptr);
    return out;
}

// What a wall found, or looked for, would have left (link_step_read.py's SHOWN).
void clearShown() {
    Player& p = *linkMade();
    PlayerContacts& c = *p.m5F4;
    for (float* const v : {c.m3B40, c.m3B4C, c.m3B58, c.m3B64, c.m3B70, c.m3B7C, c.m3B88, c.m3B94, p.m5AC.m08, p.m5AC.m18, p.m5AC.m24, p.m5AC.m30, p.m5AC.m3C})
        std::memset(v, 0, 12);
    c.m3BA4 = 0;
    c.m3BA8 = 0;
    c.m3BAC = 0;
    c.m3BAE = 0;
    c.m3BB4.ptrNum = 0;
    p.m5AC.m00[2] = p.m5AC.m00[3] = 0;
    p.m604->m58 = 0.0f;
}

void after(std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    const Player& p = *linkMade();
    if (gStandIn == 1)
        clearShown();
    answer = "0|";
    bool first = true;
    for (const ColorPair* const c : colors()) {
        answer += (first ? "" : ",") + (c ? hex(c->slots[0].m01) + hex(c->slots[1].m01) : "-");
        first = false;
    }
    const WallMemory* const walls = WallMemory::sInstance;
    for (int i = 0; walls && i < 2; ++i) {
        const auto& t = walls->things[i];
        answer += "|" + hex(uint32_t(t.ptrNum)) + ":";
        int n = 0;
        for (const auto* s = t.freeHead; s && n < 6; s = s->next, ++n)
            answer += (n ? "," : "") + hex(uint32_t((reinterpret_cast<const uint8_t*>(s) - static_cast<const uint8_t*>(t.work)) / ptrdiff_t(sizeof(WallMemory::Thing))));
    }
    answer += "|" + hex(walls ? uint32_t(walls->faceCount) : 0);
    answer += "|" + hex(p.effects.m20 ? uint32_t(p.effects.m20->m24) : 0) + "," + hex(p.effects.m24 ? uint32_t(p.effects.m24->m1C) : 0) + "|";
    for (uint32_t i = 0; i < 4; ++i) {
        const albw::PoolEntry40& e = albw::Object70A500::sInstance->pool40->entries[i];
        answer += (i ? "," : "") + hex(e.link != nullptr) + "," + hex(e.number) + "," + hex(e.m3C);
    }
    answer += "|";
    for (int i = 0; i < 6; ++i)
        answer += std::string(i ? "," : "") + (gNodes[i].prev ? "1" : "0") + (gNodes[i].next ? "1" : "0");
    FlatLink* const flat = p.m604->m28;
    albw::display::ModelAnimator* const third = flat ? flat->bodies[3].animators[2] : nullptr;
    if (third) {
        const albw::display::AnimatorPlay& a = *third->plays0.ptr;
        answer += "|" + hex(uint32_t(a.m00)) + "," + word(a.m08) + "," + word(a.m10) + "," + hex(a.m1C) + "," + hex(a.m26);
        flat->bodies[2].animators[2] = flat->bodies[3].animators[2] = nullptr;
    }
    linkMadeLog() = linksLog();
    linksLog().clear();
    linkMadeAnswered(answer, blocks, heaps);
    if (third)
        flat->bodies[2].animators[2] = flat->bodies[3].animators[2] = third;
}

void gone(const std::string& what, Player& p) {
    if (what == "walls") WallMemory::sInstance = nullptr;
    else if (what == "world") albw::Object00709DF8::sInstance = nullptr;
    else if (what == "machine") p.m614 = nullptr;
    else if (what == "contacts") p.m604->contacts = nullptr;
    else if (what == "model") p.model = nullptr;
    else if (what == "hismodel") p.m604->model = nullptr;
    else if (what == "instance") p.model->instance = nullptr;
    else if (what == "flat") p.m604->m28 = nullptr;
    else if (what == "effects") p.effects.m20 = nullptr;
    else if (what == "sounds") p.effects.m24 = nullptr;
    else if (what == "him") p.m604->player = nullptr;
    else if (what == "place") p.m604->place = nullptr;
    else if (what == "last") p.m604->lastPlace = nullptr;
    else if (what == "way") p.m604->angle = nullptr;
    else if (what == "slot") p.slotAt(0x660) = nullptr;
    else if (what == "set") p.slotAt(0x660)->set = nullptr;
    else if (what == "colors") p.model->instance->colors = nullptr;
    else std::abort();
}

}  // namespace

bool linkStepOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "lst")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return number(w.at(i)); };
    const sead::ScopedCurrentHeapSetter current(courseHeap());
    Player& p = *linkMade();
    answer = "-";
    if (verb == "on") {
        gSays.clear();
        gStandIn = 0;
        for (sead::ListNode& n : gNodes)
            n = {};
        answers();
        WallMemory::create();
        for (albw::player::EffectSlot* const thing : p.m630)   // as a stage does
            thing->create(albw::player::gameSlotHost());
    } else if (verb == "put") {
        for (size_t i = 0; i + 1 < w.size(); i += 2)
            put(w[i], x(i + 1));
    } else if (verb == "gone") {
        gone(w.at(0), p);
    } else if (verb == "say") {
        gSays[w.at(0)].emplace_back(w.begin() + 1, w.end());
    } else if (verb == "quiet") {
        gSays.clear();
    } else if (verb == "splash") {
        p.splash = {w.at(0) == "n" ? nullptr : &albw::Object70A500::sInstance->pool40->entries[x(0)], x(1)};
    } else if (verb == "things") {
        for (size_t i = 0; i < 2; ++i)
            for (uint32_t k = 0; k < x(i); ++k)
                WallMemory::sInstance->things[i].emplaceBack();
        WallMemory::sInstance->faceCount = int32_t(x(2));
    } else if (verb == "nodes") {
        for (size_t i = 0, at = 0; i < 2; ++i)
            for (uint32_t k = 0; k < x(i); ++k)
                p.m5F4->lists08[i].pushBack(&gNodes[at++]);
    } else if (verb == "colors") {
        for (ColorPair* const c : colors())
            if (c)
                c->slots[0].m01 = c->slots[1].m01 = uint8_t(x(0));
    } else if (verb == "third") {
        FlatLink& flat = *p.m604->m28;
        flat.bodies[2].animators[2] = flat.bodies[3].animators[2] = x(0) ? flat.bowShoots : nullptr;
    } else if (verb == "bare") {
        albw::display::ModelAnimator& animator = *p.m604->m28->bowShoots;
        animator.table[0] = nullptr;
        animator.plays0.ptr[0].m00 = 1;
        animator.plays0.ptr[0].m08 = albw_f32_from_bits(x(0));
        animator.plays0.ptr[0].m1C = 1;
    } else if (verb == "standin") {
        gStandIn = x(0);
        if (gStandIn)
            gStepParts.search = gGameStep.search;
    } else if (verb == "holds") {
        if (x(0) & 1)
            gStepParts.balls = gGameStep.balls;
        if (x(0) & 2)
            gStepParts.line = gGameStep.line;
        if (x(0) & 4) {
            static const auto noted = gStepParts;
            gStepParts.ball = [](const albw::LineQuery& q, float least, float most) {
                noted.ball(q, least, most);
                return gGameStep.ball(q, least, most);
            };
            gStepParts.gatherFaces = [](const FacesQuestion& q) {
                noted.gatherFaces(q);
                gGameStep.gatherFaces(q);
            };
        }
        if (x(0) & 8)
            gStepParts.ballsAndEdge = [](PlayerPart604& moves) {
                called("edge", "");
                gGameStep.ballsAndEdge(moves);
            };
    } else if (verb == "from") {
        std::copy(p.m3D0, p.m3D0 + 3, p.m368);
    } else if (verb == "head") {
        albw::LinkModel& model = *p.model;
        auto& m = const_cast<albw::display::BchSkeleton*>(model.instance->skeleton)->inverses[model.joints.head];
        for (size_t i = 0; i < 3; ++i)
            m[3 + 4 * i] = albw_f32_from_bits(x(i));
    } else if (verb == "joined") {
        gPlayerParts.step = gGame.step;
    } else {
        linksLog().clear();
        if (verb == "step") {
            for (uint32_t i = 0; i < (w.size() > 1 ? x(1) : 1); ++i)
                p.m604->step(int32_t(x(0)));
        } else if (verb == "hold") {
            p.m604->hold(x(0) != 0, x(1) != 0);
        } else if (verb == "light") {
            p.lightBy(int32_t(x(0)), int32_t(x(1)));
        } else if (verb == "splashin") {
            p.splashIn(x(0) != 0, int32_t(x(1)));
        } else if (verb == "body") {
            p.m604->m28->setBody(int32_t(x(0)));
        } else {
            std::abort();
        }
        after(answer, blocks, heaps);
    }
    return true;
}

}  // namespace objtest
