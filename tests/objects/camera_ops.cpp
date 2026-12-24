// Our side of camera_read.py's operations, run from startup_cli.cpp.
#include "camera_ops.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <functional>
#include <iterator>
#include <sstream>

#include "block_image.h"
#include "course_ops.h"
#include "game/common/camera_area.h"
#include "game/common/object_00709df8.h"
#include "game/common/stage_file.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/engine/camera_math.h"
#include "game/sead/resource_mgr.h"
#include "sound_image.h"
#include "stage_ops.h"
#include "renew.h"

namespace objtest {

namespace {

using albw::CameraArea;
using albw::CameraAreas;
using albw::CameraBox;
using albw::CameraPath;
using albw::CameraRing;
using albw::CameraSegment;
using Writer = BlockImage::Writer;

constexpr uint32_t kSlots = 0x24, kSlotPtrs = 0x124, kRooms = 0x183C;

std::vector<uint8_t> gFile;
albw::Object00709DF8 gPlace;
albw::MapRow gRows[2];
std::string gName;
int32_t gSeen[64];
constexpr uint32_t kFlagPlaces = 8;
albw::PlaceFlags gFlags[8][kFlagPlaces];
albw::PlaceFlagList gLists[8];
albw::PlaceFlagList* gListPtrs[8];
uint32_t gFlagLists;
std::vector<CameraAreas*> gMade;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}

uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }

albw::StageRoom& room(uint32_t i) { return stageMap().stage->rooms[i]; }

uint32_t roomAddress(const albw::StageRoom* r) {
    if (!r)
        return 0;
    const albw::Object0070C8E0& map = *albw::Object0070C8E0::sInstance;
    const albw::StageObject* s = map.stage;   // or a room of the older stage's
    if (map.lastStage && !(s && std::less_equal<>()(&s->rooms[0], r) && std::less<>()(r, &s->rooms[0] + s->kRooms)))
        s = map.lastStage;
    return a3(s) + kRooms + albw::StageRoom::k3dsSize * uint32_t(r - s->rooms);
}

void clear(const Writer& w, uint32_t size) {
    const std::vector<uint8_t> zeros(size);
    w.bytes(0, zeros.data(), size);
}

void floats(const Writer& w, uint32_t off, const float* v, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i)
        w.f32(off + 4 * i, v[i]);
}

void segments(BlockImage& img, const Writer& w, const sead::PtrArray<CameraSegment>& a) {
    w.u32(0, uint32_t(a.ptrNum));
    w.u32(4, uint32_t(a.ptrNumMax));
    w.u32(8, a3(a.ptrs));
    if (!a.ptrs)
        return;
    const Writer to = img.block(a.ptrs);
    clear(to, 4 * uint32_t(a.ptrNumMax));
    for (int32_t i = 0; i < a.ptrNum; ++i)
        to.u32(4 * uint32_t(i), a3(a.at(i)));
}

uint32_t nodeAddress(const sead::TreeNode* n) { return a3(static_cast<const CameraSegment*>(n)); }

void segment(BlockImage& img, const CameraSegment& s) {
    const Writer w = img.block(&s);
    w.u32(0, nodeAddress(s.parent));
    w.u32(4, nodeAddress(s.child));
    w.u32(8, nodeAddress(s.next));
    w.u32(0xC, nodeAddress(s.prev));
    w.u32(0x10, a3(s.data));
    w.u32(0x14, a3(s.from));
    w.u32(0x18, a3(s.to));
    floats(w, 0x1C, s.fromXz, 2);
    floats(w, 0x24, s.toXz, 2);
    floats(w, 0x2C, s.direction, 3);
    floats(w, 0x38, s.normal, 3);
    w.f32(0x44, s.length);
    w.f32(0x48, s.inverseLength);
}

void area(BlockImage& img, const CameraArea& a) {
    const Writer w = img.block(&a);
    w.u32(4, uint32_t(a.kind));
    w.u32(8, uint32_t(a.unique));
    w.u32(0xC, roomAddress(a.room));
    if (const auto* box = dynamic_cast<const CameraBox*>(&a)) {
        w.u32(0, 0x006E5F14);
        floats(w, 0x10, box->min, 3);
        floats(w, 0x1C, box->max, 3);
    } else if (const auto* ring = dynamic_cast<const CameraRing*>(&a)) {
        clear(w.sub(0x28), 4);
        w.u32(0, 0x006E820C);
        w.u32(0x10, uint32_t(ring->edgeCount));
        w.u32(0x14, uint32_t(ring->edgeMost));
        w.u32(0x18, a3(ring->edges));
        floats(w, 0x1C, ring->last, 3);
        w.u8(0x28, ring->fresh);
        w.u8(0x29, ring->turned);
        if (!ring->edges)
            return;
        const Writer to = img.block(ring->edges);
        for (int32_t i = 0; i < ring->edgeMost; ++i) {
            const CameraRing::Edge& e = ring->edges[i];
            const Writer at = to.sub(e.k3dsSize * uint32_t(i));
            at.u32(0, a3(e.point));
            floats(at, 4, e.normal, 3);
            at.f32(0x10, e.distance);
            floats(at, 0x14, e.direction, 3);
            at.f32(0x20, e.length);
        }
    } else if (const auto* path = dynamic_cast<const CameraPath*>(&a)) {
        w.u32(0, 0x006E5F34);
        segments(img, w.sub(0x10), path->segments);
        w.u32(0x1C, a3(path->current));
        w.f32(0x20, path->along);
        w.f32(0x24, path->m24);
        floats(w, 0x28, path->held, 3);
        w.f32(0x34, path->m34);
        segments(img, w.sub(0x38), path->roots);
        for (int32_t i = 0; i < path->segments.ptrNum; ++i)
            segment(img, *path->segments.at(i));
    }
}

void image(BlockImage& img) {
    const CameraAreas& m = *CameraAreas::sInstance;
    const Writer w = img.block(&m);
    clear(w, m.k3dsSize);
    sound_image::disposer(w, 0x006EF828, m.singletonDisposer);
    const uint32_t slots = w.address() + kSlots;
    auto slotAddress = [&](const void* p) {
        const int i = p ? m.slots.slotOf(p) : -1;
        return i < 0 ? 0 : slots + 4 * uint32_t(i);
    };
    w.u32(0x10, uint32_t(m.slots.ptrNum));
    w.u32(0x14, uint32_t(m.slots.ptrNumMax));
    w.u32(0x18, w.address() + kSlotPtrs);
    w.u32(0x1C, slotAddress(m.slots.freeHead));
    w.u32(0x20, m.slots.work == m.slots.slot(0) ? slots : 0);
    for (int i = 0; i < m.kMost; ++i) {   // a free slot holds the next one's address
        const void* next;
        std::memcpy(&next, m.slots.slot(i), sizeof next);
        w.u32(kSlots + 4 * uint32_t(i), slotAddress(next));
        w.u32(kSlotPtrs + 4 * uint32_t(i), slotAddress(m.slots.ptrs[i]));
    }
    for (int32_t i = 0; i < m.slots.ptrNum; ++i) {
        const CameraAreas::Slot* const s = m.slots.at(i);
        w.u32(slotAddress(s) - w.address(), a3(s->area));
        if (s->area)
            area(img, *s->area);
    }
    w.u32(0x224, a3(m.file));
}

std::string areas() {
    BlockImage img;
    image(img);
    std::ostringstream out;
    img.print(out);
    return out.str();
}

std::string told(uint32_t first, uint32_t end) {
    std::string out;
    for (uint32_t i = first; i < end; ++i)
        out += (i == first ? "" : ";") + hex(i) + "," + hex(a3(room(i).cameraArea)) + "," + hex(room(i).m3FF);
    return out;
}

// What a camera held in the room Link is in did: the answer, the push and what the room's area remembers.
std::string heldLine(bool answer, const float push[3]) {
    std::string out = answer ? "1" : "0";
    const auto add = [&](const float* v, int n) {
        for (int i = 0; i < n; ++i)
            out += "," + hex(albw_f32_bits(v[i]));
    };
    add(push, 3);
    const albw::StageObject* const s = stageMap().stage;
    const CameraArea* const a = s && s->room >= 0 ? s->rooms[s->room].cameraArea : nullptr;
    if (const auto* r = dynamic_cast<const CameraRing*>(a)) {
        add(r->last, 3);
        out += "," + hex(r->fresh);
    } else if (const auto* p = dynamic_cast<const CameraPath*>(a)) {
        out += "," + hex(a3(p->current));
        add(&p->along, 1);
        add(&p->m24, 1);
        add(p->held, 3);
        add(&p->m34, 1);
    }
    return out;
}

// 'cwalk': the places a camera goes to, drawn near the room's own walls (camera_read.py's _walk, number for number).
std::string walk(uint32_t i, uint32_t seed, uint32_t steps) {
    std::vector<std::array<double, 3>> anchors;
    const albw::StageRoom& r = room(i);
    if (const auto* b = dynamic_cast<const CameraBox*>(r.cameraArea)) {
        for (const float* corner : {b->min, b->max})
            anchors.push_back({double(r.middle[0]) + corner[0], double(r.middle[1]) + corner[1], double(r.middle[2]) + corner[2]});
    } else if (const auto* g = dynamic_cast<const CameraRing*>(r.cameraArea)) {
        for (int32_t k = 0; k < g->edgeCount; ++k) {
            const float* const p = g->edges[k].point->position;
            anchors.push_back({p[0], p[1], p[2]});
        }
    } else if (const auto* t = dynamic_cast<const CameraPath*>(r.cameraArea)) {
        for (int32_t k = 0; k < t->segments.ptrNum; ++k)
            for (const albw::RailPoint* p : {t->segments.at(k)->from, t->segments.at(k)->to})
                anchors.push_back({p->position[0], p->position[1], p->position[2]});
    }
    const auto draw = [&](uint32_t n) {
        seed = seed * 1103515245u + 12345u;
        return (seed >> 16) % n;
    };
    const auto place = [&](float out[3]) {
        static const double kAlong[] = {0.0, 0.25, 0.5, 1.0}, kOff[] = {0.0, 0.0, 0.05, -0.05, 0.5, -0.5, 3.0, -3.0, 40.0, -40.0};
        const uint32_t a = draw(uint32_t(anchors.size()));
        const uint32_t b = draw(2) ? (a + 1) % uint32_t(anchors.size()) : draw(uint32_t(anchors.size()));
        const double t = kAlong[draw(4)];
        for (int k = 0; k < 3; ++k)
            out[k] = float(anchors[a][k] + (anchors[b][k] - anchors[a][k]) * t + kOff[draw(10)]);
    };
    std::string out;
    float from[3];
    place(from);
    for (uint32_t n = 0; n < steps; ++n) {
        float to[3], followed[3], push[3] = {}, limit[3] = {};
        place(to);
        place(followed);
        const bool one = stageMap().holdCamera(push, to, followed);
        out += (n ? ";" : "") + heldLine(one, push);
        const bool two = stageMap().holdCameraMove(limit, to, followed, from);
        out += "/" + heldLine(two, limit);
        std::memcpy(from, to, sizeof from);
    }
    return out;
}

}  // namespace

void cameraAreasImage(BlockImage& img) { image(img); }

bool cameraOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    static const char* const kOps[] = {"cmgr",  "cagain", "cletgo", "cfile",  "cplace", "careas", "carea",  "crail",  "cmake", "cset",
                                       "cempty", "cis",    "cslots", "cuses", "cnext",  "cfloor", "cseen",  "cvisit", "cfresh", "cnodes", "cflags",
                                       "cnow",   "chold",  "cmove",  "cback", "cray",   "cbare",  "cturn",  "cwalk",
                                       "cwander", "cstage", "tmid",   "cnormal"};
    if (std::none_of(std::begin(kOps), std::end(kOps), [&](const char* o) { return op == o; }))
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    answer = "-";
    const size_t before = heaps.size();
    if (courseHeap())
        heaps.push_back(courseHeap());
    if (op == "cmgr" || op == "cagain") {
        if (op == "cmgr") {
            CameraAreas::sInstance = nullptr;
            CameraAreas::sSingletonDisposer_ = nullptr;
        }
        sead::ScopedCurrentHeapSetter current(courseHeap());
        CameraAreas* const got = CameraAreas::createInstance(courseHeap());
        if (got) {
            gMade.push_back(got);
            blocks = areas();
        }
        answer = hex(a3(got)) + "," + hex(a3(CameraAreas::sInstance)) + "," +
                 hex(CameraAreas::sSingletonDisposer_ ? CameraAreas::sSingletonDisposer_->objectAddress3ds : 0);
        return true;
    }
    if (op == "cletgo") {
        auto* const last = CameraAreas::sSingletonDisposer_;
        auto* const d = w.empty() ? last : &gMade.at(gMade.size() - 2)->singletonDisposer;
        d->~SingletonDisposer();
        answer = hex(a3(CameraAreas::sInstance)) + "," + (CameraAreas::sSingletonDisposer_ ? "1" : "0");
        return true;
    }
    if (op == "careas" || op == "carea" || op == "crail") {
        const uint32_t first = op == "careas" ? 0 : x(0);
        const uint32_t end = op == "careas" ? uint32_t(stageMap().stage->roomCount) : first + 1;
        {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            CameraAreas& m = *CameraAreas::sInstance;
            for (uint32_t i = first; i < end; ++i)
                room(i).setCameraArea(op == "crail" ? m.makeRailArea(room(i), stageRails()) : m.makeArea(room(i), stageRails()));
        }
        blocks = areas();
        answer = told(first, end);
        return true;
    }
    if (op == "cmake") {
        {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            const albw::StageRoom& r = room(x(1));
            CameraArea* made;
            if (w.at(0) == "ring")
                made = new (sead::allocFromCurrentHeap(CameraRing::k3dsSize, sizeof(CameraRing))) CameraRing(r, stageRails());
            else
                made = new (sead::allocFromCurrentHeap(CameraPath::k3dsSize, sizeof(CameraPath))) CameraPath(r, stageRails());
            CameraAreas::sInstance->slots.at(0)->area = made;
        }
        blocks = areas();
        return true;
    }
    heaps.resize(before);   // the rest makes nothing
    if (op == "cfile") {
        CameraAreas& m = *CameraAreas::sInstance;
        if (w.at(0) == "none") {
            m.file = nullptr;
            return true;
        }
        gFile.clear();
        for (size_t i = 0; i + 1 < w[0].size(); i += 2)
            gFile.push_back(uint8_t(std::stoul(w[0].substr(i, 2), nullptr, 16)));
        gFile.resize(gFile.size() + 0x40);
        auto* const file = const_cast<sead::NamedResource*>(m.file);
        file->data = gFile.data();
        file->dataSize = uint32_t(gFile.size());
        return true;
    }
    if (op == "cplace") {
        objtest::renew(gPlace);
        gFlagLists = 0;
        stageMap().placeFlags.ptrNum = 0;
        albw::Object00709DF8::sInstance = w.at(0) == "none" ? nullptr : &gPlace;
        albw::Object0070C8E0::sInstance = w[0] == "nomap" ? nullptr : &stageMap();
        if (w[0] == "none" || w[0] == "nomap")
            return true;
        gPlace.room.kind = int8_t(x(0));
        gPlace.room.number = int32_t(x(1));
        for (albw::MapKind& k : stageMap().kinds) {
            k.m00 = 0;
            k.count = 0;
            k.rows = nullptr;
        }
        if (w.at(2) != "-") {
            const uint32_t kind = uint32_t(int32_t(gPlace.room.kind));
            albw::MapKind& k = stageMap().kinds[kind < 0x40 ? kind : 2];
            gName = w[2];
            gRows[0].name = sead::SafeString("First");
            gRows[1].name = sead::SafeString(gName.c_str());
            k.m00 = 2;
            k.count = 2;
            k.rows = gRows;
        }
        return true;
    }
    if (op == "cset") {
        const CameraAreas& m = *CameraAreas::sInstance;
        room(x(0)).setCameraArea(w.at(1) == "none" ? nullptr : m.slots.at(int32_t(x(1)))->area);
        blocks = areas();
        answer = told(x(0), x(0) + 1);
        return true;
    }
    if (op == "cempty") {
        CameraAreas::sInstance->clear();
        blocks = areas();
        return true;
    }
    if (op == "cis") {
        const CameraAreas& m = *CameraAreas::sInstance;
        answer.clear();
        for (int32_t i = 0; i < m.slots.ptrNum; ++i) {
            uint32_t is = 0;
            for (uint32_t c = 0; c < 5; ++c)
                is |= (m.slots.at(i)->area->isClass(static_cast<CameraArea::Class>(c)) ? 1u : 0u) << c;
            answer += hex(is);
        }
        return true;
    }
    if (op == "cslots") {
        CameraAreas::sInstance->slots.freeHead = nullptr;
        return true;
    }
    if (op == "cuses") {
        room(x(0)).railCount = int32_t(x(1));
        for (size_t i = 2; i < w.size(); ++i)
            room(x(0)).rails[i - 2].rail = int32_t(x(i));
        return true;
    }
    if (op == "cfresh")   // ours keeps no records
        return true;
    if (op == "cnodes") {
        sead::TreeNode nodes[16];
        auto at = [&](const std::string& s, size_t i) { return &nodes[std::stoul(s.substr(i, 1), nullptr, 16)]; };
        for (const std::string& s : w) {
            if (s[0] == 'd')
                at(s, 1)->detachSubTree();
            else if (s[0] == 'c')
                at(s, 1)->pushBackChild(at(s, 2));
            else
                at(s, 1)->pushBackSibling(at(s, 2));
        }
        answer.clear();
        for (const sead::TreeNode& n : nodes)
            for (const sead::TreeNode* to : {n.parent, n.child, n.next, n.prev})
                answer += to ? hex(uint32_t(to - nodes)) : "-";
        return true;
    }
    if (op == "cnext") {
        albw::RailPoint& p = *stageRails().at(int32_t(x(0)))->points.at(int32_t(x(1)));
        p.next.ptrs[x(2)] = nullptr;
        return true;
    }
    if (op == "cfloor") {
        albw::MapKind& k = stageMap().kinds[0];
        k.floors[0] = int16_t(x(0));
        k.floors[1] = int16_t(x(1));
        stageMap().m40 = &k;
        answer = hex(uint32_t(k.floorPlace(int32_t(x(2)))));
        return true;
    }
    const auto f = [&](size_t i) { return albw_f32_from_bits(x(i)); };
    if (op == "cnow") {
        stageMap().stage->room = int16_t(x(0));
        stageMap().m7ABC = uint8_t(x(1));
        return true;
    }
    if (op == "chold" || op == "cmove") {
        const size_t each = op == "chold" ? 9 : 12;
        answer.clear();
        for (size_t at = 0; at < w.size(); at += each) {
            float v[12];
            for (size_t k = 0; k < each; ++k)
                v[k] = f(at + k);
            const bool got = each == 9 ? stageMap().holdCamera(v, v + 3, v + 6) : stageMap().holdCameraMove(v, v + 3, v + 6, v + 9);
            answer += (at ? ";" : "") + heldLine(got, v);
        }
        return true;
    }
    if (op == "cback") {
        room(x(0)).forgetCamera();
        const float none[3] = {};
        answer = heldLine(false, none);
        return true;
    }
    if (op == "cray") {
        float v[11];
        for (size_t k = 0; k < 11; ++k)
            v[k] = f(k);
        albw::PlaneHit hit = {};
        answer = albw::ray_meets_plane(v, v + 4, v + 7, v[10], w.size() > 11 ? nullptr : &hit) ? "1" : "0";
        for (float e : {hit.normal[0], hit.normal[1], hit.normal[2], hit.point[0], hit.point[1], hit.point[2], hit.m1C})
            answer += "," + hex(albw_f32_bits(e));
        return true;
    }
    if (op == "cbare") {
        room(x(0)).cameraArea->room = nullptr;
        return true;
    }
    if (op == "cturn") {
        dynamic_cast<CameraRing&>(*room(x(0)).cameraArea).turned = uint8_t(x(1));
        return true;
    }
    if (op == "cwander") {
        answer.clear();
        for (int32_t i = 0; i < stageMap().stage->roomCount; ++i) {
            stageMap().stage->room = int16_t(i);
            stageMap().m7ABC = 1;
            const bool box = dynamic_cast<const CameraBox*>(room(uint32_t(i)).cameraArea);
            answer += "|" + walk(uint32_t(i), x(0) * 64 + uint32_t(i), box ? 8 : 60);
        }
        return true;
    }
    if (op == "cstage") {
        stageMap().stage = nullptr;
        return true;
    }
    if (op == "tmid") {
        for (size_t k = 0; k < 3; ++k)
            room(x(0)).middle[k] = f(1 + k);
        return true;
    }
    if (op == "cnormal") {
        for (size_t k = 0; k < 3; ++k)
            dynamic_cast<CameraRing&>(*room(x(0)).cameraArea).edges[x(1)].normal[k] = f(2 + k);
        return true;
    }
    if (op == "cwalk") {
        answer = walk(x(0), x(1), x(2));
        return true;
    }
    albw::FloorRing& ring = stageMap().visited;
    if (op == "cseen") {
        std::memset(gSeen, 0, sizeof gSeen);
        ring.buffer = gSeen;
        ring.most = int32_t(x(0));
        ring.first = int32_t(x(1));
        ring.count = int32_t(x(2));
        for (size_t i = 3; i < w.size(); ++i)
            gSeen[i - 3] = int32_t(x(i));
        return true;
    }
    if (op == "cflags") {
        gFlagLists = uint32_t(w.size());
        for (uint32_t i = 0; i < gFlagLists; ++i) {
            for (uint32_t k = 0; k < kFlagPlaces; ++k)
                for (uint32_t j = 0; j < 3; ++j)
                    gFlags[i][k].bits[j] = 0xA0000000u + 0x100 * i + 3 * k + j;
            gLists[i].count = w[i] == "n" ? 0 : uint32_t(std::stoul(w[i].substr(w[i][0] == 'z' ? 1 : 0), nullptr, 16));
            gLists[i].flags = w[i][0] == 'z' ? nullptr : gFlags[i];
            gListPtrs[i] = w[i] == "n" ? nullptr : &gLists[i];
        }
        stageMap().placeFlags.ptrNum = int32_t(gFlagLists);
        stageMap().placeFlags.ptrNumMax = 0x10;
        stageMap().placeFlags.ptrs = reinterpret_cast<void**>(gListPtrs);
        return true;
    }
    // 'cvisit v n'
    stageMap().visitFloor(int32_t(x(0)), x(1));
    answer = hex(uint32_t(ring.most)) + "," + hex(uint32_t(ring.first)) + "," + hex(uint32_t(ring.count));
    for (int i = 0; i < 8; ++i)
        answer += "," + hex(uint32_t(gSeen[i]));
    for (uint32_t i = 0; i < gFlagLists; ++i)
        for (uint32_t k = 0; k < kFlagPlaces; ++k)
            for (uint32_t j = 0; j < 3; ++j)
                answer += "," + hex(gFlags[i][k].bits[j]);
    return true;
}

}  // namespace objtest
