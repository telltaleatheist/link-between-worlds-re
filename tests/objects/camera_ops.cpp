// Our side of camera_read.py's operations, run from startup_cli.cpp.
#include "camera_ops.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <sstream>

#include "block_image.h"
#include "course_ops.h"
#include "game/common/camera_area.h"
#include "game/common/object_00709df8.h"
#include "game/common/stage_file.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/sead/resource_mgr.h"
#include "sound_image.h"
#include "stage_ops.h"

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
    const albw::StageObject* const s = stageMap().stage;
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
        floats(w, 0x1C, ring->m1C, 3);
        w.u8(0x28, ring->m28);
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
        w.f32(0x20, path->m20);
        w.f32(0x24, path->m24);
        floats(w, 0x28, path->m28, 3);
        w.f32(0x34, path->m34);
        segments(img, w.sub(0x38), path->roots);
        for (int32_t i = 0; i < path->segments.ptrNum; ++i)
            segment(img, *path->segments.at(i));
    }
}

std::string areas() {
    const CameraAreas& m = *CameraAreas::sInstance;
    BlockImage img;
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

}  // namespace

bool cameraOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    static const char* const kOps[] = {"cmgr",  "cagain", "cletgo", "cfile",  "cplace", "careas", "carea",  "crail",  "cmake", "cset",
                                       "cempty", "cis",    "cslots", "cuses", "cnext",  "cfloor", "cseen",  "cvisit", "cfresh", "cnodes"};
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
        const_cast<sead::NamedResource*>(m.file)->data = gFile.data();
        return true;
    }
    if (op == "cplace") {
        gPlace = albw::Object00709DF8();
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
    // 'cvisit v n'
    stageMap().visitFloor(int32_t(x(0)), x(1));
    answer = hex(uint32_t(ring.most)) + "," + hex(uint32_t(ring.first)) + "," + hex(uint32_t(ring.count));
    for (int i = 0; i < 8; ++i)
        answer += "," + hex(uint32_t(gSeen[i]));
    return true;
}

}  // namespace objtest
