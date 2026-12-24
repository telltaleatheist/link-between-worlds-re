// Our side of the verbs of collision_flat.py, run from collision_ops.cpp.
#include "collision_flat.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "game/collision/collision_file.h"
#include "game/collision/collision_mgr.h"
#include "game/collision/file_shape.h"
#include "game/collision/near_faces.h"
#include "game/collision/shape.h"
#include "game/collision/wall_shapes.h"
#include "game/engine/camera_math.h"
#include "game/player/flat_walls.h"
#include "made_player.h"

namespace objtest {

namespace {

using albw::Collider;
using albw::CollisionMgr;
using albw::NearWall;
using albw::WallMemory;
using albw::WallTriangle;
using albw::player::PlayerContacts;

Kept<PlayerContacts> gContacts;
Kept<albw::player::ActorNumbers> gWithout;
std::vector<uint32_t> gNumbers;
const std::vector<Collider*>* gThere;
std::string gTold;
std::vector<float> gSays;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
uint32_t bitsOf(float v) {
    uint32_t b;
    std::memcpy(&b, &v, 4);
    return b;
}
float real(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
uint32_t crc32(const std::string& text) {
    uint32_t crc = 0xFFFFFFFF;
    for (const char c : text) {
        crc ^= uint8_t(c);
        for (int k = 0; k < 8; ++k)
            crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320 : 0);
    }
    return ~crc;
}
std::string words(const float* v, size_t n) {
    std::string out;
    for (size_t i = 0; i < n; ++i)
        out += (i ? "." : "") + hex(bitsOf(v[i]));
    return out;
}

std::string nameOf(const void* wall) {
    const WallMemory* const m = WallMemory::sInstance;
    for (uint32_t s = 0; m && s < 2; ++s) {
        const auto* const work = static_cast<const uint8_t*>(m->things[s].work);
        const auto* const at = static_cast<const uint8_t*>(wall);
        if (work && work <= at && at < work + WallMemory::kMost * sizeof(NearWall))
            return hex(s) + "/" + hex(uint32_t(size_t(at - work) / sizeof(NearWall)));
    }
    return wall ? "?" : "-";
}

std::string wall(const NearWall& w) {
    const WallTriangle& t = w.triangle;
    uint32_t file = 0, face = 0;
    for (size_t i = 0; i < gThere->size(); ++i) {
        const albw::FileShape* const shape = (*gThere)[i]->fileShape;
        if (t.file && shape && shape->bytes == t.file)
            file = uint32_t(i + 1), face = uint32_t(t.face - t.file);
    }
    const std::string text = hex(w.number) + "." + hex(w.layer) + "." + hex(file) + "." + hex(face) + "." + hex(t.number) + "." + words(t.fileCorner, 3) + "." + words(&t.fileDepth, 1) + "."
        + words(t.corner, 3) + "." + words(t.normal, 3) + "." + words(t.sides[0], 9) + "." + words(&t.depth, 1) + "." + words(&t.depthSquared, 1) + "." + words(&t.height, 1) + "." + hex(t.kind);
    return nameOf(&w) + ":" + hex(w.number) + ":" + hex(t.number) + ":" + hex(crc32(text)) + ":" + hex(w.nodes[0].prev != nullptr) + hex(w.nodes[0].next != nullptr);
}

std::string walls(size_t most = 3) {
    const WallMemory* const m = WallMemory::sInstance;
    if (!m)
        return "-";
    std::string out;
    for (const auto& set : m->things) {
        for (int32_t i = 0; i < set.ptrNum; ++i)
            out += (i ? " " : "") + wall(*static_cast<const NearWall*>(set.ptrs[i]));
        out += "|";
        size_t n = 0;
        for (const auto* s = set.freeHead; s && n < most; s = s->next, ++n)
            out += (n ? " " : "") + nameOf(s);
        out += ";";
    }
    return out + hex(uint32_t(m->faceCount));
}

std::string lists(const PlayerContacts& c) {
    std::string out;
    for (const sead::OffsetList& list : c.lists08) {
        out += (&list == c.lists08 ? "" : "|") + hex(uint32_t(list.size())) + " ";
        std::vector<const sead::ListNode*> there;
        for (const sead::ListNode* node = list.front(); node != list.end(); node = node->next) {
            out += (there.empty() ? "" : " ") + nameOf(static_cast<const sead::TListNode<NearWall>*>(node)->data);
            there.push_back(node);
        }
        for (const sead::ListNode* node = list.back(); node != list.end(); node = node->prev) {
            if (there.empty() || there.back() != node)
                std::abort();
            there.pop_back();
        }
    }
    return out;
}

std::string state() {
    const PlayerContacts& c = gContacts.get();
    std::string sets;
    for (const auto* set : c.walls)
        sets += set ? hex(uint32_t(set - WallMemory::sInstance->things)) : "-";
    const float* const box[] = {c.m7C, c.m88, c.m94};
    std::string out = sets + ";" + walls() + ";" + lists(c) + ";" + nameOf(c.on) + ";";
    for (const float* v : box)
        out += words(v, 3) + ".";
    return out + words(&c.mA0, 1);
}

struct Visitor final : albw::ShapeVisitor {
    explicit Visitor(uint32_t how) : left(how >> 8) {}
    void visit(const albw::Shape& shape, uint32_t number) override {
        const Collider* const c = CollisionMgr::sAsked;
        if (c->shape != &shape || c->actor != number)
            std::abort();
        gTold += (gTold.empty() ? "" : " ") + hex(uint32_t(std::find(gThere->begin(), gThere->end(), c) - gThere->begin())) + ":" + hex(number);
        if (--left == 0)
            albw::gShapeCells.count = 1;
    }
    uint32_t left;
};

int32_t gone(uint32_t which, PlayerContacts& contacts, albw::player::FlatWay& way, const albw::player::FlatQuestion& q) {
    const float up[3] = {0.0f, 1.0f, 0.0f};
    if (&contacts != &gContacts.get() || q.walls != &contacts.lists08[0] || std::memcmp(q.up, up, sizeof up) || way.stretches->data != way.stretches->own || way.contacts || way.on)
        std::abort();
    gTold += hex(which) + ":" + words(&way.left, 1) + "." + words(way.place, 3) + "." + words(way.along, 3) + "." + hex(way.m1C) + ".0.0." + hex(uint32_t(way.walls)) + ":"
        + hex(uint32_t(way.stretches->count)) + "." + hex(uint32_t(way.stretches->room)) + ":" + nameOf(q.on) + "," + words(q.place, 3) + "." + words(q.along, 3) + "." + words(q.normal, 3) + ","
        + words(&q.length, 1) + ":" + lists(contacts);
    way.stretches->count = int32_t(gSays.size() / 4);
    for (size_t i = 0; i < gSays.size() / 4; ++i) {
        way.stretches->own[i].length = gSays[4 * i];
        std::copy_n(&gSays[4 * i + 1], 3, way.stretches->own[i].normal);
    }
    return 3;
}

bool setWords(PlayerContacts& c, uint32_t at, uint32_t v) {
    const std::pair<uint32_t, float*> runs[] = {{0x30, c.m30}, {0x48, c.m48}, {0x54, c.m54}, {0x60, c.m60}, {0x94, c.m94}, {0x3B88, c.m3B88}, {0x3B94, c.m3B94}};
    for (const auto& [from, to] : runs)
        if (at >= from && at < from + 12)
            return to[(at - from) / 4] = real(v), true;
    if (at == 0xA0)
        c.mA0 = real(v);
    else if (at == 0x3BA4)
        c.m3BA4 = v;
    else if (at == 0x3BA8)
        c.m3BA8 = int32_t(v);
    else if (at == 0x3BAE)
        c.m3BAE = uint8_t(v);
    else if (at == 0x3DC3)
        c.m3DC3 = uint8_t(v);
    else
        return false;
    return true;
}

}  // namespace

bool flatVerb(const std::string& verb, const std::vector<std::string>& w, const std::vector<Collider*>& colliders, std::string& answer) {
    if (verb.rfind("fw", 0) != 0)
        return false;
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    gThere = &colliders;
    gTold.clear();
    PlayerContacts& c = gContacts.get();
    WallMemory* const m = WallMemory::sInstance;
    answer = "-";
    if (verb == "fwnew") {
        gContacts.renew();
        for (int i = 0; m && i < 2; ++i)
            m->things[i].clear();
        if (m)
            m->faceCount = 0;
    } else if (verb == "fwset") {
        for (size_t i = 1; i < w.size(); ++i)
            if (!setWords(c, x(0) + uint32_t(4 * (i - 1)), x(i)))
                std::abort();
    } else if (verb == "fwskip") {
        gNumbers.clear();
        for (size_t i = 0; w[0] != "-" && i < w.size(); ++i)
            gNumbers.push_back(x(i));
        const int32_t n = int32_t(gNumbers.size());
        c.without = n ? &gWithout.renew(albw::player::ActorNumbers{n, n, gNumbers.data()}) : nullptr;
    } else if (verb == "fwon") {
        c.on = w[0] == "-" ? nullptr : static_cast<NearWall*>(m->things[x(0)].ptrs[x(1)]);
    } else if (verb == "fwfill") {
        for (uint32_t i = 0; i < x(1); ++i)
            m->things[x(0)].emplaceBack();
    } else if (verb == "fwdry") {
        m->things[x(0)].freeHead = nullptr;
    } else if (verb == "fwwalls") {
        answer = walls(0x100);
    } else if (verb == "fwgone") {
        WallMemory::sInstance = nullptr;
    } else if (verb == "fwface" || verb == "fwplain") {
        Collider& of = *colliders.at(x(0));
        c.walls[0] = &m->things[0];
        c.walls[1] = &m->things[1];
        CollisionMgr::sAsked = w.back() == "-" ? nullptr : &of;
        if (verb == "fwface") {
            of.fileShape->face = of.fileShape->bytes + of.fileShape->file->offsets[albw::CollisionFile::Faces] + 16 * x(1);
            albw::player::addFace(c, *of.fileShape);
        } else {
            albw::player::addShape(c, *of.shape, of.actor);
        }
        CollisionMgr::sAsked = nullptr;
        answer = state();
    } else if (verb == "fwshapes") {
        Visitor visitor(x(0));
        const float place[3] = {real(x(3)), real(x(4)), real(x(5))};
        albw::gShapeCells.count = 0;
        albw::shapesNear(CollisionMgr::sInstance, place, visitor, x(2), real(x(6)), x(1));
        answer = gTold + ";" + hex(uint32_t(albw::gShapeCells.count)) + ";" + hex(CollisionMgr::sAsked != nullptr);
    } else if (verb == "fwahead") {
        gSays.clear();
        for (size_t i = 2; i < w.size(); ++i)
            gSays.push_back(real(x(i)));
        const auto game = albw::player::gFlatWallParts;
        albw::player::gFlatWallParts = {[](PlayerContacts& o, albw::player::FlatWay& way, const albw::player::FlatQuestion& q) { return gone(0, o, way, q); },
                                        [](PlayerContacts& o, albw::player::FlatWay& way, const albw::player::FlatQuestion& q) { return gone(1, o, way, q); }};
        float out[3] = {real(0xA5A5A5A5), real(0xA5A5A5A5), real(0xA5A5A5A5)};
        const bool met = albw::player::flatAhead(c, out, int32_t(x(0)), real(x(1)));
        albw::player::gFlatWallParts = game;
        answer = hex(met) + ";" + words(out, 3) + ";" + gTold + ";" + state();
    } else if (verb == "fwput") {
        float v[21];
        for (size_t i = 0; i < 21; ++i)
            v[i] = real(x(i + 1));
        WallTriangle from, out;
        std::copy_n(v, 3, from.corner);
        std::copy_n(v + 3, 3, from.normal);
        std::copy_n(v + 6, 9, from.sides[0]);
        from.depth = v[15];
        from.height = v[16];
        from.kind = uint16_t(x(18));
        out.put(from, w[0] == "-" ? nullptr : colliders.at(x(0))->transform, v + 18);
        answer = words(out.corner, 3) + "." + words(out.normal, 3) + "." + words(out.sides[0], 9) + "." + words(&out.depth, 1) + "." + words(&out.depthSquared, 1) + "." + words(&out.height, 1) + "." + hex(out.kind);
    } else if (verb == "fwbetween") {
        float v[6], turn[4];
        for (size_t i = 0; i < 6; ++i)
            v[i] = real(x(i));
        const bool is = albw::quat_between(turn, v, v + 3);
        answer = words(turn, 4) + "." + hex(is);
    } else if (verb == "fwfresh") {
        albw::ShapeTransform& t = *colliders.at(x(0))->transform;
        t.refresh();
        answer = words(t.stretch, 3) + "." + words(&t.perStretch, 1) + "." + words(&t.leastStretch, 1) + "." + words(t.turn, 9) + "." + words(t.matrix, 9) + "." + words(t.inverse, 9) + "." + words(t.normals, 9)
            + "." + hex(t.flags);
    } else {
        std::abort();
    }
    return true;
}

}  // namespace objtest
