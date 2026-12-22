// Our side of kind_ready.py's operations, run from startup_cli.cpp.
#include "kind_ops.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <sstream>

#include "course_ops.h"
#include "game/app/resource_root.h"
#include "game/app/save_data.h"
#include "game/app/streetpass.h"
#include "game/common/actors.h"
#include "game/common/game_tables.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/graphics/render_mgr.h"
#include "game/sead/heap.h"
#include "quiet_actor.h"
#include "render_ops.h"
#include "renew.h"

namespace objtest {

namespace {

std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}

uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }

std::vector<std::string> split(const std::string& text, char by) {
    std::vector<std::string> out;
    std::istringstream in(text);
    for (std::string s; std::getline(in, s, by);)
        out.push_back(s);
    return out;
}

std::string gLog;

void log(const std::string& text) { gLog += (gLog.empty() ? "" : " ") + text; }

std::string takeLog() {
    std::string out;
    std::swap(out, gLog);
    return out;
}

// What a listener is told, logged as `name`:slot.
struct Told : albw::FlagListener {
    std::string name;
    void firstSet() override { log(name + ":0"); }
    void secondSet() override { log(name + ":1"); }
    void firstCleared() override { log(name + ":2"); }
    void secondCleared() override { log(name + ":3"); }
};

struct Listening : QuietActor<albw::Actor006F64F4> {
    std::string name;
    void firstSet() override { log(name + ":0"); }
    void secondSet() override { log(name + ":1"); }
    void firstCleared() override { log(name + ":2"); }
    void secondCleared() override { log(name + ":3"); }
};

// A StreetPass manager that only logs what it is given: the file select's of its own class, for its own pointer.
template <class Manager>
struct Pass : Manager {
    explicit Pass(int i) : index(i) {}
    int index;
    void takeShadows(const uint8_t* part) override {
        log("p" + hex(uint64_t(index)) + ":" + hex(uint64_t(part - albw::SaveData::sInstance->files.slots[0].bytes())));
    }
};

std::unique_ptr<albw::Object0070C8E0> gObj;
albw::PlaceFlagList gLists[8];
void* gListPtrs[8];
albw::Object00709DF8 gGame;
albw::Object00709DF8Part14 gPart;
albw::Object00709DF8Part138 gBack;
albw::Object0070B728 gLive;
albw::Object00706E20 gWorld;
Pass<albw::StreetPassMgr> gPlayPass(0), gStaffPass(2);
Pass<albw::StreetPass> gFilePass(1);
albw::StreetPass gOwnPass;
std::vector<std::unique_ptr<albw::Actor>> gActors;
std::vector<albw::Actor*> gSlots;
std::vector<std::unique_ptr<Told>> gTold;
std::vector<std::unique_ptr<albw::Actor006F6314::Entry>> gEntries;
std::vector<std::unique_ptr<std::vector<void*>>> gBuffers;

std::string words(const uint32_t* p, uint32_t n) {
    std::string out;
    for (uint32_t i = 0; i < n; ++i)
        out += (i ? "," : "") + hex(p[i]);
    return out;
}

std::string sets() {
    std::string out = words(gObj->m76A4, 2);
    if (const albw::MapKind* const k = gObj->m40)
        out += " " + (k->m10 ? hex(k->m10->m1C) : "n") + " " + words(k->bits11C, 20);
    if (albw::Object0070B728::sInstance)
        out += " " + words(gLive.flags, 32);
    return out;
}

template <class T>
std::string made(uint32_t count, const T* p) {
    std::string bytes;
    bool any = false;
    for (uint32_t i = 0; p && i < count; ++i)
        for (uint32_t w : p[i].bits)
            for (uint32_t b = 0; b < 4; ++b) {
                char t[3];
                std::snprintf(t, sizeof t, "%02x", w >> 8 * b & 0xFF);
                bytes += t;
                any = any || w;
            }
    return hex(count) + "@" + hex(a3(p)) + "=" + (any ? bytes : "0");
}

std::string trimmed(std::string s) {
    while (!s.empty() && s.back() == ' ')
        s.pop_back();
    return s;
}

std::string state() {
    const albw::MapKind* const k = gObj->m40;
    std::string out = (k ? "k" + hex(uint64_t(k - gObj->kinds)) : "k-") + " " + hex(gObj->m7730) + " " +
                      made(gObj->stateCount, gObj->states);
    for (int32_t i = 0; i < gObj->placeFlags.size(); ++i) {
        const albw::PlaceFlagList* const l = gObj->placeFlags.at(i);
        out += " " + (l ? made(l->count, l->flags) : std::string("n"));
    }
    out += " b" + hex(a3(gObj->bch7728));
    if (k) {
        out += " " + hex(uint32_t(k->m00)) + ":";
        for (int i = 0; i < 5; ++i)
            out += (i ? "," : "") + std::to_string(k->floors[i]);
        out += ":" + hex(uint32_t(k->stages.count)) + ":" + hex(uint32_t(k->stages.most)) + ":" + hex(k->icons.count) + ":" +
               hex(k->clipCount);
    }
    return trimmed(out + " " + sets() + " " + takeLog());
}

albw::FlagWaits waits(const std::string& text) {
    const std::vector<std::string> p = split(text, '.');
    albw::FlagWaits f;
    for (size_t i = 0; i < 2; ++i) {
        f.banks[i] = uint8_t(std::stoul(p.at(2 * i), nullptr, 16));
        f.ids[i] = uint16_t(std::stoul(p.at(2 * i + 1), nullptr, 16));
    }
    return f;
}

template <class T>
void fill(sead::PtrArray<T>& list, const std::vector<T*>& items) {
    gBuffers.push_back(std::make_unique<std::vector<void*>>(items.begin(), items.end()));
    list.ptrNum = list.ptrNumMax = int32_t(items.size());
    list.ptrs = gBuffers.back()->data();
}

void world(const std::vector<std::string>& w) {
    gActors.clear();
    gSlots.clear();
    gTold.clear();
    gEntries.clear();
    gBuffers.clear();
    for (size_t i = 0; i < w.size(); ++i) {
        if (w[i] == "-") {
            gSlots.push_back(nullptr);
            continue;
        }
        const std::vector<std::string> p = split(w[i], ':');
        std::unique_ptr<albw::Actor> actor;
        if (p.at(0) == "l") {
            auto l = std::make_unique<Listening>();
            l->name = "l" + hex(i);
            actor = std::move(l);
        } else if (p[0] == "g") {
            auto g = std::make_unique<QuietActor<albw::Actor006F6314>>();
            std::vector<albw::FlagListener*> told;
            for (char c : p.at(3)) {
                gTold.push_back(std::make_unique<Told>());
                gTold.back()->name = "l" + hex(i) + "." + hex(told.size());
                told.push_back(c == '-' ? nullptr : gTold.back().get());
            }
            std::vector<albw::Actor006F6314::Entry*> entries;
            for (const std::string& e : p.size() > 4 ? split(p[4], '/') : std::vector<std::string>()) {
                gEntries.push_back(std::make_unique<albw::Actor006F6314::Entry>());
                if (e != "-")
                    gEntries.back()->waits = waits(e);
                entries.push_back(e == "-" ? nullptr : gEntries.back().get());
            }
            fill(g->listeners, told);
            fill(g->entries, entries);
            actor = std::move(g);
        } else {
            actor = std::make_unique<QuietActor<>>();
        }
        actor->m2D7 = uint8_t(std::stoul(p.at(1), nullptr, 16));
        const albw::FlagWaits w = waits(p.at(2));
        actor->record.arg4 = w.banks[0];
        actor->record.arg5 = w.banks[1];
        actor->record.arg6 = w.ids[0];
        actor->record.arg7 = w.ids[1];
        gSlots.push_back(actor.get());
        gActors.push_back(std::move(actor));
    }
    gWorld.begin = gSlots.data();
    gWorld.end = gSlots.data() + gSlots.size();
    albw::Object00706E20::sInstance = &gWorld;
}

void unhex(const std::string& h, uint8_t* to) {
    for (size_t i = 0; i + 1 < h.size(); i += 2)
        to[i / 2] = uint8_t(std::stoul(h.substr(i, 2), nullptr, 16));
}

}  // namespace

bool kindOp(const std::string& text, sead::Heap* root, std::string& answer, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    if (op.empty() || op[0] != 'y')
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    answer = "-";
    if (op == "yobj") {
        if (w.at(0) == "none") {
            albw::Object0070C8E0::sInstance = nullptr;
            return true;
        }
        gObj = std::make_unique<albw::Object0070C8E0>();
        gObj->m7730 = 1;
        for (uint32_t i = 0; i < x(0); ++i) {
            gLists[i] = albw::PlaceFlagList();
            gListPtrs[i] = w.size() > 1 && x(1) == i ? nullptr : &gLists[i];
        }
        gObj->placeFlags.ptrNum = int32_t(x(0));
        gObj->placeFlags.ptrNumMax = 8;
        gObj->placeFlags.ptrs = gListPtrs;
        albw::Object0070C8E0::sInstance = gObj.get();
    } else if (op == "ymap") {
        sead::ScopedCurrentHeapSetter current(renderHeap() ? renderHeap() : root);
        gObj->readMapdata();
    } else if (op == "ycount") {
        gObj->kinds[x(0)].m00 = int32_t(x(1));
    } else if (op == "yroom") {
        if (w.at(0) == "none") {
            albw::Object00709DF8::sInstance = nullptr;
            return true;
        }
        albw::Object00709DF8Part14* const part = albw::Object00709DF8::sInstance ? gGame.m14 : nullptr;
        objtest::renew(gGame);
        gGame.m14 = part;
        gGame.room.kind = int8_t(x(0));
        gGame.room.number = int32_t(x(1));
        albw::Object00709DF8::sInstance = &gGame;
    } else if (op == "ypart") {
        gPart = albw::Object00709DF8Part14();
        gGame.m14 = w.at(0) == "none" ? nullptr : &gPart;
        gPart.m138 = w[0] == "nop" ? nullptr : &gBack;
        gBack.m00 = w[0] == "noback" ? nullptr : &gPart;
        if (w.size() > 1) {
            gPart.slot13C = x(0);
            gPart.roomE0.kind = int8_t(x(1));
            gPart.roomE0.number = int32_t(x(2));
        }
    } else if (op == "ylive") {
        albw::Object0070B728::sInstance = w.at(0) == "none" ? nullptr : &gLive;
        for (uint32_t& f : gLive.flags)
            f = w[0] == "none" ? 0 : x(0);
    } else if (op == "yfile") {
        uint8_t* const slot = albw::SaveData::sInstance->files.slots[x(0)].bytes();
        unhex(w.at(1), slot + 0x40);
        if (w.size() > 2)
            unhex(w[2], slot + 0x560);
    } else if (op == "ypass") {
        if (w.at(0) == "none") {
            albw::StreetPassMgr::sPlay = albw::StreetPassMgr::sStaffRoll = nullptr;
            albw::StreetPass::sInstance = nullptr;
        } else if (x(0) == 1) {
            albw::StreetPass::sInstance = w.size() > 1 ? &gOwnPass : &gFilePass;
        } else {
            (x(0) == 0 ? albw::StreetPassMgr::sPlay : albw::StreetPassMgr::sStaffRoll) = x(0) == 0 ? &gPlayPass : &gStaffPass;
        }
    } else if (op == "yjunk") {   // the original's memory only: ours is made clear by its constructors
    } else if (op == "yready") {
        sead::Heap* const heap = w.empty() ? renderHeap() : courseHeap();
        {
            sead::ScopedCurrentHeapSetter current(heap);
            gObj->makeKindReady();
        }
        answer = state();
        heaps.push_back(heap);
        heaps.push_back(albw::ResourceRoot::sInstance->currentHeap);
    } else if (op == "ygive") {
        albw::Room room;
        room.kind = int8_t(x(0));
        room.number = int32_t(x(1));
        gPart.m138->giveFlags(room);
        answer = state();
    } else if (op == "yrow") {
        gObj->m40 = w.at(0) == "none" ? nullptr : &gObj->kinds[x(0)];
        if (albw::MapKind* const k = gObj->m40)
            k->m10 = x(1) < k->count ? k->rows + x(1) : k->rows;
    } else if (op == "yflag") {
        gObj->setFlag(x(0), x(1), x(2));
        answer = trimmed(sets() + " " + takeLog());
    } else if (op == "yworld") {
        if (!w.empty() && w[0] == "none")
            albw::Object00706E20::sInstance = nullptr;
        else
            world(w);
    } else if (op == "yname") {   // ours keeps no memory before the names
    } else if (op == "yrooms") {
        answer.clear();
        for (const albw::FileRoomRow& r : albw::gameTables().fileRooms) {
            answer += (answer.empty() ? "" : " ") + std::to_string(r.kind) + "." + std::to_string(r.number) + ".0.1:";
            for (uint16_t v : r.story)
                answer += std::to_string(v) + ",";
            for (uint16_t v : r.own)
                answer += std::to_string(v) + ",";
            for (int i = 0; i < 5; ++i)
                answer += (i ? "," : "") + std::to_string(r.kindFlags[i]);
        }
    } else {
        return false;
    }
    return true;
}

}  // namespace objtest
