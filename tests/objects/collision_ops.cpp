// Our side of collision_read.py's operation, run from startup_cli.cpp.
#include "collision_ops.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <set>
#include <sstream>

#include "block_image.h"
#include "boot_image.h"
#include "collision_hits.h"
#include "collision_near.h"
#include "collision_flat.h"
#include "course_ops.h"
#include "game/app/resource_root.h"
#include "game/collision/ball.h"
#include "game/collision/gathered.h"
#include "game/collision/collision_mgr.h"
#include "game/collision/file_face.h"
#include "game/collision/file_shape.h"
#include "game/collision/file_tree.h"
#include "game/collision/line.h"
#include "game/collision/moved_ball.h"
#include "game/collision/shape_line.h"
#include "game/collision/shape_pair.h"
#include "game/collision/wall_shapes.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/player/player.h"
#include "game/player/state_machine.h"
#include "game/sead/resource_mgr.h"
#include "sound_image.h"

namespace objtest {

namespace {

using albw::CollisionFile;
using albw::CollisionMgr;
using albw::WallMemory;
using albw::WallTriangle;
using sound_image::kNodes;
using Writer = BlockImage::Writer;

constexpr uint32_t kFileEnd = 0x2E300000, kTriangle = 0x2E000100, kGiven = 0x2E000040;   // collision_read.py's memory
constexpr uint32_t kShapes = 0x00734884, kPlane = 0x007348EC, kBox = 0x007349BC;

CollisionFile* gFile;
std::set<const CollisionFile*> gLoaded;
std::vector<albw::Collider*> gColliders;
std::unique_ptr<uint8_t[]> gBytes;   // just as long as the file, so that a read past it shows under a sanitizer

uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }
std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
float real(const std::string& s) {
    const uint32_t v = uint32_t(std::stoul(s, nullptr, 16));
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
uint32_t crc32(const uint8_t* p, size_t n) {
    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < n; ++i) {
        crc ^= p[i];
        for (int k = 0; k < 8; ++k)
            crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320 : 0);
    }
    return ~crc;
}
void clear(const Writer& w, uint32_t size) {
    for (uint32_t i = 0; i < size; ++i)
        w.u8(i, 0);
}
template <uint32_t N>
void floats(const Writer& w, uint32_t at, const float (&v)[N]) {
    for (uint32_t i = 0; i < N; ++i)
        w.f32(at + 4 * i, v[i]);
}

void triangle(const Writer& w, const WallTriangle& t) {
    w.u32(0, a3(t.file));
    w.u32(4, a3(t.face));
    w.u32(8, t.number);
    floats(w, 0xC, t.fileCorner);
    w.f32(0x18, t.fileDepth);
    floats(w, 0x1C, t.corner);
    floats(w, 0x28, t.normal);
    for (uint32_t i = 0; i < 3; ++i)
        floats(w, 0x34 + 12 * i, t.sides[i]);
    w.f32(0x58, t.depth);
    w.f32(0x5C, t.depthSquared);
    w.f32(0x60, t.height);
    w.u16(0x64, t.kind);
}

void wallMemory(BlockImage& img) {
    if (!WallMemory::sInstance)
        return;
    const WallMemory& m = *WallMemory::sInstance;
    const Writer w = img.block(&m);
    clear(w, m.k3dsSize);
    for (uint32_t i = 0; i < 2; ++i) {
        const auto& t = m.things[i];
        const Writer a = w.sub(0x14 * i);
        a.u32(0, uint32_t(t.ptrNum));
        a.u32(4, uint32_t(t.ptrNumMax));
        if (!t.work)
            continue;
        const Writer b = img.block(t.work);
        const auto slot3ds = [&](const void* s) {
            return s ? b.address() + uint32_t((static_cast<const uint8_t*>(s) - static_cast<const uint8_t*>(t.work)) / sizeof(WallMemory::Thing)) * 0x80 : 0;
        };
        for (const auto* s = t.freeHead; s; s = s->next)
            b.u32(slot3ds(s) - b.address(), slot3ds(s->next));
        a.u32(8, slot3ds(t.ptrs));
        a.u32(0xC, slot3ds(t.freeHead));
        a.u32(0x10, b.address());
    }
    w.u32(0x28, uint32_t(m.faceCount));
    w.u32(0x2C, uint32_t(m.mostFaces));
    w.u32(0x30, m.faces == m.ownFaces ? w.address() + 0x34 : 1);
    for (uint32_t i = 0; i < 0x100; ++i) {
        const WallMemory::Face& f = m.ownFaces[i];
        const Writer v = w.sub(0x34 + 0x148 * i);
        triangle(v, f.triangle);
        v.bytes(0x68, f.m68, sizeof f.m68);
        v.u32(0xA4, uint32_t(f.sideCount));
        v.u32(0xA8, uint32_t(f.mostSides));
        v.u32(0xAC, f.sides == f.ownSides ? v.address() + 0xB0 : 1);
        for (uint32_t k = 0; k < 2; ++k) {
            v.bytes(0xB0 + 0x4C * k, f.ownSides[k].bytes, 0x48);
            v.u32(0xF8 + 0x4C * k, f.ownSides[k].m48);
        }
    }
    for (uint32_t i = 0; i < 9; ++i)
        w.u32(0x14834 + 4 * i, m.m14834[i]);
}

void shapes(BlockImage& img) {
    const Writer table = img.at(kShapes);
    const WallTriangle *plane = albw::gWallShapes[albw::Shape::Plane].triangles, *box = albw::gWallShapes[albw::Shape::Box].triangles;
    for (uint32_t i = 0; i < albw::kWallShapes; ++i) {
        const auto& s = albw::gWallShapes[i];
        table.u32(8 * i, uint32_t(s.count));
        table.u32(8 * i + 4, !s.triangles ? 0 : s.triangles == plane ? kPlane : s.triangles == box ? kBox : 1);
    }
    for (const auto& [at, from, count] : {std::tuple{kPlane, plane, 2u}, std::tuple{kBox, box, 12u}})
        for (uint32_t i = 0; from && i < count; ++i) {
            const Writer w = img.at(at + 0x68 * i);
            clear(w, 0x68);
            triangle(w, from[i]);
        }
}

void corners(BlockImage& img) {
    const Writer w = img.at(0x00733E3C);
    for (uint32_t i = 0; i < 0x100; ++i)
        w.u32(4 * i, uint32_t(albw::gWallCorners[i]));
}

// The collision's loader, its place in the manager's list and what is after it.
void loader(BlockImage& img) {
    const CollisionMgr& m = *CollisionMgr::sInstance;
    const Writer w = img.at(a3(&m) + 0xBF48);
    w.u32(0, uint32_t(m.mBF48));
    w.u8(4, m.stop);
    w.u8(5, m.mBF4D);
    if (!m.loader)
        return;
    const Writer f = w.sub(8);
    sound_image::disposer(f, 0x006F6F34, *m.loader);
    const sead::ListImpl& list = sead::ResourceMgr::sInstance->factories;
    const uint32_t list3ds = sead::ResourceMgr::sInstance->singletonDisposer.objectAddress3ds + 0x10;
    img.name(&list.startEnd, list3ds, kNodes);
    img.name(&list, list3ds);
    for (const sead::ListNode* n = list.front(); n != list.end(); n = n->next)
        img.name(n, static_cast<const sead::TListMember<sead::ResourceFactory>*>(n)->data->objectAddress3ds + 0x10, kNodes);
    f.ptr(0x10, m.loader->listNode.prev, kNodes);
    f.ptr(0x14, m.loader->listNode.next, kNodes);
    f.u32(0x18, m.loader->listNode.data->objectAddress3ds);
    f.ptr(0x1C, m.loader->listNode.list);
    boot_image::safeString32(f.sub(0x20), m.loader->ext);
}

std::string factories() {
    std::string out;
    for (const sead::ListNode* n = sead::ResourceMgr::sInstance->factories.front(); n != sead::ResourceMgr::sInstance->factories.end(); n = n->next)
        out += std::string(",") + static_cast<const sead::TListMember<sead::ResourceFactory>*>(n)->data->ext.cstr();
    return out;
}

// The file as an object. `bytes3ds`: where its bytes are on the 3DS.
void fileImage(BlockImage& img, const CollisionFile& f, uint32_t bytes3ds) {
    const Writer w = img.block(&f);
    w.u32(0, 0x006F0EF4);
    w.u32(4, 0);
    w.u32(8, 0);
    w.u32(0xC, w.address());
    w.u32(0x10, 0);
    w.u32(0x14, f.data ? bytes3ds : 0);
    w.u32(0x18, f.dataSize);
    w.u32(0x1C, f.roundupSize);
    w.u32(0x20, f.flags);
    w.u32(0x24, 0x006F5B80);
    w.u32(0x28, w.address() + 0x30);
    w.u32(0x2C, 0x80);
    w.bytes(0x30, f.name.cstr(), uint32_t(std::strlen(f.name.cstr()) + 1));
    w.u8(0xAF, 0);
    w.u8(0xB0, f.slotIndex);
    w.u8(0xB1, uint8_t(f.recordIndex));
    w.u32(0xB4, f.file ? bytes3ds : 0);
    if (f.file)
        for (uint32_t i = 0; i < 4; ++i)
            w.u32(0xB8 + 4 * i, f.offsets[i]);
    w.u32(0xC8, uint32_t(f.nodeCount));
    w.ptr(0xCC, f.nodes);
    floats(w, 0xD0, f.boxMin);
    floats(w, 0xDC, f.boxMax);
    w.f32(0xE8, f.radiusSquared);
    if (f.nodes) {
        const Writer n = img.block(f.nodes);
        for (int32_t i = 0; i < f.nodeCount; ++i) {
            n.u32(8 * uint32_t(i), a3(f.nodes[i].prev));
            n.u32(8 * uint32_t(i) + 4, a3(f.nodes[i].next));
        }
    }
}

void vectors(const Writer& w, const albw::Shape& s) {
    floats(w, 0x04, s.position);
    floats(w, 0x10, s.from);
    floats(w, 0x1C, s.last);
    w.u16(0x28, s.flags);
    w.u32(0x2C, s.m2C);
    w.u8(0x30, s.updated);
    floats(w, 0x34, s.boxMin);
    floats(w, 0x40, s.boxMax);
    w.u32(0x4C, s.m4C);
    w.u32(0x50, s.m50);
    w.u16(0x54, uint16_t(s.type));
}

// A shape from a file. `whole`: with what its maker leaves as the heap was.
void fileShape(BlockImage& img, const albw::FileShape& s, bool whole) {
    const Writer w = whole ? img.at(a3(&s)) : img.block(&s);
    const auto* const moved = dynamic_cast<const albw::MovedFileShape*>(&s);
    if (whole)
        clear(w, moved ? moved->k3dsSize : s.k3dsSize);
    w.u32(0, moved ? 0x006F0F40 : 0x006F0E50);
    vectors(w, s);
    w.u32(0x58, a3(s.file));
    // where its bytes are is not the 3DS's: they are read through it instead (leads)
    w.u32(0x5C, s.bytes ? 1 : 0);
    w.u32(0x60, s.m60);
    w.u16(0x64, s.kind);
    w.u32(0x68, s.number);
    w.u16(0x6C, s.part);
    w.u32(0x70, s.face ? 1 : 0);
    w.u32(0x74, s.cube ? 1 : 0);
    sound_image::listImpl(img, w, 0x78, s.touched);
    w.u32(0x84, 0);
    w.bytes(0x88, s.nearFaces, sizeof s.nearFaces);
    w.u32(0x48C, w.address() + 0x86);
    if (whole) {
        w.u32(0x488, s.nearEnd ? 1 : 0);
        floats(w, 0x490, s.nearPlace);
        w.f32(0x49C, s.nearRadius);
        w.u8(0x4A0, s.nearSeveral);
    }
    if (!moved)
        return;
    const albw::ShapeTransform& t = moved->transform;
    const Writer v = w.sub(0x4A4);
    v.u32(0, t.shape == &s ? w.address() : 1);
    floats(v, 0x04, t.stretch);
    v.f32(0x10, t.perStretch);
    if (whole)
        v.f32(0x14, t.leastStretch);
    floats(v, 0x18, t.turn);
    floats(v, 0x3C, t.matrix);
    floats(v, 0x60, t.inverse);
    floats(v, 0x84, t.normals);
    v.u8(0xA8, t.flags);
}

void collider(BlockImage& img, const albw::Collider& c) {   // as it is made: in no list
    const Writer w = img.block(&c);
    sound_image::disposer(w, 0x006ED880, c);
    w.u32(0x10, a3(c.fileShape));
    const auto* const moved = dynamic_cast<const albw::MovedFileShape*>(c.fileShape);
    w.u32(0x14, !c.transform ? 0 : moved && c.transform == &moved->transform ? a3(moved) + 0x4A4 : 1);
    w.u32(0x18, a3(c.shape));
    w.u32(0x1C, c.layer);
    w.u32(0x20, c.actor);
    w.u16(0x24, c.m24);
    w.u32(0x28, c.watcher ? 1 : 0);
    w.u16(0x2C, uint16_t(c.room));
    w.u32(0x30, c.node.prev ? 1 : 0);
    w.u32(0x34, c.node.next ? 1 : 0);
    w.u32(0x38, c.node.data == &c ? w.address() : 1);
    w.u32(0x3C, c.node.list ? 1 : 0);
    w.u32(0x40, c.m40);
    w.u8(0x44, c.on);
}

void shapesWhole(BlockImage& img, const albw::Collider& c) {
    if (c.fileShape)
        fileShape(img, *c.fileShape, true);
    if (const auto* const ball = dynamic_cast<const albw::BallShape*>(c.shape)) {
        const Writer w = img.at(a3(ball));
        clear(w, ball->k3dsSize);
        w.u32(0, 0x006F0EAC);
        vectors(w, *ball);
        w.f32(0x58, ball->half);
    }
}

std::string leads(const albw::Collider& c) {
    const albw::FileShape& s = *c.fileShape;
    if (!s.file || !s.bytes)
        return hex(a3(s.file)) + "," + hex(s.bytes ? 1 : 0);
    return hex(a3(s.file)) + "," + hex(s.bytes == s.file->file) + "," + hex(crc32(s.bytes + 0x10, s.file->dataSize - 0x10));
}

// Collects the faces it is told of, and wants no more after `left` of them.
struct Told final : albw::FaceVisitor {
    void visit(albw::FileShape& shape) override {
        faces.push_back(uint32_t((shape.face - shape.bytes - shape.file->offsets[CollisionFile::Faces]) / 16));
        if (--left == 0)
            albw::FileQuestion::sNow.enough = 1;
    }
    std::vector<uint32_t> faces;
    uint32_t left = 0;
};

// Many numbers as how many there are and a sum over them.
std::string some(const std::vector<uint32_t>& v) {
    std::string out;
    for (size_t i = 0; i < v.size(); ++i)
        out += (i ? "." : "") + hex(v[i]);
    return v.size() <= 40 ? out : hex(uint32_t(v.size())) + "#" + hex(crc32(reinterpret_cast<const uint8_t*>(out.data()), out.size()));
}

void forget(albw::FileShape& s, uint8_t with) {
    s.touched.clear();
    std::memset(s.nearFaces, with, sizeof s.nearFaces);
    s.nearEnd = with ? s.nearFaces : nullptr;
    s.face = s.cube = nullptr;
}

// The ways into the tree of the shape's file, once for each group of numbers in `w` from `from` on.
std::string ask(albw::FileShape& s, const std::string& way, uint32_t how, const std::vector<std::string>& w, size_t from) {
    albw::FileQuestion& q = albw::FileQuestion::sNow;
    const size_t each = way == "point" ? 5 : way == "whole" ? 7 : way == "box" ? 11 : 13;
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    std::string out;
    s.nearSeveral = how >> 1 & 1;
    for (; from < w.size(); from += each) {
        if ((how & 4) == 0)
            forget(s, 0xEE);
        q.mask = x(from);
        q.radius = real(w[from + 1]);
        for (size_t i = 0; i < 3; ++i)
            q.place[i] = real(w[from + 2 + i]);
        q.gathering = how & 1;
        q.enough = how >> 3 & 1;
        Told told;
        told.left = how >> 8;
        const float place[3] = {q.place[0], q.place[1], q.place[2]};
        if (way == "point") {
            q.mask = 0;
            albw::visitCubeAt(s, place, x(from), told);
        } else if (way == "box") {
            float ends[6];
            for (size_t i = 0; i < 6; ++i)
                ends[i] = real(w[from + 5 + i]);
            q.mask = 0;
            albw::visitBox(s, ends, ends + 3, x(from), told);
        } else {
            const uint64_t cubes = uint64_t(s.file->offsets[CollisionFile::Cells]) + x(from + 5);
            if (way == "whole")
                albw::visitWholeCube(s, cubes, x(from + 6), told);
            else
                albw::visitCubePart(s, cubes, x(from + 6), told, {{x(from + 7), x(from + 8), x(from + 9)}, {x(from + 10), x(from + 11), x(from + 12)}});
        }
        std::vector<uint32_t> gathered, touched[2];
        if (s.nearEnd)
            gathered.assign(s.nearFaces, s.nearEnd);
        for (int back = 0; back < 2; ++back)
            for (const sead::ListNode* n = back ? s.touched.back() : s.touched.front(); n != s.touched.end(); n = back ? n->prev : n->next)
                touched[back].push_back(uint32_t(n - s.file->nodes));
        out += " " + some(told.faces) + ";" + some(gathered) + ";" + hex(crc32(reinterpret_cast<const uint8_t*>(s.nearFaces), sizeof s.nearFaces)) + ";"
            + hex(uint32_t(s.touched.count)) + "[" + some(touched[0]) + "|" + some(touched[1]) + "];" + (s.face ? hex(uint32_t(s.face - s.bytes)) : "-") + ";"
            + (s.cube ? hex(uint32_t(s.cube - s.bytes)) : "-") + ";" + hex(q.mask) + "," + hex(q.enough);
    }
    s.nearSeveral = 0;
    return out;
}

std::string hexOf(const float* v, size_t n) {
    std::string out;
    for (size_t i = 0; i < n; ++i) {
        uint32_t b;
        std::memcpy(&b, v + i, 4);
        out += (i ? "." : "") + hex(b);
    }
    return out;
}

std::string gOrder;   // who was told or asked of a ball, in order

// Takes down each answer; its replies are the bits of `replies`, round and round, and at the `left`th it writes 1 to `flag`.
struct Listener final : albw::LineListener {
    bool met(const albw::LineAnswer& a) override {
        gOrder += gOrder.empty() ? "L" : "/L";
        out += "<" + hexOf(a.normal, 3) + "," + hexOf(a.place, 3) + "," + hexOf(&a.m1C, 1) + "," + hex(a.kind) + "," + hex(a.m24) + "," + hex(a.number) + "," + hex(a.part)
             + "," + (a.reaction ? "1" : "0") + "," + hex(a.m38) + (named ? "," + nameOf(CollisionMgr::sAsked) : "") + ">";
        if (--left == 0) {
            if (end)
                *end = nullptr;
            else
                *flag = 1;
        }
        const bool reply = replies & 1;
        replies = replies >> 1 | replies << 31;
        return reply;
    }
    static std::string nameOf(const albw::Collider* c) {
        const auto at = std::find(gColliders.begin(), gColliders.end(), c);
        return c && at != gColliders.end() ? hex(uint32_t(at - gColliders.begin())) : "-";
    }
    std::string out;
    uint32_t left = 0, replies = 0;
    uint8_t* flag = nullptr;
    const float** end = nullptr;   // a way's end that is taken away then, in place of what is written to `flag`
    bool named = false;   // with the collider that is asked
};

struct Watcher final : albw::ColliderWatcher {
    void touched(const uint32_t& number, bool byBall) override {
        gOrder += gOrder.empty() ? "W" : "/W";
        out += "(" + hex(number) + "," + hex(byBall) + ")";
    }
    std::string out;
};
Watcher gWatcher;

// The world, or with `only` one collider, asked whether lines meet something: once for each group of numbers in `w` from `from` on.
std::string metOf(albw::Collider* only, uint32_t how, uint32_t layers, uint32_t number, const std::vector<std::string>& w, size_t from) {
    CollisionMgr* const m = CollisionMgr::sInstance;
    std::string out;
    for (; from < w.size(); from += 8) {
        float start[3], end[3], place[3], push[6] = {};
        for (size_t i = 0; i < 3; ++i) {
            start[i] = real(w.at(from + 2 + i));
            end[i] = place[i] = real(w.at(from + 5 + i));
        }
        Listener told;
        told.named = true;
        told.replies = uint32_t(std::stoul(w.at(from + 1), nullptr, 16));
        told.left = how >> 8;
        told.flag = how & 0x80 ? reinterpret_cast<uint8_t*>(&CollisionMgr::sLineCells.count) : m ? &m->stop : nullptr;
        gWatcher.out.clear();
        albw::LineQuery query;
        query.listener = how & 2 ? &told : nullptr;
        query.number = number;
        query.mask = uint32_t(std::stoul(w.at(from), nullptr, 16));
        query.from = how & 0x20 ? nullptr : start;
        query.to = how & 0x40 ? nullptr : end;
        query.gathered = how >> 2 & 1;
        query.place = how & 1 ? how & 0x10 ? end : place : nullptr;
        if (only && m)
            m->stop = how >> 3 & 1;
        albw::player::StateMachineHost& host = albw::player::gameHost();
        const bool met = only ? only->line(how & 1 ? push : nullptr, query)
            : how & 8 ? host.call4A8030(host.object709D28(), &query, int32_t(layers)) != 0 : CollisionMgr::line(m, query, layers);
        out += " " + hex(met) + ";" + hexOf(push, 6) + ";" + hexOf(place, 3) + ";" + hexOf(end, 3) + ";" + told.out + gWatcher.out + ";" + hex(m ? m->stop : 0) + ","
            + Listener::nameOf(CollisionMgr::sAsked);
    }
    return out;
}

// What a plain shape's own numbers are, from +0x58 on.
std::vector<float*> numbersOf(albw::Shape& s) {
    std::vector<float*> out;
    const auto add = [&](float* v, size_t n) {
        for (size_t i = 0; i < n; ++i)
            out.push_back(v + i);
    };
    if (auto* const plane = dynamic_cast<albw::PlaneShape*>(&s)) {
        add(plane->normal, 3);
        add(&plane->distance, 1);
    } else if (auto* const ball = dynamic_cast<albw::BallShape*>(&s)) {
        add(&ball->half, 1);
    } else if (auto* const cylinder = dynamic_cast<albw::CylinderShape*>(&s)) {
        add(cylinder->size, 3);
    } else if (auto* const box = dynamic_cast<albw::BoxShape*>(&s)) {
        add(box->size, 3);
        add(box->matrix, 9);
    } else if (auto* const capsule = dynamic_cast<albw::CapsuleShape*>(&s)) {
        add(capsule->ends[0], 3);
        add(capsule->ends[1], 3);
        add(&capsule->radius, 1);
    }
    return out;
}

// A line asked of the shape, once for each group of numbers in `w` from `from` on.
std::string lineOf(albw::Collider& c, uint32_t how, const std::vector<std::string>& w, size_t from) {
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    albw::FileShape& s = *c.fileShape;
    CollisionMgr* const m = CollisionMgr::sInstance;
    float push[6] = {};
    std::string out;
    for (; from < w.size(); from += 8) {
        float start[3], end[3];
        for (size_t i = 0; i < 3; ++i) {
            start[i] = real(w.at(from + 2 + i));
            end[i] = real(w.at(from + 5 + i));
        }
        if ((how & 0x10) == 0)
            std::fill(push, push + 6, 0.0f);
        if (m)
            m->stop = how >> 3 & 1;
        Listener told;
        told.replies = x(from + 1);
        told.left = how >> 8;
        told.flag = how & 0x20 ? &c.transform->flags : m ? &m->stop : nullptr;
        albw::LineQuery query;
        query.listener = how & 2 ? &told : nullptr;
        query.mask = x(from);
        query.from = start;
        query.to = end;
        query.gathered = how >> 2 & 1;
        s.face = nullptr;
        const bool met = s.line(how & 1 ? push : nullptr, query);
        const albw::FileQuestion& q = albw::FileQuestion::sNow;
        out += " " + hex(met) + ";" + hexOf(push, 6) + ";" + told.out + ";" + hexOf(q.from, 3) + "," + hexOf(q.to, 3) + "," + hexOf(q.way, 3) + "," + hexOf(&q.depth, 1) + ","
            + hexOf(&q.m60, 1) + "," + hex(q.mask) + "," + hex(q.met) + hex(q.answered) + hex(q.enough) + ";" + (s.face ? hex(uint32_t(s.face - s.bytes)) : "-");
    }
    if (m)
        m->stop = 0;
    return out;
}

// A ball asked of the shape, once for each group of numbers in `w` from `from` on.
std::string ballOf(albw::Collider& c, uint32_t how, const std::vector<std::string>& w, size_t from) {
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    albw::FileShape& s = *c.fileShape;
    float push[6] = {};
    std::string out;
    for (; from < w.size(); from += 13) {
        float start[3], end[3];
        albw::BallQuery query;
        for (size_t i = 0; i < 3; ++i) {
            start[i] = real(w.at(from + 2 + i));
            end[i] = real(w.at(from + 5 + i));
            query.offset[i] = real(w.at(from + 10 + i));
        }
        if ((how & 0x10) == 0)
            std::fill(push, push + 6, 0.0f);
        uint8_t nowhere = 0;
        Listener told;
        told.replies = x(from + 1);
        told.left = how >> 8;
        told.flag = how & 0x20 ? &c.transform->flags : &nowhere;
        query.listener = how & 2 ? &told : nullptr;
        query.mask = x(from);
        query.from = start;
        query.to = end;
        query.length = real(w.at(from + 8));
        query.radius = real(w.at(from + 9));
        query.gathered = how >> 2 & 1;
        query.steep = how >> 3 & 1;
        s.face = nullptr;
        const bool met = s.ball(how & 1 ? push : nullptr, query);
        const albw::FileQuestion& q = albw::FileQuestion::sNow;
        out += " " + hex(met) + ";" + hexOf(push, 6) + ";" + told.out + ";" + hexOf(q.place, 3) + "," + hexOf(&q.radius, 1) + "," + hexOf(q.start, 3) + "," + hexOf(q.way, 3) + ","
            + hexOf(&q.depth, 1) + "," + hexOf(&q.m60, 1) + "," + hexOf(&q.length, 1) + "," + hex(q.mask) + "," + hex(q.met) + hex(q.answered) + hex(q.enough) + ";"
            + (s.face ? hex(uint32_t(s.face - s.bytes)) : "-");
    }
    return out;
}

// Balls one after the other, from the groups of numbers in `w` from `from` on, and their ends.
struct Balls {
    Balls(uint32_t how, const std::vector<std::string>& w, size_t from) : queries((w.size() - from) / 13), ends(queries.size() * 6) {
        for (size_t k = 0; k < queries.size(); ++k, from += 13) {
            albw::BallQuery& query = queries[k];
            float* const at = &ends[6 * k];
            for (size_t i = 0; i < 3; ++i) {
                at[i] = real(w.at(from + 2 + i));
                at[3 + i] = real(w.at(from + 5 + i));
                query.offset[i] = real(w.at(from + 10 + i));
            }
            query.mask = uint32_t(std::stoul(w.at(from), nullptr, 16));
            query.from = how & 0x20 ? nullptr : at;
            query.to = how & 0x40 ? nullptr : at + 3;
            query.length = real(w.at(from + 8));
            query.radius = real(w.at(from + 9));
            query.gathered = how >> 2 & 1;
            query.steep = how >> 3 & 1;
        }
    }
    std::vector<albw::BallQuery> queries;
    std::vector<float> ends;
};

std::string nearEnd(const albw::FileShape& s) { return s.nearEnd ? hex(uint32_t(s.nearEnd - s.nearFaces)) : "-"; }

// What the gathering leaves of the question.
std::string askedAfter(const albw::FileShape& s) {
    const albw::FileQuestion& q = albw::FileQuestion::sNow;
    return nearEnd(s) + "," + hexOf(q.place, 3) + "," + hexOf(&q.radius, 1) + "," + hex(q.mask) + "," + hex(q.met) + hex(q.answered) + hex(q.gathering) + hex(q.enough)
           + "," + (s.face ? hex(uint32_t(s.face - s.bytes)) : "-");
}

void clearFlags() {
    albw::FileQuestion& q = albw::FileQuestion::sNow;
    q.met = q.answered = q.gathering = q.enough = 0;
}

// The test's own answers to a ball asked of a file's faces, round and round.
struct FacesAnswer {
    uint32_t how;
    float way[3];
};
std::vector<FacesAnswer> gFaces;
size_t gFacesAsked;

bool facesAnswer(albw::FileShape& shape, float push[6], const albw::LineQuery& q) {
    const auto at = std::find_if(gColliders.begin(), gColliders.end(), [&](const albw::Collider* c) { return c->fileShape == &shape; });
    char flags[8];
    std::snprintf(flags, sizeof flags, "%02x%02x", unsigned(q.gathered), unsigned(q.m29));
    gOrder += (gOrder.empty() ? "F" : "/F") + hex(uint32_t(at - gColliders.begin())) + ":" + (push ? hexOf(push, 6) : "-") + ";" + hexOf(q.to, 3) + "," + hexOf(q.from, 3) + ","
        + hexOf(&q.m24, 1) + "," + hexOf(&q.m2C, 1) + "." + hexOf(q.m30, 3) + "," + hex(q.number) + "," + hex(q.mask) + "," + hex(q.m10) + "," + flags + ","
        + Listener::nameOf(CollisionMgr::sAsked);
    const FacesAnswer& a = gFaces.at(gFacesAsked++ % gFaces.size());
    if (push && (a.how & 2))
        for (int i = 0; i < 3; ++i) {
            push[i] = std::min(push[i], a.way[i]);
            push[3 + i] = std::max(push[3 + i], a.way[i]);
        }
    return a.how & 1;
}

// A ball asked of the collider `only`, or moved through the world, once for each group of numbers in `w`.
std::string rolled(const std::vector<std::string>& w, bool roll) {
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const uint32_t how = x(roll ? 0 : 1);
    const size_t each = roll ? 12 : 13;
    CollisionMgr* const m = CollisionMgr::sInstance;
    std::string out;
    for (size_t g = roll ? 6 : 2; g < w.size(); g += each) {
        float start[3], end[3], place[3], push[6] = {};
        albw::LineQuery query;
        for (size_t i = 0; i < 3; ++i) {
            start[i] = real(w.at(g + (roll ? 2 : 5) + i));
            end[i] = place[i] = real(w.at(g + (roll ? 5 : 2) + i));
            query.m30[i] = real(w.at(g + (roll ? 9 : 10) + i));
        }
        Listener told;
        told.named = true;
        told.replies = x(g + 1);
        told.left = roll ? how >> 12 : 0;
        told.flag = how & 0x80 ? reinterpret_cast<uint8_t*>(&albw::gBallSquares[how >> 11 & 1][how >> 10 & 1].count) : m ? &m->stop : nullptr;
        gWatcher.out.clear();
        gOrder.clear();
        query.place = how & 1 ? how & 0x10 ? end : place : nullptr;
        query.listener = how & 2 ? &told : nullptr;
        query.number = roll ? x(2) : 7;
        query.m10 = uint16_t(roll ? x(3) : 0x1234);
        query.mask = x(g);
        query.to = how & 0x40 ? nullptr : end;
        query.from = how & 0x20 ? nullptr : start;
        told.end = how & 0x100 ? &query.to : nullptr;
        query.gathered = how >> 2 & 1;
        query.m29 = (how & 0x200) == 0;
        query.m2C = real(w.at(g + 8));
        query.m24 = roll ? NAN : real(w.at(g + 9));
        bool met;
        if (roll) {
            met = (how & 8 ? CollisionMgr::ballInRoom : CollisionMgr::ball)(m, query, x(1), real(w.at(4)), real(w.at(5)));
        } else {
            albw::BallShape ball;
            std::copy(end, end + 3, ball.position);
            std::copy(start, start + 3, ball.from);
            std::copy(start, start + 3, ball.last);
            ball.half = query.m2C;
            met = gColliders.at(x(0))->ball(how & 1 ? push : nullptr, query, ball);
        }
        out += " " + hex(met) + ";" + hexOf(place, 3) + ";" + hexOf(push, 6) + ";" + hexOf(start, 3) + "." + hexOf(end, 3) + ";" + hexOf(&query.m24, 1) + ";" + told.out + ";"
            + gWatcher.out + ";" + gOrder + ";" + hex(m ? m->stop : 0) + "," + Listener::nameOf(CollisionMgr::sAsked);
        if (m)
            m->stop = 0;
    }
    return out;
}

std::string lists() {
    const CollisionMgr& m = *CollisionMgr::sInstance;
    const auto* const map = albw::Object0070C8E0::sInstance;
    const albw::StageObject* const stage = map ? map->stage : nullptr;
    const auto nameOf = [&](const sead::ListNode* n) -> std::string {
        for (size_t i = 0; i < gColliders.size(); ++i)
            if (n == &gColliders[i]->node)
                return hex(uint32_t(i));
        if (n == &m.node114)
            return "*";
        for (uint32_t i = 0; stage && i < 64; ++i)
            if (n == &stage->rooms[i].node504)
                return "r" + hex(i);
        return "?";
    };
    std::string out;
    const auto list = [&](const std::string& name, const sead::ListImpl& l) {
        std::string ways[2];
        for (int back = 0; back < 2; ++back) {
            int k = 0;
            for (const sead::ListNode* n = back ? l.back() : l.front(); n != l.end() && k < 0x60; n = back ? n->prev : n->next, ++k)
                ways[back] += (k ? "." : "") + nameOf(n);
        }
        if (l.count || !ways[0].empty() || !ways[1].empty())
            out += (out.empty() ? "" : " ") + name + ":" + hex(uint32_t(l.count)) + "[" + ways[0] + "|" + ways[1] + "]";
    };
    for (uint32_t i = 0; i < 6; ++i)
        list("e" + hex(i), m.everywhere[i]);
    for (uint32_t c = 0; c < CollisionMgr::kCells; ++c)
        for (uint32_t i = 0; i < 6; ++i)
            list("c" + hex(c) + "." + hex(i), m.cells[c][i]);
    for (uint32_t r = 0; stage && r < 64; ++r)
        for (uint32_t i = 0; i < 6; ++i)
            list("r" + hex(r) + "." + hex(i), stage->rooms[r].m4B4[i]);
    list("n", m.mBF3C);
    return out.empty() ? "-" : out;
}

std::string smallest() {
    uint32_t v[2];
    std::memcpy(v, &CollisionFile::sSmallest, 8);
    return hex(v[0]) + "," + hex(v[1]);
}

}  // namespace

void collisionNodes(BlockImage& img) {
    for (const albw::Collider* const c : gColliders)
        img.name(&c->node, a3(c) + 0x30, sound_image::kNodes);
}

void nameColliders(BlockImage& img) {
    collisionNodes(img);
    nameTargets(img);
}

bool collisionOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "col")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    sead::Heap* const heap = courseHeap();
    answer = "-";
    BlockImage img;
    if (hitVerb(verb, w, gColliders, answer) || nearVerb(verb, w, gColliders, answer) || flatVerb(verb, w, gColliders, answer)) {
        return true;
    } else if (verb == "on") {
        return true;
    } else if (verb == "mgr" || verb == "drop") {
        if (verb == "mgr") {
            sead::ScopedCurrentHeapSetter current(heap);
            CollisionMgr::createInstance(nullptr);
        } else {
            auto* const d = CollisionMgr::sSingletonDisposer_;
            if (!w.empty())
                CollisionMgr::sSingletonDisposer_ = reinterpret_cast<sead::SingletonDisposer<CollisionMgr>*>(uintptr_t(0x55));
            d->~SingletonDisposer();
        }
        if (CollisionMgr::sInstance) {
            loader(img);
            wallMemory(img);
            shapes(img);
            corners(img);
        }
        const uint32_t tail = CollisionMgr::sLoader ? CollisionMgr::sLoader->objectAddress3ds : 0;
        answer = hex(a3(CollisionMgr::sInstance)) + "," + hex(tail) + factories();
        heaps = {heap};
    } else if (verb == "mem") {   // 0x001E8E70 alone
        sead::ScopedCurrentHeapSetter current(heap);
        WallMemory::create();
        wallMemory(img);
        answer = hex(a3(WallMemory::sInstance));
        heaps = {heap};
    } else if (verb == "shapes") {   // those named to be made again
        for (size_t i = 0; i < w.size(); ++i)
            albw::gWallShapes[x(i)].triangles = nullptr;
        albw::makeWallShapes();
        shapes(img);
    } else if (verb == "corners") {
        std::memset(albw::gWallCorners, int(x(0)), sizeof albw::gWallCorners);
        albw::numberWallCorners();
        corners(img);
    } else if (verb == "tri") {
        WallTriangle t;
        float c[3][3], n[3];
        for (size_t i = 0; i < 12; ++i)
            (i < 9 ? c[i / 3] : n)[i % 3] = real(w.at(i));
        t.make(c, n);
        const Writer at = img.at(kTriangle);
        clear(at, 0x68);
        triangle(at, t);
    } else if (verb == "small") {
        CollisionFile::sSmallest = {real(w.at(0)), real(w.at(1))};
    } else if (verb == "read") {   // the factory's object, given the bytes
        const uint32_t size = uint32_t(w.at(0) == "-" ? 0 : w[0].size() / 2);
        gBytes.reset(new uint8_t[size]);
        for (uint32_t i = 0; i < size; ++i)
            gBytes[i] = uint8_t(std::stoul(w[0].substr(2 * i, 2), nullptr, 16));
        albw::CollisionFileFactory factory(0);
        gFile = static_cast<CollisionFile*>(factory.newResource_(heap, 4));
        if (gFile) {
            gFile->setBytes(gBytes.get(), size, 0, false, heap);
            fileImage(img, *gFile, kFileEnd - ((size + 3) & ~3u));
            for (uint32_t i = 0; i < 4; ++i)
                answer += "," + hex(gFile->offsets[i]);
        }
        answer += "," + smallest();
        heaps = {heap};
    } else if (verb == "load") {
        sead::ScopedCurrentHeapSetter current(heap);
        gFile = CollisionFile::load(sead::SafeString(w.at(0).c_str()));
        answer = hex(a3(gFile)) + "," + smallest();
        if (gFile) {
            if (gLoaded.insert(gFile).second)   // one there was stays as it was
                fileImage(img, *gFile, 1);
            for (uint32_t i = 0; i < 4; ++i)
                answer += "," + hex(gFile->offsets[i]);
        }
        heaps = {heap, albw::ResourceRoot::sInstance->currentHeap};
    } else if (verb == "letgo") {   // the file's first words after it
        gFile->letGo();
        for (uint32_t i = 0; i < 4; ++i) {
            uint32_t v;
            std::memcpy(&v, gFile->file + 4 * i, 4);
            answer += "," + hex(v);
        }
    } else if (verb == "end") {
        gFile->destroy();
        gFile = nullptr;
        heaps = {heap};
    } else if (verb == "gone") {
        if (w.at(0) == "resources")
            sead::ResourceMgr::sInstance = nullptr;
        else if (w[0] == "root")
            albw::ResourceRoot::sInstance = nullptr;
        else if (w[0] == "mgr")
            CollisionMgr::sInstance = nullptr;
        else if (w[0] == "map")
            albw::Object0070C8E0::sInstance = nullptr;
        else if (w[0] == "stage")
            albw::Object0070C8E0::sInstance->stage = nullptr;
        else
            std::abort();
    } else if (verb == "still" || verb == "moved" || verb == "bare") {
        sead::ScopedCurrentHeapSetter current(heap);
        auto* const c = albw::game_new<albw::Collider>();
        gColliders.push_back(c);
        if (verb == "still")
            c->makeStill(sead::SafeString(w.at(0).c_str()));
        else if (verb == "moved")
            c->makeMoved(sead::SafeString(w.at(0).c_str()));
        collider(img, *c);
        answer = hex(a3(c)) + "," + hex(a3(c->fileShape));
        if (c->fileShape) {
            fileShape(img, *c->fileShape, false);
            answer += ";" + leads(*c);
        }
        heaps = {heap};
    } else if (verb == "ball") {
        sead::ScopedCurrentHeapSetter current(heap);
        albw::Collider& c = *gColliders.at(x(0));
        c.shape = albw::makeShape(albw::Shape::Ball);
        for (size_t i = 0; i < 3; ++i)
            c.shape->position[i] = real(w.at(1 + i));
        shapesWhole(img, c);
        answer = hex(a3(c.shape));
        heaps = {heap};
    } else if (verb == "link") {
        albw::Object0070C8E0::sInstance->stage->room = int16_t(uint16_t(x(0)));
    } else if (verb == "rooms" || verb == "near") {
        (verb == "rooms" ? CollisionMgr::startRooms : CollisionMgr::addRooms)(CollisionMgr::sInstance, *albw::Object0070C8E0::sInstance->stage);
        answer = lists();
    } else if (verb == "room") {
        gColliders.at(x(0))->room = int16_t(uint16_t(x(1)));
    } else if (verb == "first" || verb == "last" || verb == "cell" || verb == "out") {
        albw::Collider& c = *gColliders.at(x(0));
        if (verb == "out")
            albw::player::gameHost().call4A8304(CollisionMgr::sInstance, &c);
        else
            (verb == "first" ? CollisionMgr::addToRoomFirst : verb == "last" ? CollisionMgr::addToRoom : CollisionMgr::add)(CollisionMgr::sInstance, c, x(1));
        shapesWhole(img, c);
        answer = hex(c.layer) + ";" + lists();
    } else if (verb == "fissures") {
        albw::gFissures = uint8_t(x(0));
    } else if (verb == "push") {
        albw::Collider& c = *gColliders.at(x(0));
        answer = ballOf(c, x(1), w, 2);
        shapesWhole(img, c);
    } else if (verb == "gather") {
        albw::Collider& c = *gColliders.at(x(0));
        Balls balls(x(1), w, 3);
        c.fileShape->face = nullptr;
        clearFlags();
        const bool met = albw::gatherFaces(*c.fileShape, balls.queries.data(), int32_t(x(2)));
        answer = hex(met) + "," + askedAfter(*c.fileShape);
        shapesWhole(img, c);
    } else if (verb == "fit") {
        albw::Collider& c = *gColliders.at(x(0));
        Balls balls(x(1), w, 7);
        albw::BallShape ball;
        for (size_t i = 0; i < 3; ++i)
            ball.position[i] = real(w.at(2 + i));
        ball.half = real(w.at(5));
        if (c.fileShape)
            c.fileShape->face = nullptr;
        clearFlags();
        albw::gatherFromCollider(c, balls.queries.data(), int32_t(x(6)), ball);
        if (c.fileShape) {
            answer = askedAfter(*c.fileShape);
            shapesWhole(img, c);
        }
    } else if (verb == "around" || verb == "inroom") {
        Balls balls(x(0), w, verb == "around" ? 3 : 9);
        clearFlags();
        if (verb == "around") {
            albw::gatherAround(CollisionMgr::sInstance, balls.queries.at(0), x(2), x(1));
        } else if (x(0) & 0x10) {
            albw::gatherAroundInRoom(CollisionMgr::sInstance, balls.queries.at(0), x(2), int16_t(uint16_t(x(3))), x(1));
        } else {
            albw::BallShape ball;
            for (size_t i = 0; i < 3; ++i)
                ball.position[i] = real(w.at(5 + i));
            ball.half = real(w.at(8));
            albw::gatherInRoom(CollisionMgr::sInstance, balls.queries.data(), int32_t(x(4)), x(2), int16_t(uint16_t(x(3))), ball, x(1));
        }
        answer.clear();
        for (const albw::Collider* const c : gColliders)
            if (c->fileShape)
                answer += (answer.empty() ? "" : ",") + nearEnd(*c->fileShape);
        const albw::FileQuestion& q = albw::FileQuestion::sNow;
        answer += ";" + Listener::nameOf(CollisionMgr::sAsked) + ";" + hex(q.met) + hex(q.answered) + hex(q.gathering) + hex(q.enough);
    } else if (verb == "about") {
        float place[3];
        for (size_t i = 0; i < 3; ++i)
            place[i] = real(w.at(2 + i));
        CollisionMgr& m = *CollisionMgr::sInstance;
        albw::NearSquares out;
        out.count = int32_t(x(1));
        albw::gatherSquares(m, place, out, x(0));
        answer = hex(uint32_t(out.count));
        for (int32_t i = int32_t(x(1)); i < out.count; ++i)
            answer += "." + hex(uint32_t(out.lists[i] - m.cells[0]));
    } else if (verb == "bounds") {
        albw::Shape& s = *gColliders.at(x(0))->fileShape;
        for (size_t i = 0; i < 3; ++i) {
            s.boxMin[i] = real(w.at(1 + i));
            s.boxMax[i] = real(w.at(4 + i));
        }
    } else if (verb == "whole") {
        shapesWhole(img, *gColliders.at(x(0)));
    } else if (verb == "was") {
        for (size_t i = 0; i < 3; ++i)
            gColliders.at(x(0))->fileShape->from[i] = real(w.at(1 + i));
    } else if (verb == "ask") {
        albw::Collider& c = *gColliders.at(x(1));
        answer = ask(*c.fileShape, w.at(0), x(2), w, 3);
        if ((x(2) & 4) == 0) {
            forget(*c.fileShape, 0);
            shapesWhole(img, c);
        }
    } else if (verb == "plain") {
        sead::ScopedCurrentHeapSetter current(heap);
        albw::Collider& c = *gColliders.at(x(0));
        if (!c.shape || c.shape->type != int16_t(x(1)))
            c.shape = albw::makeShape(int32_t(x(1)));
        albw::Shape& s = *c.shape;
        s.flags = uint16_t(x(2));
        s.m2C = x(3);
        for (size_t i = 0; i < 3; ++i) {
            s.boxMin[i] = real(w.at(5 + i));
            s.boxMax[i] = real(w.at(8 + i));
            s.position[i] = real(w.at(11 + i));
        }
        const std::vector<float*> numbers = numbersOf(s);
        for (size_t i = 0; i < numbers.size() && 14 + i < w.size(); ++i)
            *numbers[i] = real(w[14 + i]);
        if (x(4) == 0)
            s.updateBox();
        answer = hexOf(s.boxMin, 3) + "." + hexOf(s.boxMax, 3);
        heaps = {heap};
    } else if (verb == "bare+") {
        gColliders.at(x(0))->shape = nullptr;
    } else if (verb == "as") {
        albw::Collider& c = *gColliders.at(x(0));
        c.actor = x(1);
        c.on = uint8_t(x(2));
        c.m24 = uint16_t(x(3));
        c.watcher = x(4) ? &gWatcher : nullptr;
    } else if (verb == "meet") {
        albw::Collider& c = *gColliders.at(x(0));
        answer = metOf(&c, x(1), 0, 7, w, 2);
        shapesWhole(img, c);
    } else if (verb == "world") {
        answer = metOf(nullptr, x(0), x(1), x(2), w, 3);
    } else if (verb == "faces") {
        gFaces.clear();
        gFacesAsked = 0;
        for (size_t i = 0; i < w.size(); i += 4)
            gFaces.push_back({x(i), {real(w.at(i + 1)), real(w.at(i + 2)), real(w.at(i + 3))}});
        albw::gBallParts.faces = facesAnswer;
    } else if (verb == "strike" || verb == "roll") {
        answer = rolled(w, verb == "roll");
    } else if (verb == "pair") {
        const albw::Shape& s = *gColliders.at(x(0))->shape;
        for (size_t g = 2; g < w.size(); g += 8) {
            float v[8];
            for (size_t i = 0; i < 8; ++i)
                v[i] = real(w.at(g + i));
            albw::LineAnswer a;
            albw::LineAnswer* const given = x(1) ? &a : nullptr;
            const bool met = s.type == albw::Shape::Ball ? albw::lineMeetsBall(static_cast<const albw::BallShape&>(s), v, v + 3, v[6], given)
                : s.type == albw::Shape::Capsule ? albw::lineMeetsCapsule(static_cast<const albw::CapsuleShape&>(s), v, v + 3, v[6], given)
                                                 : albw::lineMeetsTurnedBox(static_cast<const albw::BoxShape&>(s), v, v + 3, v[6], v[7], given);
            answer += " " + hex(met) + "," + hexOf(a.normal, 3) + "," + hexOf(a.place, 3) + "," + hexOf(&a.m1C, 1);
        }
    } else if (verb == "apart" || verb == "lines") {
        const size_t each = verb == "apart" ? 9 : 12;
        for (size_t g = 1; g < w.size(); g += each) {
            float v[12], out[5] = {-5.0f, -5.0f, -5.0f, -5.0f, -5.0f};
            for (size_t i = 0; i < each; ++i)
                v[i] = real(w.at(g + i));
            out[0] = verb == "apart" ? albw::distanceToLine(v, v + 3, v + 6, x(0) & 1 ? out + 1 : nullptr, x(0) & 2 ? out + 2 : nullptr)
                                     : albw::distanceOfLines(v, v + 3, v + 6, v + 9, x(0) & 1 ? out + 1 : nullptr, x(0) & 2 ? out + 2 : nullptr);
            answer += " " + hexOf(out, 5);
        }
    } else if (verb == "touch") {
        albw::Shape& a = *gColliders.at(x(0))->shape;
        albw::Shape& b = *gColliders.at(x(1))->shape;
        for (size_t g = 3; g < w.size(); g += 12) {
            for (size_t i = 0; i < 3; ++i) {
                a.position[i] = real(w.at(g + i));
                a.from[i] = real(w.at(g + 3 + i));
                b.position[i] = real(w.at(g + 6 + i));
                b.from[i] = real(w.at(g + 9 + i));
            }
            albw::LineAnswer given;
            const bool met = albw::shapesTouch(a, b, x(2) ? &given : nullptr);
            answer += " " + hex(met) + "," + hexOf(given.normal, 3) + "," + hexOf(given.place, 3) + "," + hexOf(&given.m1C, 1);
        }
    } else if (verb == "flat") {
        float v[4];
        for (size_t i = 0; i < 4; ++i)
            v[i] = real(w.at(i));
        const albw::PlaneShape plane(v, v[3]);
        answer.clear();
        const float* const threes[5] = {plane.position, plane.from, plane.last, plane.boxMin, plane.boxMax};
        for (const float* const three : threes)
            answer += hexOf(three, 3) + ",";
        answer += hexOf(plane.normal, 3) + "," + hexOf(&plane.distance, 1) + "," + hex(plane.flags) + "," + hex(plane.m2C) + "," + hex(plane.updated) + "," + hex(plane.m4C) + ","
            + hex(plane.m50) + "," + hex(uint16_t(plane.type));
    } else if (verb == "counts") {
        albw::CountsAll all;
        albw::LineListener& listener = all;
        answer = hex(listener.met(albw::LineAnswer{}));
    } else if (verb == "round") {
        albw::LineAnswer a;
        for (size_t i = 0; i < 3; ++i) {
            a.normal[i] = real(w.at(i));
            a.place[i] = real(w.at(3 + i));
        }
        a.m1C = real(w.at(6));
        albw::turnAnswer(a);
        answer = hexOf(a.normal, 3) + "," + hexOf(a.place, 3) + "," + hexOf(&a.m1C, 1);
    } else if (verb == "squares") {
        for (size_t g = 2; g < w.size(); g += 6) {
            float v[6];
            for (size_t i = 0; i < 6; ++i)
                v[i] = real(w.at(g + i));
            static CollisionMgr::CellLists out;
            CollisionMgr& m = *CollisionMgr::sInstance;
            out.count = int32_t(x(1));
            CollisionMgr::gatherCells(&m, v, v + 3, out, x(0));
            answer += " " + hex(uint32_t(out.count));
            for (int32_t i = int32_t(x(1)); i < out.count; ++i)
                answer += "." + hex(uint32_t(out.lists[i] - m.cells[0]));
        }
    } else if (verb == "line") {
        albw::Collider& c = *gColliders.at(x(0));
        answer = lineOf(c, x(1), w, 2);
        shapesWhole(img, c);
    } else if (verb == "between") {
        float v[6], box[6];
        for (size_t i = 0; i < 6; ++i)
            v[i] = real(w.at(i));
        albw::boxBetween(box, v, v + 3);
        answer = hexOf(box, 6);
    } else if (verb == "through") {
        for (size_t g = 1; g < w.size(); g += 12) {
            float v[12], along[2] = {-5.0f, -5.0f};
            for (size_t i = 0; i < 12; ++i)
                v[i] = real(w.at(g + i));
            const bool met = albw::lineMeetsBox(v, v + 3, v + 6, x(0) & 1 ? along : nullptr, x(0) & 2 ? along + 1 : nullptr);
            answer += " " + hex(met) + "," + hexOf(along, 2);
        }
    } else if (verb == "face") {
        albw::FileShape& s = *gColliders.at(x(0))->fileShape;
        s.face = s.bytes + s.file->offsets[CollisionFile::Faces] + 16 * x(1);
        const albw::FileFace f(s);
        answer = hex(f.number) + "," + hexOf(f.corner, 3) + "," + hexOf(&f.depth, 1);
    } else if (verb == "forget") {
        forget(*gColliders.at(x(0))->fileShape, 0);
        shapesWhole(img, *gColliders[x(0)]);
    } else if (verb == "gathered") {
        albw::FileShape& s = *gColliders.at(x(0))->fileShape;
        forget(s, 0xEE);
        for (uint32_t i = 0; i < x(1); ++i)
            s.nearFaces[i] = uint16_t(x(2) + i);
        s.nearEnd = w.size() > 3 ? nullptr : s.nearFaces + x(1);
    } else if (verb == "kept") {
        albw::FileShape& s = *gColliders.at(x(0))->fileShape;
        forget(s, 0xEE);
        for (size_t i = 0; i < 3; ++i)
            s.nearPlace[i] = real(w.at(1 + i));
        s.nearRadius = real(w.at(4));
        s.nearSeveral = uint8_t(x(5));
        for (size_t i = 6; i < w.size(); ++i)
            *s.nearEnd++ = uint16_t(x(i));
    } else if (gColliders.size() > (w.empty() ? 0 : x(0)) && !w.empty()) {   // what is done to one of them
        albw::Collider& c = *gColliders[x(0)];
        float v[9] = {};
        const bool numbers = verb == "place" || verb == "at" || verb == "stretch" || verb == "turn" || verb == "turnbox";
        for (size_t i = 1; numbers && i < w.size(); ++i)
            v[i - 1] = real(w[i]);
        if (verb == "file")
            c.fileShape->setFile(w.at(1) == "r" ? gFile : nullptr);
        else if (verb == "part")
            c.setPart(uint16_t(x(1)));
        else if (verb == "whose") {
            c.fileShape->kind = uint16_t(x(1));
            c.fileShape->number = x(2);
        } else if (verb == "normals")
            for (size_t i = 0; i < 9; ++i)
                c.transform->normals[i] = real(w.at(1 + i));
        else if (verb == "flags")
            c.transform->flags = uint8_t(x(1));
        else if (verb == "box")
            c.fileShape->updateBox();
        else if (verb == "update")
            c.update();
        else if (verb == "place")
            c.setPlace(v);
        else if (verb == "at")
            c.transform->setPlace(v);
        else if (verb == "stretch")
            c.transform->setStretch(v);
        else if (verb == "turn")
            c.transform->setTurn(v);
        else if (verb == "turnbox")
            c.transform->turnBox(v, v + 3);
        else
            std::abort();
        shapesWhole(img, c);
        if (verb == "turnbox")
            for (uint32_t i = 0; i < 6; ++i)
                img.at(kGiven).f32(4 * i, v[i]);
        answer = leads(c);
    } else {
        std::abort();
    }
    std::ostringstream out;
    img.print(out);
    blocks = out.str();
    return true;
}

}  // namespace objtest
