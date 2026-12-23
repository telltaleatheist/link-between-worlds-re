// Our side of actor_make.py's operations, run from startup_cli.cpp.
#include "actor_ops.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <sstream>

#include "block_image.h"
#include "course_ops.h"
#include "game/actor/actor_profile.h"
#include "game/common/actors.h"
#include "game/common/stage_file.h"
#include "game/common/world_objects.h"
#include "game/sead/exp_heap.h"
#include "stage_ops.h"

namespace objtest {

namespace {

constexpr uint32_t kActorSize = 0x2E4;   // actor_make.py's ACTOR_SIZE

std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}

std::vector<std::string> split(const std::string& text, char by) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string s; std::getline(in, s, by);)
        out.push_back(s);
    return out;
}

uint32_t number(const std::string& s) { return uint32_t(std::stoul(s, nullptr, 16)); }

std::string gLog;
std::map<std::string, std::vector<std::string>> gPlans;   // by "<actor>:<event>"
std::vector<albw::Actor*> gTable;
std::vector<albw::Placement> gSide;
albw::Object0070B728 gLive;
albw::Object0070B728Part44 gOther;
albw::Object006F650C gPart;

std::string start(const sead::Heap* heap) { return hex(heap ? heap->start : 0); }

// What the plan has the actor do at this event now; what is done once is taken off it.
std::vector<std::string> take(uint32_t actor, char event) {
    std::vector<std::string>& plan = gPlans[hex(actor) + ":" + event];
    std::vector<std::string> now, kept;
    for (const std::string& c : plan) {
        const bool again = c.back() == '*';
        now.push_back(again ? c.substr(0, c.size() - 1) : c);
        if (again)
            kept.push_back(c);
    }
    plan = kept;
    return now;
}

bool has(const std::vector<std::string>& todo, char what) {
    for (const std::string& c : todo)
        if (c[0] == what)
            return true;
    return false;
}

std::string called(const std::string& event) {
    const albw::Object00706E20& world = stageActors();
    return event + "@" + start(sead::HeapMgr::getCurrentHeap()) + "," + hex(world.m3DBDC ? world.m3DBDC->id + 1 : 0) + "." +
           hex(world.m3DBE0);
}

void log(const std::string& text) { gLog += (gLog.empty() ? "" : " ") + text; }

void act(albw::Actor* self, const std::vector<std::string>& todo) {
    albw::Object00706E20& world = stageActors();
    for (const std::string& c : todo) {
        const std::string rest = c.substr(1);
        switch (c[0]) {
        case 'h': self->heap = nullptr; break;
        case 'k': self->profile = albw::actorProfile(number(rest)); break;
        case 'u': self->m2D6 = 1; break;
        case 'U': self->m2D6 = 0; break;
        case 'G': self->m2D7 = 1; break;
        case 'D': world.begin[number(rest)]->m2D7 = 1; break;
        case 'c': world.queueCount = int32_t(number(rest)); break;
        case 'q': albw::Object00706E20::queueRecord(&world, gSide.at(number(rest))); break;
        case 's': {
            const std::vector<std::string> p = split(rest, '.');
            albw::Object00706E20::spawnActor(&world, gSide.at(number(p.at(0))), int32_t(number(p.at(1))));
            break;
        }
        default: break;   // n, b, F and N, read by the events themselves
        }
    }
}

struct StandIn : albw::Actor {
    explicit StandIn(const albw::Placement& from) {   // as 0x004ED00C, but for what else is there
        record = from;
        heap = sead::HeapMgr::getCurrentHeap();
        m2CC = stageActors().nextNumber;
        profile = from.profile;
    }
    ~StandIn() override { event("x"); }
    void setUp() override { event("s"); }
    void endSetUp() override { event("e"); }
    bool mayCalc() override { return event("c"); }
    void calc() override { event("d"); }
    void afterCalc(int32_t how) override { event("a", hex(uint32_t(how))); }

    bool event(const std::string& e, const std::string& how = "") {
        const std::string what = called(e + how);
        const std::vector<std::string> todo = take(record.profile->id, e[0]);
        log(hex(m2CC) + what);
        if (e == "e" && !has(todo, 'N'))
            m2D6 = 1;
        act(this, todo);
        return !has(todo, 'F');
    }
};

albw::Actor* make(const albw::Placement& record) {
    const albw::Object00706E20& world = stageActors();
    const std::string what = called("m");
    std::vector<std::string> todo = take(record.profile->id, 'm');
    log(what + ":" + hex(record.profile->id) + "." + std::to_string(record.serial) + "." + hex(uint16_t(record.unique)) + ":" +
        hex(world.nextNumber) + "." + hex(world.nextAtOnce));
    StandIn* actor = nullptr;
    if (void* const block = has(todo, 'n') ? nullptr : sead::allocFromCurrentHeap(kActorSize, sizeof(StandIn))) {
        actor = new (block) StandIn(record);
        if (!has(todo, 'b'))
            sead::HeapMgr::getCurrentHeap()->adjust();
    } else {   // none made: only what is not done to it
        std::vector<std::string> left;
        for (const std::string& c : todo)
            if (std::string("cqs").find(c[0]) != std::string::npos)
                left.push_back(c);
        todo = left;
    }
    act(actor, todo);
    return actor;
}

std::string list(const sead::ListImpl& l) {
    std::string out = std::to_string(l.count);
    for (const bool forward : {true, false}) {
        out += ":";
        size_t n = 0;
        for (const sead::ListNode* k = forward ? l.front() : l.back(); k != l.end() && n < 0x400; k = forward ? k->next : k->prev)
            out += (n++ ? "," : "") + hex(static_cast<const sead::TListNode<albw::Actor>*>(k)->data->m2CC);
    }
    return out;
}

std::string state(const std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::string out = answer + ";" + gLog;
    gLog.clear();
    if (const albw::Object00706E20* const w = albw::Object00706E20::sInstance) {
        for (const sead::ListImpl* l : {&w->fresh, &w->gone, &w->living})
            out += ";" + list(*l);
        out += ";" + hex(w->firstFree) + "," + hex(uint64_t(w->end - w->begin)) + "," + hex(w->serial) + "," + hex(w->serialsWrapped) +
               "," + hex(w->nextNumber) + "," + hex(w->nextAtOnce) + "," + hex(w->m3DBDC ? w->m3DBDC->id + 1 : 0) + "." + hex(w->m3DBE0);
        for (uint32_t i = 0; w->begin && i < std::max(w->slotCount, 1u); ++i)
            if (const albw::Actor* const a = w->begin[i])
                out += ";" + hex(i) + "=" + hex(a->m2CC) + ":" + hex(a->kind()) + "." + hex(a->m2D6) + hex(a->m2D7) + ":" + start(a->heap);
        BlockImage img;
        queueImage(img);
        std::ostringstream text;
        img.print(text);
        blocks = text.str();
    }
    if (courseHeap())
        heaps.push_back(courseHeap());
    return out;
}

}  // namespace

std::string actorState(const std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    return state(answer, blocks, heaps);
}

bool actorOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    if (op != "qnew" && op != "qheap" && op != "qrec" && op != "qlink" && op != "qprof" && op != "qmaker" && op != "qplan" &&
        op != "qmode" && op != "qset" && op != "qframe" && op != "qspawn" && op != "qmake" && op != "qstate")
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    auto x = [&](size_t i) { return number(w.at(i)); };
    albw::Object00706E20& world = stageActors();
    answer = "-";
    if (op == "qframe") {
        for (uint32_t i = 0; i < x(0); ++i) {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            albw::Object00706E20::frame(albw::Object00706E20::sInstance);
        }
        answer = state("-", blocks, heaps);
    } else if (op == "qspawn" || op == "qmake") {
        albw::Actor* got;
        {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            albw::Object00706E20* const actors = albw::Object00706E20::sInstance;
            got = op == "qspawn" ? albw::Object00706E20::spawnActor(actors, gSide.at(x(0)), int32_t(x(1)))
                                 : albw::Object00706E20::makeActor(actors, gSide.at(x(0)), uint8_t(x(1)));
        }
        answer = state(got ? hex(got->m2CC) : "-", blocks, heaps);
    } else if (op == "qstate") {
        answer = state("-", blocks, heaps);
    } else if (op == "qnew") {
        gPlans.clear();
        gLog.clear();
        gSide.assign(8, clearedRecord());
        const bool none = w[0] == "none";
        world.slotCount = none ? 0 : x(0);
        gTable.assign(std::max(world.slotCount, 1u), nullptr);   // of no places, the first is written all the same
        world.begin = world.end = none ? nullptr : gTable.data();
        world.firstFree = x(1);
        world.serial = x(2);
        world.serialsWrapped = x(3) != 0;
        world.m3DBEC = w.size() > 4 ? x(4) : 0;
    } else if (op == "qheap") {
        sead::Heap* const heap = x(1) ? sead::ExpHeap::create(x(1), "TestHeap", courseHeap(), w.size() > 2 ? -1 : 1, false) : nullptr;
        (w[0] == "p" ? world.playerHeaps : w[0] == "u" ? world.massUnits : w[0] == "m" ? world.massHeaps
         : w[0] == "s" ? world.smallHeaps : world.actorHeaps) = heap;
        answer = start(heap);
    } else if (op == "qrec") {
        albw::Placement r = clearedRecord();
        r.profile = w.at(2) == "none" ? nullptr : albw::actorProfile(x(2));
        r.serial = int16_t(x(3));
        r.type = x(4);
        r.linkCount = uint8_t(x(5));
        r.unique = int16_t(x(6));
        (w[0] == "q" ? stageQueue() : gSide).at(x(1)) = r;
    } else if (op == "qlink") {
        stageQueue().at(x(0)).links[x(1)].v[0] = int16_t(x(2));
    } else if (op == "qprof") {
        albw::actorProfile(x(0))->m28 = x(1);
    } else if (op == "qmaker") {
        for (uint32_t id = 0; id < albw::kActorIds; ++id)
            if (w.at(0) == "all" || id == x(0))
                albw::actorProfile(id)->make = make;
    } else if (op == "qset") {
        if (w.at(0) == "none") {
            world.begin = nullptr;
        } else {
            world.firstFree = x(0);
            world.serial = x(1);
            world.serialsWrapped = x(2) != 0;
        }
    } else if (op == "qplan") {
        for (size_t i = 1; i < w.size(); ++i)
            gPlans[hex(x(0)) + ":" + w[i][0]] = split(w[i].substr(2), ',');
    } else if (op == "qmode") {
        albw::Object0070B728::sInstance = w.at(0) == "none" ? nullptr : &gLive;
        gLive.m44 = w[0] == "none" || w[0] == "n" ? nullptr : w[0] == "o" ? &gOther : &gPart;
        if (w[0] != "none" && w[0] != "n" && w[0] != "o")
            gPart.m7C = uint8_t(x(0));
    }
    return true;
}

}  // namespace objtest
