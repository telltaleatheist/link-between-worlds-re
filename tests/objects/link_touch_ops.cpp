// Our side of link_touch_read.py's operation, run from startup_cli.cpp.
#include "link_touch_ops.h"

#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>

#include "game/actor/actor_profile.h"
#include "game/common/actors.h"
#include "game/player/link_touch.h"
#include "game/player/player.h"
#include "game/player/player_host.h"
#include "game/player/state_machine.h"
#include "link_made_ops.h"
#include "link_move_ops.h"
#include "quiet_actor.h"

namespace objtest {

namespace {

using namespace albw::player;
using albw::Object00706E20;

constexpr uint32_t kPlaces = 8;

struct Placed {
    QuietActor<>* actor = ::new QuietActor<>;
    albw::ActorProfile profile;
    int type = 0;
    SandPatch patch;
    SandTile tile;
    SandBox boxes[2];
};

struct World {
    Object00706E20& actors = *::new Object00706E20;
    albw::Actor* table[kPlaces] = {};
    Placed placed[kPlaces];
    TouchContact contact;
};
World& world() {
    static World* const one = ::new World;
    return *one;
}

Placed* placedOf(uint32_t number, int type) {
    const albw::Actor* const actor = Object00706E20::find(Object00706E20::sInstance, number);
    for (Placed& p : world().placed)
        if (actor == p.actor)
            return p.type == type ? &p : nullptr;
    return nullptr;
}
const SandPatch* patch(uint32_t number) {
    Placed* const p = placedOf(number, 1);
    return p ? &p->patch : nullptr;
}
const SandTile* tile(uint32_t number) {
    Placed* const p = placedOf(number, 2);
    return p ? &p->tile : nullptr;
}

// The actors' lists, as the object at 0x00706E20 has them.
struct TouchHost final : GameHost {
    ActorListEnds ends;
    ActorListEnds* actorListEnds() override {
        ends = {world().actors.begin, world().actors.end};
        return &ends;
    }
    const void* call5841A8(uint32_t kind, const void* from) override {
        return world().actors.findKind(kind) ? static_cast<const void*>(world().actors.findIf(
                                                   static_cast<albw::Actor**>(const_cast<void*>(from)), albw::ActorKindIs(kind)))
                                             : nullptr;
    }
};

float floatOf(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

struct Field {
    void* at;
    uint32_t size;
};
std::map<uint32_t, Field> fieldsOf(PlayerPart604& m) {
    std::map<uint32_t, Field> f;
    const auto add = [&f](uint32_t at, auto* first, uint32_t n = 1) {
        for (uint32_t i = 0; i < n; ++i)
            f[at + uint32_t(sizeof *first) * i] = {first + i, sizeof *first};
    };
    add(0x164, &m.m164);
    add(0x165, &m.m165);
    add(0x168, &m.m168);
    add(0x16B, &m.m16B);
    add(0x170, m.m170, 3);
    add(0x1D4, m.m1D4, 3);
    add(0x1E0, &m.m1E0);
    add(0x1F4, &m.touchedActors.count);
    add(0x1F8, &m.touchedActors.room);
    add(0x200, m.touchedActors.items, m.touchedActors.kMost);
    add(0x324, &m.ground.flags);
    add(0x325, &m.ground.m01);
    add(0x328, &m.ground.m04);
    add(0x32C, m.ground.normal, 3);
    add(0x338, &m.ground.actor);
    add(0x33C, &m.ground.kind);
    add(0x340, &m.ground.m1C);
    add(0x344, &m.ground.m20);
    add(0x348, m.touches.normals[0], 3 * m.touches.kMost);
    add(0x3C0, m.touches.walls, m.touches.kMost);
    add(0x3CC, &m.touches.count);
    add(0x3D0, m.touches.actors, m.touches.kMost);
    add(0x3F8, &m.touches.actorCount);
    add(0x3FC, &m.touches.mB4);
    add(0x4B8, &m.m4B8);
    add(0x4B9, m.m4B9, 4);
    add(0x4C0, m.m4C0, 3);
    add(0x4CC, &m.m4CC);
    add(0x534, &m.m534);
    add(0x538, &m.m538);
    return f;
}

void give(Player& p, uint32_t at, uint32_t v) {
    if (at >= 0x3D0 && at < 0x3DC)
        p.m3D0[(at - 0x3D0) / 4] = floatOf(v);
    else if (at >= 0x3DC && at < 0x3E8)
        p.m3DC[(at - 0x3DC) / 4] = floatOf(v);
    else if (at == 0x3E8)
        p.m3E8 = v;
    else if (at == 0x4A4)
        p.part40C.m28[0x1C] = int32_t(v);
    else if (at == 0x5B0)
        p.m5AC.m04 = floatOf(v);
    else if (at == 0x624)
        p.m624 = v;
    else
        std::abort();
}

void state(Player& p, std::string& answer, std::string& blocks) {
    const auto a3 = [](const void* at) { return at ? sead::Heap::address3dsOf(at) : 0u; };
    BlockImage image;
    linkMoveImage(image, *p.m604, p, {a3(&p), a3(p.m5F4), a3(p.m5FC)});
    std::ostringstream out;
    image.print(out);
    blocks = out.str();
    uint32_t speed[3];
    std::memcpy(speed, p.m3DC, sizeof speed);
    std::ostringstream s;
    s << std::hex << ';' << speed[0] << ',' << speed[1] << ',' << speed[2];
    answer += s.str();
}

}  // namespace

bool linkTouchOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "lt")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    World& at = world();
    Player& p = *linkMade();
    answer = "-";
    heaps.clear();
    if (verb == "on") {
        static TouchHost host;
        gPlayerParts.host = &host;
        gSandParts = {patch, tile};
        at.actors.slotCount = kPlaces;
        at.actors.begin = at.table;
        at.actors.end = at.table + kPlaces;
        Object00706E20::sInstance = &at.actors;
    } else if (verb == "contact") {
        TouchContact& c = at.contact;
        for (int i = 0; i < 3; ++i) {
            c.normal[i] = floatOf(x(size_t(i)));
            c.at[i] = floatOf(x(size_t(3 + i)));
        }
        c.m1C = floatOf(x(6));
        c.what = uint16_t(x(7));
        c.flags = x(8);
        c.actor = x(9);
    } else if (verb == "put") {
        const auto fields = fieldsOf(*p.m604);
        for (size_t i = 0; i < w.size(); i += 2) {
            const uint32_t v = x(i + 1);
            std::memcpy(fields.at(x(i)).at, &v, fields.at(x(i)).size);
        }
    } else if (verb == "him") {
        for (size_t i = 0; i < w.size(); i += 2)
            give(p, x(i), x(i + 1));
    } else if (verb == "state") {
        p.m614->current = int16_t(x(0));
    } else if (verb == "actor") {
        Placed& a = at.placed[x(0)];
        a.actor->m2CC = x(1);
        a.actor->m2D7 = uint8_t(x(2));
        a.profile.id = x(3);
        a.actor->profile = &a.profile;
        a.type = int(x(4));
        at.table[x(0)] = a.actor;
    } else if (verb == "empty") {
        at.table[x(0)] = nullptr;
    } else if (verb == "patch") {
        SandPatch& s = at.placed[x(0)].patch;
        s.count = int16_t(x(1));
        for (size_t i = 0; i < 16; ++i)
            s.tiles[i] = 2 + i < w.size() ? x(2 + i) : 0;
    } else if (verb == "piece") {
        Placed& a = at.placed[x(0)];
        a.tile.m48E = uint8_t(x(1));
        a.tile.m492 = uint8_t(x(2));
        a.tile.m460 = x(3) & 1 ? &a.boxes[0] : nullptr;
        a.tile.m464 = x(3) & 2 ? &a.boxes[1] : nullptr;
        for (size_t k = 0; k < 2; ++k)
            for (size_t i = 0; i < 3; ++i) {
                a.boxes[k].min[i] = floatOf(x(4 + 6 * k + i));
                a.boxes[k].max[i] = floatOf(x(7 + 6 * k + i));
            }
    } else if (verb == "guard") {
        answer = "-";   // the original's own
    } else if (verb == "gone") {
        if (w.at(0) == "speed")
            p.m604->speed = nullptr;
        else if (w[0] == "wall")
            p.m604->wall = nullptr;
        else if (w[0] == "player")
            p.m604->player = nullptr;
        else if (w[0] == "machine")
            p.m614 = nullptr;
        else if (w[0] == "actors")
            Object00706E20::sInstance = nullptr;
        else
            std::abort();
    } else {
        uint32_t got = 0;
        if (verb == "tell") {
            got = uint32_t(p.m604->told.invoke(&at.contact));
        } else if (verb == "ask") {
            got = uint32_t(p.m604->ask3417D8.invoke(&at.contact));
        } else if (verb == "water") {
            got = uint32_t(p.m604->ask342764.invoke(&at.contact));
        } else if (verb == "take") {
            p.m604->ground.take(at.contact, x(0) != 0);
        } else if (verb == "add") {
            p.m604->touches.add(at.contact);
        } else if (verb == "near") {
            got = p.sandNear();
        } else if (verb == "under") {
            const float place[3] = {floatOf(x(0)), floatOf(x(1)), floatOf(x(2))};
            got = sandUnder(place, x(3));
        } else if (verb == "has") {
            const float place[3] = {floatOf(x(1)), floatOf(x(2)), floatOf(x(3))};
            got = sandTileHas(at.placed[x(0)].tile, place);
        } else {
            std::abort();
        }
        std::ostringstream o;
        o << std::hex << got;
        answer = o.str();
        state(p, answer, blocks);
    }
    return true;
}

}  // namespace objtest
