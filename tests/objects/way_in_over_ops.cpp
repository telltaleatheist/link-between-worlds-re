// Our side of the operations of tests/objects/way_in_over.py.
#include "way_in_over_ops.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <sstream>

#include "actor_ops.h"
#include "course_ops.h"
#include "crt/arm_float.h"
#include "game/actor/actor_profile.h"
#include "game/common/actors.h"
#include "game/collision/collision_mgr.h"
#include "game/common/dungeon_map.h"
#include "game/common/object_00709df8.h"
#include "game/common/stage_object.h"
#include "game/layout/material.h"
#include "game/layout/pane.h"
#include "game/player/player.h"
#include "quiet_actor.h"
#include "stage_ops.h"
#include "way_in_ops.h"

namespace objtest {

namespace {

using albw::DungeonMap;
using Map = albw::Object0070C8E0;
using Room = albw::StageRoom;
using Ui = albw::Object007142C8;
using World = albw::Object00709DF8;

constexpr uint32_t kCoverBytes = DungeonMap::kCoverBytes;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}

uint32_t roomNumber(const Room* room) { return uint32_t(room - stageMap().stage->rooms); }

// A room whose handlers tell of being called.
struct ToldRoom : Room {
    void leave(int32_t next) { wayInSaid("leave," + hex(roomNumber(this)) + "," + hex(uint8_t(state.current)) + "," + hex(uint8_t(next))); }
    void enter() { wayInSaid("enter," + hex(roomNumber(this)) + "," + hex(uint8_t(state.current)) + "," + hex(uint8_t(state.previous))); }
    // The first slot of the original's table is what takes a room down: out of the collision's list, with one.
    void quiet() {
        if (albw::CollisionMgr::sInstance && (node504.next || node504.prev))
            albw::CollisionMgr::sInstance->mBF3C.erase(&node504);
    }
    void quietly(int32_t) { quiet(); }
};

// way_in_over.py's 'ovcrowd': the actors, their classes and their table.
struct HeldOne final : QuietActor<albw::Actor007260D0> {
    uint32_t place = 0;
    void roomGone() override { wayInSaid("held," + hex(place)); }
};

// A member of a group, which tells of being told.
struct ToldMember final : albw::FlagListener {
    uint32_t group = 0, place = 0;
    void setEffects3A(uint8_t value) override { wayInSaid("told," + hex(group) + "," + hex(place) + "," + hex(value)); }
};

struct Crowd {
    std::string classes;   // ' ' for an empty place
    std::vector<std::unique_ptr<albw::Actor>> actors;
    std::vector<albw::Actor*> table;
} gCrowd;

World gWorld;
albw::Object0070FB60 gLink;
albw::player::Player& gPlayer = *::new albw::player::Player;   // never taken out: his end tells the sound system
uint32_t gHeld;

void makeCrowd(const std::vector<std::string>& w) {
    static ToldMember members[8][3];
    static void* lists[8][3];
    gCrowd = Crowd{};
    for (size_t i = 0; i < w.size(); ++i) {
        std::unique_ptr<albw::Actor> made;
        char cls = ' ';
        if (w[i] != "-") {
            unsigned kind, serial, room, c0, arg3, number;
            if (std::sscanf(w[i].c_str(), "%c.%x.%x.%x.%x.%x.%x", &cls, &kind, &serial, &room, &c0, &arg3, &number) != 7)
                std::abort();
            if (cls == 'a') {
                made = std::make_unique<QuietActor<albw::Actor>>();
            } else if (cls == 'm') {
                made = std::make_unique<QuietActor<albw::Actor006F64F4>>();
            } else if (cls == 'h') {
                auto held = std::make_unique<HeldOne>();
                held->place = uint32_t(i);
                made = std::move(held);
            } else {
                auto group = std::make_unique<QuietActor<albw::Actor006F6314>>();
                const int32_t n = cls == 'G' || cls == 'D' ? 1 : cls == 'H' ? 3 : cls == 'N' ? 2 : 0;
                for (int32_t k = 0; k < n; ++k) {
                    members[i][k].group = uint32_t(i);
                    members[i][k].place = uint32_t(k);
                    lists[i][k] = cls == 'N' && k == 1 ? nullptr : &members[i][k];
                }
                group->listeners.ptrNum = group->listeners.ptrNumMax = n;
                group->listeners.ptrs = cls == 'D' || !n ? nullptr : lists[i];
                made = std::move(group);
            }
            made->record.profile = kind == 0xFFFFFFFF ? nullptr : albw::actorProfile(kind);
            made->record.room = int16_t(uint16_t(room));
            made->record.serial = int16_t(uint16_t(serial));
            made->record.arg3 = uint16_t(arg3);
            made->record.m2C0 = c0;
            made->m2CC = number;
            made->m2D7 = w[i].back() == '*';
            if (auto* const moving = dynamic_cast<albw::Actor006F64F4*>(made.get()))
                moving->effects.m3A = 0x5A;
        }
        gCrowd.classes += cls;
        gCrowd.table.push_back(made.get());
        gCrowd.actors.push_back(std::move(made));
    }
    if (!albw::Object00706E20::sInstance)
        albw::Object00706E20::sInstance = &stageActors();
    albw::Object00706E20& actors = *albw::Object00706E20::sInstance;
    gCrowd.table.push_back(nullptr);
    actors.slotCount = uint32_t(w.size());
    actors.begin = gCrowd.table.data();
    actors.end = gCrowd.table.data() + w.size();
}

// The picture the cover is shown on.
struct CoverPane final : nw::lyt::Pane {
    using Pane::Pane;
    nw::lyt::Material* getMaterial(uint32_t i) const override { return i == 0 ? material : nullptr; }
    nw::lyt::Material* material = nullptr;
};

std::unique_ptr<DungeonMap> gMap;
std::unique_ptr<CoverPane> gPane;
std::vector<DungeonMap::Picture> gPictures;
std::vector<albw::MapClip> gClips;
alignas(nw::lyt::Material) unsigned char gMaterialBytes[sizeof(nw::lyt::Material)];
alignas(8) uint8_t gMaps[0x20];

nw::lyt::Material& material() { return *reinterpret_cast<nw::lyt::Material*>(gMaterialBytes); }

void makePane() {
    static const uint8_t kBlock[0x80] = {};   // a pane's block with nothing set
    static nw::lyt::ArcExtractor file;
    file.archive = kBlock;
    file.archiveSize = sizeof kBlock;
    std::memset(gMaterialBytes, 0, sizeof gMaterialBytes);
    std::memset(gMaps, 0, sizeof gMaps);
    nw::lyt::texmap::construct(gMaps);
    material().mem = gMaps;
    material().m9E = 0xFF;
    gPane = std::make_unique<CoverPane>(nw::lyt::ResPtr(&file, 0), nw::lyt::BuildArgSet());
    gPane->material = &material();
}

uint32_t* block() {
    sead::ScopedCurrentHeapSetter current(courseHeap());
    return static_cast<uint32_t*>(sead::allocFromCurrentHeap(kCoverBytes, kCoverBytes));
}

// way_in_over.py's pixels().
void draw(uint32_t* to, uint32_t seed) {
    for (uint32_t k = 0; k < kCoverBytes / 4; ++k) {
        uint32_t v = seed * 0x9E3779B1u + k * 0x85EBCA6Bu;
        v ^= v >> 15;
        v *= 0x85EBCA77u;
        v ^= v >> 13;
        to[k] = v & (v >> 7);
    }
}

uint32_t crc32(const void* data, uint32_t size) {
    const uint8_t* const p = static_cast<const uint8_t*>(data);
    uint32_t c = 0xFFFFFFFF;
    for (uint32_t i = 0; i < size; ++i) {
        c ^= p[i];
        for (int k = 0; k < 8; ++k)
            c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return ~c;
}

std::string pictureName(const uint32_t* pixels) {
    if (!pixels)
        return "0";
    for (size_t i = 0; i < gPictures.size(); ++i)
        if (gPictures[i].pixels == pixels)
            return hex(uint32_t(i));
    return "?";
}

std::string state() {
    std::string out;
    const auto add = [&](const std::string& s) { out += (out.empty() ? "" : ";") + s; };
    if (Map::sInstance && Map::sInstance->stage) {
        const albw::StageObject& stage = *Map::sInstance->stage;
        for (int32_t i = 0; i < stage.roomCount; ++i) {
            const Room& r = stage.rooms[i];
            add(hex(r.state.count) + "," + hex(uint8_t(r.state.current)) + "," + hex(uint8_t(r.state.previous)) + "," + hex(albw_f32_bits(r.m3F8)) + "," + hex(r.m3FE));
        }
        const albw::FloorRing& ring = Map::sInstance->visited;
        std::string seen = "v" + hex(uint32_t(ring.most)) + "," + hex(uint32_t(ring.first)) + "," + hex(uint32_t(ring.count));
        for (int i = 0; ring.buffer && i < 4; ++i)
            seen += "," + hex(uint32_t(ring.buffer[i]));
        add(seen);
    }
    if (gMap) {
        add("m" + hex(uint32_t(gMap->last)) + "," + hex(uint8_t(gMap->floorShown)));
        for (const DungeonMap::Cover& c : gMap->covers) {
            std::string made;
            for (int32_t i = 0; i < std::min(c.madeOf.ptrNum, DungeonMap::kMost); ++i)
                made += (i ? "." : "") + pictureName(c.madeOf.at(i));
            add(hex(uint32_t(c.madeOf.ptrNum)) + "," + made + "," + hex(c.pixels ? crc32(c.pixels, kCoverBytes) : 0));
        }
        std::string maps;
        for (uint8_t b : gMaps) {
            char t[4];
            std::snprintf(t, sizeof t, "%02x", b);
            maps += t;
        }
        add(maps + "," + hex(material().m9E));
    }
    for (size_t i = 0; i < gCrowd.actors.size(); ++i) {
        const albw::Actor* const a = gCrowd.actors[i].get();
        if (!a)
            continue;
        const auto* const moving = dynamic_cast<const albw::Actor006F64F4*>(a);
        add(hex(uint32_t(i)) + ":" + hex(a->m2D7) + "," + (moving ? hex(moving->effects.m3A) : std::string("-")));
    }
    return out;
}

// A pointer the test takes away; it gives none.
template <class T>
void gone(T*& p, uint32_t v) {
    if (v)
        std::abort();
    p = nullptr;
}

void put(const std::string& k, uint32_t v) {
    const uint32_t i = k.back() == '1';
    DungeonMap::Cover& cover = gMap->covers[i];
    if (k == "last")
        gMap->last = int32_t(v);
    else if (k == "floor")
        gMap->floorShown = int8_t(uint8_t(v));
    else if (k == "file")
        gone(gMap->file, v);
    else if (k == "dirty")
        material().m9E = uint8_t(v);
    else if (k == "pane")
        gone(gMap->pane, v);
    else if (k == "material")
        gone(gPane->material, v);
    else if (k == "maps")
        gone(material().mem, v);
    else if (k == "pixels0" || k == "pixels1")
        gone(cover.pixels, v);
    else if (k == "count0" || k == "count1")
        cover.madeOf.ptrNum = int32_t(v);
    else if (k == "most0" || k == "most1")
        cover.madeOf.ptrNumMax = int32_t(v);
    else
        std::abort();
}

}  // namespace

bool wayInOverOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    if (op.compare(0, 2, "ov") != 0)
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto run = [&](const std::function<std::string()>& call) {
        wayInRun(call, answer, blocks, heaps);
        answer += "#" + state();
    };
    const auto plain = [&](const std::function<void()>& call) {
        run([&] {
            call();
            return std::string("-");
        });
    };
    albw::StageObject* const stage = stageMap().stage;
    const auto room = [&](size_t i) -> Room& { return stage->rooms[x(i)]; };
    albw::MapKind& kind = stageMap().kinds[0];
    answer = "-";
    if (op == "ovarrive") {
        run([&] { return std::string(wayInEvent().arrived(x(0) != 0) ? "1" : "0"); });
    } else if (op == "ovleave") {
        plain([&] { stage->leaveOtherRooms(x(0) != 0); });
    } else if (op == "ovthere") {
        if (w.at(0) == "all")
            for (Room& r : stage->rooms)
                r.m3FE = uint8_t(x(1));
        else
            room(0).m3FE = uint8_t(x(1));
    } else if (op == "ovstate") {
        Room& r = room(0);
        r.state.current = int8_t(uint8_t(x(1)));
        r.state.previous = int8_t(uint8_t(x(2)));
        r.state.count = x(3);
        r.m3F8 = albw_f32_from_bits(x(4));
    } else if (op == "ovexit") {
        room(0).state.exit[x(1)] = w.at(2) == "n" ? nullptr : static_cast<albw::StateMgr<Room>::ExitFunc>(w[2] == "0" ? &ToldRoom::quietly : &ToldRoom::leave);
    } else if (op == "oventer") {
        room(0).state.enter[x(1)] = w.at(2) == "n" ? nullptr : static_cast<albw::StateMgr<Room>::Func>(w[2] == "0" ? &ToldRoom::quiet : &ToldRoom::enter);
    } else if (op == "ovlog") {
        static albw::StateTimeline log;
        room(0).state.nameNum = int32_t(x(1));
        room(0).state.timeline = &log;
    } else if (op == "ovlast") {
        stage->lastRoom = int16_t(uint16_t(x(0)));
    } else if (op == "ovrooms") {
        stage->roomCount = int32_t(x(0));
    } else if (op == "ovfloor") {
        room(0).entry.arg1 = decltype(room(0).entry.arg1)(x(1));
        room(0).entry.arg2 = decltype(room(0).entry.arg2)(x(2));
    } else if (op == "ovword") {
        albw::StageEntrance& e = stage->entrances[x(0)];
        (x(1) < 3 ? e.position[x(1)] : e.position2[x(1) - 3]) = albw_f32_from_bits(x(2));
    } else if (op == "ovkind") {
        World::sInstance->room.kind = decltype(World::sInstance->room.kind)(x(0));
        World::sInstance->m61 = uint8_t(x(1));
    } else if (op == "ovview") {
        auto& group = dynamic_cast<albw::Actor006F6314&>(*gCrowd.actors.at(x(0)));
        answer = hex(group.inView());
    } else if (op == "ovserial") {
        stageMap().stage->kept.at(int32_t(x(0)))->serial = int16_t(uint16_t(x(1)));
    } else if (op == "ovfind") {
        const albw::Actor* const found =
            albw::Object00706E20::findUnique(albw::Object00706E20::sInstance, int32_t(x(0)), int32_t(x(1)));
        answer = found ? hex(found->m2CC) : "-";
    } else if (op == "ovworld") {
        if (w.at(0) != "none")
            gWorld.room.kind = int8_t(uint8_t(x(0)));
        World::sInstance = w[0] == "none" ? nullptr : &gWorld;
    } else if (op == "ovfloors") {
        stageMap().m40 = w.at(0) == "none" ? nullptr : &kind;
        if (w[0] != "none") {
            kind.floors[0] = int16_t(uint16_t(x(0)));
            kind.floors[1] = int16_t(uint16_t(x(1)));
        }
    } else if (op == "ovhold") {
        using Link = albw::Object0070FB60;
        if (w.at(0) == "gone") {
            Link::sInstance = nullptr;
            return true;
        }
        if (!Link::sInstance || !Link::sInstance->m10) {   // none, or one with no Player: the test's own
            gLink.m10 = &gPlayer;
            Link::sInstance = &gLink;
        }
        Link::sInstance->m10->m2CC = x(0);
        Link::sInstance->m2C = w.at(1) == "none" ? nullptr : &gHeld;
        if (w[1] != "none")
            gHeld = x(1);
    } else if (op == "ovcrowd") {
        makeCrowd(w);
    } else if (op == "ovbusy") {
        albw::Object00706E20::sInstance->queueCount = int32_t(x(0));
        albw::Object00706E20::sInstance->fresh.count = int32_t(x(1));
    } else if (op == "ovtake" || op == "ovfloorgone" || op == "ovfill" || op == "ovto" || op == "ovstep") {
        wayInRun(
            [&] {
                sead::ScopedCurrentHeapSetter current(courseHeap());
                if (op == "ovtake")
                    albw::Object00706E20::takeRoomThings(int16_t(uint16_t(x(0))));
                else if (op == "ovfloorgone")
                    albw::Object00706E20::floorChanged(int32_t(x(0)));
                else if (op == "ovfill")
                    albw::StageObject::makeRoomThings(int16_t(uint16_t(x(0))));
                else if (op == "ovto")
                    room(0).state.changeState(int8_t(uint8_t(x(1))));
                else
                    stage->step();
                return std::string("-");
            },
            answer, blocks, heaps);
        answer += "#" + state();
        if (gCrowd.classes.empty() && (op == "ovfill" || op == "ovto" || op == "ovstep")) {
            std::vector<const sead::Heap*> also;
            answer += "#" + actorState("-", blocks, also);
            heaps = also;
        }
    } else if (op == "ovmap") {
        Ui::Part80& part = wayInPart80();
        if (w.at(1) == "none") {
            part.m148 = part.m150 = nullptr;
            return true;
        }
        gMap = std::make_unique<DungeonMap>();
        makePane();
        gPictures.clear();
        gMap->floorShown = int8_t(uint8_t(x(0)));
        gMap->file = gMap.get();
        gMap->pane = gPane.get();
        for (DungeonMap::Cover& c : gMap->covers) {
            c.pixels = block();
            std::memset(c.pixels, 0, kCoverBytes);
        }
        part.m150 = gMap.get();
        part.m148 = x(1) ? static_cast<const void*>(gMap.get()) : gPane.get();
    } else if (op == "ovpic") {
        const size_t i = x(0);
        gPictures.resize(std::max(gPictures.size(), i + 1));
        DungeonMap::Picture& p = gPictures[i];
        p.floor = int8_t(uint8_t(x(1)));
        p.room = int8_t(uint8_t(x(2)));
        p.coversRoom = uint8_t(x(3));
        if (w.at(4) == "none") {
            p.pixels = nullptr;
        } else if (w[4][0] == '=') {
            p.pixels = gPictures.at(std::stoul(w[4].substr(1), nullptr, 16)).pixels;
        } else {
            p.pixels = block();
            draw(p.pixels, x(4));
        }
        gMap->pictures = gPictures.data();
        gMap->pictureCount = int32_t(gPictures.size());
    } else if (op == "ovclips") {
        static albw::MapClip none;
        gClips.clear();
        if (w.at(0) != "none" && w[0] != "empty")
            for (const std::string& e : w) {
                unsigned floor, number;
                std::sscanf(e.c_str(), "%x.%x", &floor, &number);
                gClips.push_back({int16_t(uint16_t(floor)), int16_t(uint16_t(number))});
            }
        stageMap().m40 = &kind;
        kind.clipCount = uint32_t(gClips.size());
        kind.clips = w[0] == "none" ? nullptr : gClips.empty() ? &none : gClips.data();
    } else if (op == "ovseen") {
        stageMap().m40 = w.at(0) == "none" ? nullptr : &kind;
        for (size_t i = 0; w[0] != "none" && i < 4; ++i)
            kind.bits11C[16 + i] = x(i);
    } else if (op == "ovput") {
        for (size_t i = 0; i + 1 < w.size(); i += 2)
            put(w[i], x(i + 1));
    } else if (op == "ovchanged") {
        plain([] { Ui::sInstance->roomChanged(); });
    } else if (op == "ovcover") {
        albw::MapClipList list;
        if (w.at(0) != "none" && w[0] != "-") {
            std::istringstream of(w[0]);
            for (std::string e; std::getline(of, e, ',');)
                list.pushBack(&gClips.at(std::stoul(e, nullptr, 16)));
        }
        plain([&] { gMap->coverRooms(w[0] == "none" ? nullptr : &list, int32_t(x(1))); });
    } else if (op == "ovlist") {
        if (w.at(0) == "none") {
            answer = hex(uint32_t(Map::seenClips(Map::sInstance, nullptr, int32_t(x(1)))));
            return true;
        }
        albw::MapClipList list;
        list.ptrNum = 0x55;
        list.ptrNumMax = int32_t(x(0));
        const int32_t got = Map::seenClips(Map::sInstance, &list, int32_t(x(1)));
        answer = hex(uint32_t(got)) + "," + hex(uint32_t(list.ptrNum)) + ",";
        for (int32_t i = 0; list.ptrNum != 0x55 && i < std::min(list.ptrNum, 0x40); ++i)   // 0x55: not touched
            answer += (i ? "." : "") + hex(uint32_t(list.at(i) - gClips.data()));
    } else {
        return false;
    }
    return true;
}

}  // namespace objtest
