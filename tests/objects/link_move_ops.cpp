// Our side of link_move_read.py's operation, run from startup_cli.cpp.
#include "link_move_ops.h"

#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <sstream>

#include "render_ops.h"   // frame_draw_ops.h needs it before
#include "anim_ops.h"
#include "game/app/resource_root.h"
#include "game/common/object_00709df8.h"
#include "game/graphics/holder_2c3034.h"
#include "game/graphics/mesh_draw.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance2.h"
#include "game/player/flat_link.h"
#include "game/player/player.h"
#include "game/player/player_model.h"
#include "link_body_ops.h"
#include "made_player.h"
#include "platform/ctr/le_bytes.h"
#include "renew.h"
#include "sound_image.h"

namespace objtest {

namespace {

using namespace albw::display;
using albw::LinkModel;
using albw::Object00709DF8;
using albw::player::FlatLink;
using albw::player::Player;
using albw::player::PlayerContacts;
using albw::player::PlayerPart5FC;
using albw::player::PlayerPart604;
using cull_ops::words;
using h_ops::hx;
using Writer = BlockImage::Writer;

// link_move_read.py's.
constexpr MoveOf kMade = {0x203F2000, 0x203F2800, 0x203F2900};

Player& gPlayer = *::new Player;   // never taken out: his end tells the sound system
Bare<PlayerContacts> gContacts;
Bare<PlayerPart5FC> gPart5FC;
Bare<Object00709DF8> gWorld;
PlayerPart604* gMove;

uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }

// A number or a float of an object: where it is in ours, and its size.
struct Field {
    void* at;
    uint32_t size;
};
using Fields = std::map<uint32_t, Field>;
template <class T>
void add(Fields& f, uint32_t at, T* first, uint32_t n = 1) {
    static_assert(sizeof(T) <= 4);
    for (uint32_t i = 0; i < n; ++i)
        f[at + uint32_t(sizeof(T)) * i] = {first + i, sizeof(T)};
}

// Every number of the object that is not where something else is.
Fields fieldsOf(PlayerPart604& m) {
    Fields f;
    add(f, 0x30, &m.m30);
    add(f, 0x54, &m.m54);
    add(f, 0x58, &m.m58);
    add(f, 0x5C, &m.m5C);
    add(f, 0x64, &m.number);
    const auto place = [&f](uint32_t at, PlayerPart604::Place& p) {
        add(f, at, p.at, 3);
        add(f, at + 0x0C, p.m0C, 3);
        add(f, at + 0x18, &p.room.kind);
        add(f, at + 0x1C, &p.room.number);
        add(f, at + 0x20, &p.room.m08);
        add(f, at + 0x22, &p.room.m0A);
        add(f, at + 0x24, &p.m24);
    };
    place(0x68, m.good);
    for (uint32_t i = 0; i < 4; ++i)
        place(0x90 + 0x28 * i, m.older[i]);
    place(0x130, m.spare);
    add(f, 0x158, m.m158, 3);
    uint8_t* const from164[] = {&m.m164, &m.m165, &m.m166, &m.m167, &m.m168, &m.m169, &m.m16A, &m.m16B, &m.m16C, &m.m16D, &m.m16E};
    for (uint32_t i = 0; i < 11; ++i)
        add(f, 0x164 + i, from164[i]);
    add(f, 0x170, m.m170, 3);
    add(f, 0x17C, m.m17C, 2);
    add(f, 0x1D4, m.m1D4, 3);
    add(f, 0x1E0, &m.m1E0);
    add(f, 0x1E4, &m.m1E4);
    add(f, 0x1E8, m.m1E8, 3);
    add(f, 0x1F4, &m.touchedActors.count);
    add(f, 0x200, m.touchedActors.items, m.touchedActors.kMost);
    const auto ground = [&f](uint32_t at, PlayerPart604::Ground& g) {
        add(f, at, &g.flags);
        add(f, at + 0x01, &g.m01);
        add(f, at + 0x04, &g.m04);
        add(f, at + 0x08, g.normal, 3);
        add(f, at + 0x14, &g.actor);
        add(f, at + 0x18, &g.kind);
        add(f, at + 0x1C, &g.m1C);
        add(f, at + 0x20, &g.m20);
    };
    ground(0x300, m.groundBefore);
    ground(0x324, m.ground);
    const auto touches = [&f](uint32_t at, PlayerPart604::Touches& t) {
        add(f, at, t.normals[0], 3 * t.kMost);
        add(f, at + 0x78, t.walls, t.kMost);
        add(f, at + 0x82, t.m82, 2);
        add(f, at + 0x84, &t.count);
        add(f, at + 0x88, t.actors, t.kMost);
        add(f, at + 0xB0, &t.actorCount);
        add(f, at + 0xB4, &t.mB4);
    };
    touches(0x348, m.touches);
    touches(0x400, m.touchesBefore);
    add(f, 0x4B8, &m.m4B8);
    add(f, 0x4B9, m.m4B9, 4);
    add(f, 0x4C0, m.m4C0, 3);
    add(f, 0x4CC, &m.m4CC);
    add(f, 0x4D0, &m.m4D0);
    add(f, 0x4D4, &m.m4D4);
    add(f, 0x4D8, m.m4D8, 3);
    add(f, 0x4E4, m.m4E4, 3);
    add(f, 0x4F0, &m.m4F0);
    add(f, 0x4F4, &m.m4F4);
    add(f, 0x4F8, &m.m4F8);
    add(f, 0x4FC, &m.m4FC);
    add(f, 0x500, &m.m500);
    add(f, 0x504, m.m504, 3);
    add(f, 0x510, m.m510, 3);
    add(f, 0x51C, m.m51C, 3);
    uint8_t* const from528[] = {&m.m528, &m.m529, &m.m52A, &m.m52B, &m.m52C, &m.m52D, &m.m52E};
    for (uint32_t i = 0; i < 7; ++i)
        add(f, 0x528 + i, from528[i]);
    add(f, 0x530, &m.m530);
    add(f, 0x534, &m.m534);
    add(f, 0x538, &m.m538);
    return f;
}

Writer cleared(const Writer& w, uint32_t size) {
    const std::vector<uint8_t> zeros(size);
    w.bytes(0, zeros.data(), size);
    return w;
}
void floats(const Writer& w, uint32_t at, const float* from, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i)
        w.f32(at + 4 * i, from[i]);
}

void flatImage(BlockImage& image, const FlatLink& f, const Player& player, uint32_t player3) {
    const Writer w = cleared(image.block(&f), f.k3dsSize);
    w.u32(0x00, f.player == &player ? player3 : 0);
    w.u16(0x04, uint16_t(f.motion));
    w.u32(0x08, instance3(f.painting));
    w.u32(0x0C, a3(f.paintingLight));
    w.u32(0x10, instance3(f.bow));
    w.u32(0x14, a3(f.bowShoots));
    w.u32(0x18, a3(f.bowShivers));
    w.u32(0x1C, uint32_t(f.arrowMesh));
    w.u32(0x20, a3(f.picture));
    w.u8(0x24, f.body);
    for (uint32_t i = 0; i < 4; ++i) {
        const FlatLink::Body& b = f.bodies[i];
        const Writer x = w.sub(0x28 + 0x28 * i);
        x.u32(0x00, instance3(b.instance));
        for (uint32_t k = 0; k < 3; ++k)
            x.u32(0x04 + 4 * k, a3(b.animators[k]));
        for (uint32_t k = 0; k < 4; ++k)
            x.u32(0x10 + 4 * k, uint32_t(b.meshes[k]));
        for (uint32_t k = 0; k < 2; ++k)
            x.u32(0x20 + 4 * k, uint32_t(b.joints[k]));
    }
    w.u8(0xC8, uint8_t(f.mC8));
    w.u8(0xC9, uint8_t(f.mC9));
    w.u32(0xCC, 0x006EF744);
    w.u32(0xD0, f.jointCall.owner == &f ? w.address() : 0);
    w.u32(0xD4, uint32_t(f.jointCall.joint));
    w.u32(0xD8, f.mD8[0]);
    w.u32(0xDC, f.mD8[1]);
    floats(w, 0xE0, f.mE0, 3);
    floats(w, 0xEC, f.mEC, 3);
    w.u32(0xF8, f.mF8);
    w.f32(0xFC, f.mFC);
    w.u8(0x101, f.m101);
}

// The place of a word of a model's file, and the word when `read`: ours leaves an address in the file as it was read (docs/bch.md).
std::string wordAt(const BchWordAt& w, bool read) {
    if (!w.file)
        return "0";
    uint32_t v;
    std::memcpy(&v, bchBytes(*w.file, w.at, 4, 0), 4);
    return hx(w.file->sections[w.at.section].address3ds + w.at.offset) + (read ? ":" + hx(v) : "");
}

// What the flat Link's making left: his two instances with their meshes, and his three animators.
std::string flatText(const FlatLink* f, const LinkModel& link) {
    if (!f)
        return "-";
    std::string out;
    for (const ModelInstance* const i : {static_cast<const ModelInstance*>(f->painting), static_cast<const ModelInstance*>(f->bow)}) {
        out += instanceText(link, i);
        for (int32_t k = 0; k < i->meshes.ptrNum; ++k) {
            const MeshDraw* const d = static_cast<const MeshDraw*>(i->meshes.ptrs[k]);
            out += "," + hx(d->m88) + ":" + hx(d->mesh07);
        }
        out += ";";
    }
    const ModelInstance2& p = *f->painting;
    out += wordAt(p.texAddress, false) + "," + wordAt(p.texSize, true) + "," + words(p.matrix1F0, 12);
    for (const ModelAnimator* const a : {f->paintingLight, f->bowShoots, f->bowShivers})
        out += ";" + animatorText(a);
    return out;
}

void state(std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    BlockImage image;
    linkMoveImage(image, *gMove, gPlayer, kMade);
    std::ostringstream out;
    image.print(out);
    blocks = out.str();
    const LinkModel* const model = gMove->model;
    answer = model ? words(&model->m104, 1) + "," + (model->view ? hx(model->view->turn) : "-") : "-";
    heaps = {renderHeap()};
}

void give(uint32_t at, uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    if (at >= 0x3D0 && at < 0x3DC)
        gPlayer.m3D0[(at - 0x3D0) / 4] = f;
    else if (at == 0x5B0)
        gPlayer.m5AC.m04 = f;
    else if (at == 0x2CC)
        gPlayer.m2CC = v;
    else
        std::abort();
}

void gone(const std::string& what) {
    if (what == "model")
        gPlayer.model = nullptr;
    else if (what == "picture")
        gPlayer.model->view = nullptr;
    else if (what == "his")
        gMove->model = nullptr;
    else if (what == "world")
        Object00709DF8::sInstance = nullptr;
    else
        std::abort();
}

const sound_image::PmfName<PlayerPart604::Asked::Method> kAsked[] = {{&PlayerPart604::asked3417D0, 0x003417D0},
                                                                     {&PlayerPart604::asked3418B8, 0x003418B8},
                                                                     {&PlayerPart604::asked3427A0, 0x003427A0}};

}  // namespace

void linkMoveImage(BlockImage& image, const PlayerPart604& m, const Player& p, const MoveOf& of) {
    const Writer w = cleared(image.block(&m), m.k3dsSize);
    sound_image::disposer(w, 0x006E2FFC, m);
    w.u32(0x10, 0x006E3018);
    w.u32(0x14, 0x006F4D7C);
    w.u32(0x18, m.told.object == &m ? w.address() + 0x10 : 0);
    w.u32(0x20, m.told.method == &albw::player::TouchListener::touched ? 1 : 0);   // its first virtual function
    w.u32(0x24, m.player == &p ? of.player : 0);
    w.u32(0x28, a3(m.m28));
    w.u32(0x2C, a3(m.picture));
    w.u32(0x34, m.m34 && m.m34 == p.m5FC ? of.part5FC : 0);
    w.u32(0x38, a3(m.model));
    const std::pair<bool, uint32_t> own[] = {{m.place == p.m3D0, 0x3D0}, {m.lastPlace == p.m368, 0x368}, {m.speed == p.m3DC, 0x3DC},
                                             {m.angle == &p.m3E8, 0x3E8}, {m.wall == &p.m5AC, 0x5AC}};
    for (uint32_t i = 0; i < 5; ++i)
        w.u32(0x3C + 4 * i, own[i].first ? of.player + own[i].second : 0);
    w.u32(0x50, m.contacts && m.contacts == p.m5F4 ? of.contacts : 0);
    w.u32(0x60, m.m60 == p.m59C ? of.player + 0x59C : 0);
    for (const auto& [at, f] : fieldsOf(const_cast<PlayerPart604&>(m)))
        w.bytes(at, static_cast<const uint8_t*>(f.at), f.size);
    const PlayerPart604::Asked* const asks[] = {&m.ask3417D8, &m.ask3417D0, &m.ask3418B8, &m.ask3427A0, &m.ask342764};
    for (uint32_t i = 0; i < 5; ++i) {
        const Writer d = w.sub(0x184 + 0x10 * i);
        d.u32(0, 0x006F4AE8);
        d.u32(4, asks[i]->object == &m ? w.address() : 0);
        if (asks[i]->method == &PlayerPart604::asked3417D8 || asks[i]->method == &PlayerPart604::asked342764) {   // where in the vtable
            d.u32(8, asks[i]->method == &PlayerPart604::asked3417D8 ? 0xC : 0x10);
            d.u32(0xC, 1);
        } else {
            sound_image::pmf(d, 8, asks[i]->method, kAsked);
        }
    }
    w.u32(0x1F8, uint32_t(m.touchedActors.room));
    w.u32(0x1FC, m.touchedActors.data == m.touchedActors.items ? w.address() + 0x200 : 0);
    if (m.m28)
        flatImage(image, *m.m28, p, of.player);
}

bool linkMovePut(PlayerPart604& move, uint32_t at, uint32_t v) {
    const Fields fields = fieldsOf(move);
    const auto it = fields.find(at);
    if (it == fields.end())
        return false;
    std::memcpy(it->second.at, &v, it->second.size);
    return true;
}

bool linkMoveOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "lw")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    answer = "-";
    if (verb == "on") {
        renew(gPlayer);
        gPlayer.model = linkBody();
        gPlayer.m5F4 = &gContacts.clear();
        gPlayer.m5FC = &gPart5FC.clear();
        Object00709DF8::sInstance = &gWorld.clear();
        gMove = nullptr;
    } else if (verb == "him") {
        for (size_t i = 0; i < w.size(); i += 2)
            give(x(i), x(i + 1));
    } else if (verb == "world") {
        gWorld->room = {int8_t(x(0)), int32_t(x(1)), int16_t(x(2)), uint8_t(x(3))};
    } else if (verb == "file") {
        const albw::ArchiveRecord& record = *albw::ResourceRoot::sInstance->records[2];
        uint32_t hash = 0;
        for (const char c : w.at(0))
            hash = hash * 0x65 + uint8_t(c);
        uint8_t* entry = const_cast<uint8_t*>(record.entries);
        while (albw_ctr::le32(entry) < hash)
            entry += 0x10;
        const bool lost = w.at(1) == "-";
        albw_ctr::putLe32(entry, hash + lost);
        albw_ctr::putLe32(entry + 4, 0);
        if (w.size() > 2 && w[2] == "empty")
            std::memset(entry + 8, 0, 8);
        else if (!lost)
            std::memmove(entry + 8, record.entries + 0x10 * x(1) + 8, 8);
        if (w.size() > 2 && w[2] == "bare") {
            uint8_t* const bch = const_cast<uint8_t*>(record.fileData) + albw_ctr::le32(entry + 8);
            std::memset(bch + albw_ctr::le32(bch + 8) + 4, 0, 2);
        }
    } else if (verb == "untyped") {
        answer = "-";   // the original's own
    } else if (verb == "gone") {
        gone(w.at(0));
    } else if (verb == "make") {
        const sead::ScopedCurrentHeapSetter current(renderHeap());
        void* const block = sead::allocFromCurrentHeap(PlayerPart604::k3dsSize, sizeof(PlayerPart604));
        gMove = new (block) PlayerPart604(&gPlayer, sead::Heap::address3ds(block));
        state(answer, blocks, heaps);
        answer += ";" + flatText(gMove->m28, *linkBody());
        // What the 3DS has as the heap had it, by link_move_read.py's names: what ours has no word for, and what is 0 here.
        answer += ";left";
    } else if (verb == "put") {
        const Fields fields = fieldsOf(*gMove);
        for (size_t i = 0; i < w.size(); i += 2) {
            const uint32_t v = x(i + 1);
            std::memcpy(fields.at(x(i)).at, &v, fields.at(x(i)).size);
        }
        state(answer, blocks, heaps);
    } else if (verb == "forget") {
        gMove->forget();
        state(answer, blocks, heaps);
    } else if (verb == "speed") {
        const uint32_t v = x(0);
        std::memcpy(&linkBody()->m104, &v, 4);
        answer = "-";
    } else if (verb == "still") {
        gMove->still();
        state(answer, blocks, heaps);
    } else if (verb == "enter") {
        gMove->enter();
        state(answer, blocks, heaps);
    } else if (verb == "ground") {
        (x(0) ? gMove->ground : gMove->groundBefore).clear();
        state(answer, blocks, heaps);
    } else if (verb == "ask") {
        albw::LineAnswer contact;
        if (w.size() > 1) {
            contact.kind = uint16_t(x(1));
            for (int i = 0; i < 3; ++i) {
                const uint32_t v = x(size_t(2 + i));
                std::memcpy(&contact.normal[i], &v, 4);
            }
        }
        PlayerPart604::Asked& asked = x(0) == 0x194 ? gMove->ask3417D0 : x(0) == 0x1A4 ? gMove->ask3418B8 : gMove->ask3427A0;
        answer = hx(uint32_t((asked.object->*asked.method)(w.size() > 1 ? &contact : nullptr)));
    } else if (verb == "drop") {
        gMove->~PlayerPart604();
        gMove = nullptr;
        heaps = {renderHeap()};
    } else {
        std::abort();
    }
    return true;
}

}  // namespace objtest
