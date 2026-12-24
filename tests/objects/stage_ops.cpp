// Our side of stage_read.py's operations, run from startup_cli.cpp.
#include "stage_ops.h"

#include <cstdio>
#include <functional>
#include <cstring>
#include <map>
#include <new>
#include <sstream>

#include "block_image.h"
#include "course_ops.h"
#include "game/actor/actor_profile.h"
#include "game/common/actors.h"
#include "game/common/byaml_iter.h"
#include "game/common/entry_actor.h"
#include "game/common/game_tables.h"
#include "game/common/stage_file.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/graphics/render_mgr.h"
#include "game/message/msg_mgr.h"
#include "game/sdk/rom_fs.h"
#include "made_player.h"
#include "sound_image.h"
#include "renew.h"

namespace objtest {

namespace {

constexpr uint32_t kList = 0x202F0000;   // stage_read.py's LIST
constexpr uint32_t kActors = 0x20308000, kQueue = 0x20310000;   // its ACTORS and QUEUE
constexpr uint8_t kUnwritten = 0xAA;
using Writer = BlockImage::Writer;

std::vector<uint8_t> gFile;
bool gHasFile = false;
albw::StageRails gRails;
albw::Object0070C8E0 gObject;
albw::Object0070B728 gSave;
albw::Object00706E20 gActors;
std::vector<albw::Placement> gQueue;
std::vector<albw::StageState> gStates;
albw::MapRow gRow;
albw::Object007142C8 gLink;
albw::Object007142C8::Part12C gLinkPart;
albw::Object0070FB60 gPlayer;
MadeMachine gPlayerPart;
char gLoaded;   // what stands for a model file already loaded

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}

template <class T>
void addBytes(std::string& out, const T& v) {
    uint8_t b[sizeof(T)];
    std::memcpy(b, &v, sizeof(T));
    for (uint8_t c : b) {
        char h[4];
        std::snprintf(h, sizeof h, "%02x", unsigned(c));
        out += h;
    }
}

uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }

// The file of the player's at `path`, through the test's file system, its calls taken off the log again.
std::vector<uint8_t> readRom(const std::string& path, std::vector<std::string>& calls) {
    const size_t logged = calls.size();
    std::u16string wide = u"rom:/";
    for (char c : path)
        wide += char16_t(c);
    std::vector<uint8_t> out;
    albw::RomFileSystem& fs = albw::romFileSystem();
    albw::FsFile file;
    if (fs.openFile(&file.handle, wide.c_str(), 1) == 0) {
        int64_t size = 0;
        int32_t done = 0;
        fs.getSize(file.handle, &size);
        out.resize(size_t(size));
        fs.read(&file, &done, out.data(), uint32_t(size));
        fs.close(file.handle);
    }
    calls.resize(logged);
    return out;
}

// A list's three words, and its pointers in the block they are in.
template <class T>
void array(BlockImage& img, const Writer& w, const sead::PtrArray<T>& a) {
    w.u32(0, uint32_t(a.ptrNum));
    w.u32(4, uint32_t(a.ptrNumMax));
    w.u32(8, a3(a.ptrs));
    if (!a.ptrs || !a.ptrNum)
        return;
    const Writer to = img.block(a.ptrs);
    for (int32_t i = 0; i < a.ptrNum; ++i)
        to.u32(4 * uint32_t(i), a3(a.at(i)));
}

void clear(const Writer& w, uint32_t size) {
    const std::vector<uint8_t> zeros(size);
    w.bytes(0, zeros.data(), size);
}

void links(BlockImage& img, const Writer& w, const albw::RailLinks& l) {
    w.u32(0, uint32_t(l.ptrNum));
    w.u32(4, uint32_t(l.ptrNumMax));
    w.u32(8, w.address() + 0xC);
    for (int32_t i = 0; i < l.kMost; ++i)
        w.u32(0xC + 4 * uint32_t(i), a3(l.buffer[i]));
    for (int32_t i = 0; i < l.ptrNum; ++i)
        if (const albw::RailLink* k = l.at(i)) {
            const Writer x = img.block(k);
            x.u32(0, uint32_t(k->rail));
            x.u32(4, uint32_t(k->point));
        }
}

void point(BlockImage& img, const albw::RailPoint& p) {
    const Writer w = img.block(&p);
    clear(w, p.k3dsSize);
    for (uint32_t i = 0; i < 3; ++i) {
        w.f32(4 * i, p.scale[i]);
        w.f32(0xC + 4 * i, p.rotation[i]);
        w.f32(0x18 + 4 * i, p.position[i]);
        w.f32(0x24 + 4 * i, p.handles[0][i]);
        w.f32(0x30 + 4 * i, p.handles[1][i]);
    }
    w.u32(0x3C, uint32_t(p.self.rail));
    w.u32(0x40, uint32_t(p.self.point));
    for (uint32_t i = 0; i < 4; ++i)
        w.u32(0x44 + 4 * i, uint32_t(p.args[i]));
    for (uint32_t i = 0; i < 2; ++i)
        w.f32(0x54 + 4 * i, p.floatArgs[i]);
    links(img, w.sub(0x5C), p.links);
    links(img, w.sub(0x78), p.back);
    array(img, w.sub(0x94), p.next);
    array(img, w.sub(0xA0), p.prev);
    w.u32(0xAC, a3(p.rail));
    w.u8(0xB0, p.first);
    w.u8(0xB1, p.last);
}

}  // namespace

void railsImage(BlockImage& img, const albw::StageRails& list) {
    for (int32_t i = 0; i < list.ptrNum; ++i) {
        const albw::Rail* r = list.at(i);
        if (!r)
            continue;
        const Writer w = img.block(r);
        clear(w, r->k3dsSize);
        w.u32(0, uint32_t(r->index));
        w.u8(4, r->ring);
        for (uint32_t k = 0; k < 4; ++k)
            w.u32(8 + 4 * k, uint32_t(r->args[k]));
        for (uint32_t k = 0; k < 2; ++k)
            w.f32(0x18 + 4 * k, r->floatArgs[k]);
        array(img, w.sub(0x20), r->points);
        for (int32_t k = 0; r->points.ptrs && k < r->points.ptrNum; ++k)
            if (r->points.at(k))
                point(img, *r->points.at(k));
    }
}

namespace {

std::string rails() {
    BlockImage img;
    array(img, img.at(kList), gRails);
    railsImage(img, gRails);
    std::ostringstream out;
    img.print(out);
    return out.str();
}

std::string numbers(const std::string& name) {
    const albw::ByamlIter root(gHasFile ? gFile.data() : nullptr, uint32_t(gFile.size()));
    albw::ByamlIter list;
    if (!root.tryGetIterByKey(&list, name.c_str()))
        return "none";
    const int32_t n = list.getSize();
    std::string out = hex(uint32_t(n)) + ";";
    for (int32_t i = 0; i < n; ++i) {
        albw::ByamlIter entry;
        list.tryGetIterByIndex(&entry, i);
        float v[9];
        albw::Placement p;
        std::memset(v, kUnwritten, sizeof v);
        std::memset(static_cast<void*>(&p), kUnwritten, sizeof p);
        const bool place = albw::readPlace(&v[0], &v[3], &v[6], entry);
        out += std::string(i ? ";" : "") + (place ? "1" : "0");
        addBytes(out, v);
        out += p.readNumbers(entry) ? ",1" : ",0";
        for (uint16_t h : {p.arg0, p.arg1, p.arg2, p.arg3})
            addBytes(out, h);
        addBytes(out, p.arg4);
        addBytes(out, p.arg5);
        addBytes(out, p.arg6);
        addBytes(out, p.arg7);
        addBytes(out, p.onBank);
        addBytes(out, p.offBank);
        addBytes(out, p.onFlag);
        addBytes(out, p.offFlag);
        addBytes(out, p.arg8);
        addBytes(out, p.arg9);
        for (uint16_t h : {p.arg10, p.arg11, p.arg12})
            addBytes(out, h);
        addBytes(out, p.arg13);
    }
    return out;
}

std::string parts(const std::string& name) {
    const albw::ByamlIter root(gHasFile ? gFile.data() : nullptr, uint32_t(gFile.size()));
    albw::ByamlIter list;
    if (!root.tryGetIterByKey(&list, name.c_str()))
        return "none";
    const int32_t n = list.getSize();
    std::string out = hex(uint32_t(n)) + ";";
    for (int32_t i = 0; i < n; ++i) {
        albw::ByamlIter entry;
        list.tryGetIterByIndex(&entry, i);
        albw::Placement p;
        std::memset(static_cast<void*>(&p), kUnwritten, sizeof p);
        out += std::string(i ? ";" : "") + (p.readLinks(entry) ? "1" : "0");
        out += p.readRails(entry) ? ",1" : ",0";
        addBytes(out, p.linkCount);
        addBytes(out, p.railCount);
        for (const albw::Placement::Link& l : p.links)
            addBytes(out, l.v);
        for (const albw::Placement::RailUse& r : p.rails) {
            addBytes(out, r.rail);
            addBytes(out, r.value);
        }
    }
    return out;
}

// --- the stage object ---

// A handler for leaving a state, which the game's rooms have none of: +0x3F8 cleared, or nothing.
struct TestRoom : albw::StageRoom {
    void clear(int32_t) { m3F8 = 0.0f; }
    void leave(int32_t) {}
    void enter() {}
};
using Room = albw::StageRoom;
using Exit = albw::StateMgr<Room>::ExitFunc;
using Enter = albw::StateMgr<Room>::Func;

const sound_image::PmfName<Enter> kHandlers[] = {
    {&Room::enterSleep, 0x0016E898},     {&Room::executeSleep, 0x0016E7A4},  {&Room::enterFadeIn, 0x0016E930},
    {&Room::executeFadeIn, 0x0016E7AC},  {&Room::enterActive, 0x0016E8F8},   {&Room::executeActive, 0x0016E7A8},
    {&Room::enterFadeOut, 0x0016E9D0},   {&Room::executeFadeOut, 0x0016E834}, {&Room::enterDestroy, 0x0016E95C},
    {&Room::executeDestroy, 0x0016E820}};
const sound_image::PmfName<Exit> kExits[] = {{nullptr, 0}};

constexpr uint32_t kEntrances = 0xE3C, kRooms = 0x183C, kTail = 0x15B3C;

void heapText(BlockImage& img, const albw::HeapSafeString& s) {
    const Writer w = img.block(&s);
    w.u32(0, 0x006F6AD8);
    w.u32(4, a3(s.buffer));
    w.u32(8, uint32_t(s.size));
    img.block(s.buffer).bytes(0, s.buffer, uint32_t(s.size));
}

// A profile is told by its actor's number and one.
void placement(const Writer& w, const albw::Placement& p) {
    clear(w, 0x2C4);
    w.u32(0, p.profile ? p.profile->id + 1 : 0);
    w.u32(0x2BC, a3(p.name));
    for (uint32_t i = 0; i < 3; ++i) {
        w.f32(4 + 4 * i, p.position[i]);
        w.f32(0x10 + 4 * i, p.scale[i]);
        w.u32(0x1C + 4 * i, p.angles[i]);
    }
    w.u16(0x28, p.arg0);
    w.u16(0x2A, p.arg1);
    w.u16(0x2C, p.arg2);
    w.u16(0x2E, p.arg3);
    w.u8(0x30, p.arg4);
    w.u8(0x31, p.arg5);
    w.u16(0x32, p.arg6);
    w.u16(0x34, p.arg7);
    w.u8(0x36, p.onBank);
    w.u8(0x37, p.offBank);
    w.u16(0x38, p.onFlag);
    w.u16(0x3A, p.offFlag);
    w.u8(0x3C, p.arg8);
    w.u8(0x3D, p.arg9);
    w.u16(0x3E, p.arg10);
    w.u16(0x40, p.arg11);
    w.u16(0x42, p.arg12);
    w.f32(0x44, p.arg13);
    w.u32(0x48, p.type);
    w.u32(0x4C, p.m4C);
    w.u16(0x50, uint16_t(p.room));
    w.u16(0x52, uint16_t(p.m52));
    w.u16(0x54, uint16_t(p.unique));
    w.u16(0x56, uint16_t(p.serial));
    w.u8(0x58, p.linkCount);
    w.u8(0x59, p.railCount);
    for (uint32_t i = 0; i < albw::Placement::kMostLinks; ++i)
        for (uint32_t k = 0; k < 3; ++k)
            w.u16(0x5A + 6 * i + 2 * k, uint16_t(p.links[i].v[k]));
    for (uint32_t i = 0; i < albw::Placement::kMostRails; ++i) {
        w.u32(0x29C + 8 * i, uint32_t(p.rails[i].rail));
        w.u32(0x2A0 + 8 * i, uint32_t(p.rails[i].value));
    }
    w.u32(0x2C0, p.m2C0);
}

void roomList(const Writer& w, const albw::StageRoomList& l) {
    w.u32(0, uint32_t(l.ptrNum));
    w.u32(4, uint32_t(l.ptrNumMax));
    w.u32(8, w.address() + 0xC);
    for (uint32_t i = 0; i < albw::StageRoomList::kMost; ++i)
        w.ptr(0xC + 4 * i, l.buffer[i]);
}

void room(BlockImage& img, const Writer& w, const Room& r) {
    clear(w, Room::k3dsSize);
    img.name(&r, w.address());
    w.u32(0, 0x006C8914);
    for (uint32_t i = 0; i < 3; ++i) {
        w.f32(4 + 4 * i, r.boxMin[i]);
        w.f32(0x10 + 4 * i, r.boxMax[i]);
        w.f32(0x3C4 + 4 * i, r.middle[i]);
    }
    placement(w.sub(0x1C), r.entry);
    if (r.state.names)
        clear(img.at(a3(r.state.names)), 8 + albw::StateMgrBase::kName3dsSize * uint32_t(r.state.stateCount));
    sound_image::stateMgr(img, w.sub(0x2E0), r.state, kHandlers, kExits);
    roomList(w.sub(0x304), r.namedBy);
    roomList(w.sub(0x320), r.neighbors);
    for (uint32_t i = 0; i < Room::kMostEntrances; ++i)
        w.u16(0x33C + 2 * i, uint16_t(r.entrances[i]));
    w.u32(0x3BC, uint32_t(r.entranceCount));
    w.u32(0x3C0, uint32_t(r.number));
    w.u32(0x3D0, a3(r.cameraArea));
    for (uint32_t i = 0; i < albw::Placement::kMostRails; ++i) {
        w.u32(0x3D4 + 8 * i, uint32_t(r.rails[i].rail));
        w.u32(0x3D8 + 8 * i, uint32_t(r.rails[i].value));
    }
    w.u32(0x3F4, uint32_t(r.railCount));
    w.f32(0x3F8, r.m3F8);
    w.u8(0x3FC, uint8_t(r.m3FC));
    w.u8(0x3FD, uint8_t(r.layer));
    w.u8(0x3FE, r.m3FE);
    w.u8(0x3FF, r.m3FF);
    for (uint32_t i = 0; i < 15; ++i)
        sound_image::listImpl(img, w, 0x400 + 0xC * i, r.m400[i]);
    for (uint32_t i = 0; i < 6; ++i)
        sound_image::listImpl(img, w, 0x4B4 + 0xC * i, r.m4B4[i]);
    w.u32(0x4FC, uint32_t(r.number2));
    w.u8(0x500, r.m500);
    sound_image::listNode(img, w, 0x504, r.node504);
}

}  // namespace

void queueImage(BlockImage& img) {
    const Writer a = img.at(kActors + 0x28);
    a.u32(0, gActors.queue ? kQueue : 0);
    a.u32(4, uint32_t(gActors.queueRoom));
    a.u32(8, uint32_t(gActors.queueFirst));
    a.u32(0xC, uint32_t(gActors.queueCount));
    for (size_t i = 0; i < gQueue.size(); ++i)
        recordImage(img, uint32_t(kQueue + 0x2C4 * i), gQueue[i]);
}

void nameRooms(BlockImage& img) {
    const albw::Object0070C8E0* const map = albw::Object0070C8E0::sInstance;
    for (const albw::StageObject* s : {map ? map->stage : nullptr, map ? map->lastStage : nullptr})
        for (uint32_t i = 0; s && i < uint32_t(s->kRooms); ++i)
            img.name(&s->rooms[i].node504, a3(s) + kRooms + Room::k3dsSize * i + 0x504, sound_image::kNodes);
}

void recordImage(BlockImage& img, uint32_t at, const albw::Placement& p) {
    placement(img.at(at), p);
    if (p.name)
        heapText(img, *p.name);
}

namespace {

std::string stage(const albw::StageObject& s, bool withActors = false, const std::function<void(BlockImage&)>& more = nullptr) {
    BlockImage img;
    const Writer w = img.block(&s);
    clear(w, s.k3dsSize);
    sound_image::disposer(w, 0x006D79E4, s);
    w.u32(0x10, uint32_t(s.kept.ptrNum));
    w.u32(0x14, uint32_t(s.kept.ptrNumMax));
    w.u32(0x18, w.address() + 0x1C);
    for (uint32_t i = 0; i < uint32_t(s.kMostKept); ++i)
        if (const auto* p = static_cast<const albw::Placement*>(s.keptBuffer[i])) {
            w.u32(0x1C + 4 * i, a3(p));
            placement(img.block(p), *p);
            if (p->name)
                heapText(img, *p->name);
        }
    if (withActors)
        queueImage(img);
    if (more)
        more(img);
    w.u32(0x61C, uint32_t(s.spare.ptrNum));
    w.u32(0x620, uint32_t(s.spare.ptrNumMax));
    w.u32(0x624, s.spare.ptrs ? a3(s.spare.work) + 0x2C4 * uint32_t(s.spare.ptrNumMax) : 0);
    w.u32(0x628, a3(s.spare.freeHead));
    w.u32(0x62C, a3(s.spare.work));
    w.u32(0x630, uint32_t(s.blocks.ptrNum));
    w.u32(0x634, uint32_t(s.blocks.ptrNumMax));
    w.u32(0x638, w.address() + 0x63C);
    for (uint32_t i = 0; i < uint32_t(s.kMostBlocks); ++i) {
        const auto* b = static_cast<const albw::StageBlock*>(s.blockBuffer[i]);
        w.u32(0x63C + 4 * i, a3(b));
        if (!b)
            continue;
        const Writer to = img.block(b);
        clear(to, b->k3dsSize);
        to.u32(0, uint32_t(b->unique));
        for (uint32_t k = 0; k < 3; ++k) {
            to.f32(4 + 4 * k, b->position[k]);
            to.f32(0x10 + 4 * k, b->scale[k]);
            to.u32(0x1C + 4 * k, b->angles[k]);
        }
        to.u16(0x28, b->arg0);
        to.u16(0x2A, b->arg1);
        to.u16(0x2C, b->arg2);
        to.u16(0x2E, b->arg3);
        to.u8(0x30, b->arg4);
        to.u8(0x31, b->arg5);
        to.u16(0x32, b->arg6);
        to.u16(0x34, b->arg7);
    }
    for (uint32_t i = 0; i < uint32_t(s.kEntrances); ++i) {
        const albw::StageEntrance& e = s.entrances[i];
        const Writer to = w.sub(kEntrances + e.k3dsSize * i);
        for (uint32_t k = 0; k < 3; ++k) {
            to.f32(4 * k, e.position[k]);
            to.f32(0xC + 4 * k, e.position2[k]);
        }
        to.u32(0x18, e.angle);
        to.u16(0x1C, e.arg1);
        to.u16(0x1E, uint16_t(e.room));
        to.u16(0x20, uint16_t(e.unique));
        to.u16(0x22, uint16_t(e.link));
        to.u32(0x24, a3(e.name));
        if (e.name)
            heapText(img, *e.name);
    }
    for (uint32_t i = 0; i < uint32_t(s.kRooms); ++i)
        room(img, w.sub(kRooms + Room::k3dsSize * i), s.rooms[i]);
    const Writer t = w.sub(kTail);
    t.u32(0, uint32_t(s.roomCount));
    t.u16(4, uint16_t(s.room));
    t.u16(6, uint16_t(s.lastRoom));
    t.u32(8, uint32_t(s.greatestSerial));
    t.u32(0xC, uint32_t(s.greatestUnique));
    array(img, t.sub(0x10), s.rails);
    t.u32(0x1C, 0x006F48C0);
    t.u32(0x20, s.watcher.object == &s ? w.address() : 0);
    t.u32(0x24, s.watcher.method == &albw::StageObject::slot08 ? 8 : 0);   // the slot, and the bit that says it is one
    t.u32(0x28, 1);
    for (uint32_t i = 0; i < 3; ++i)
        t.f32(0x2C + 4 * i, s.highest[i]);
    std::ostringstream out;
    img.print(out);
    return out.str();
}

// Each .bch resource of the heap and those under it, with the file its last textures were looked for in.
void findResources(const sead::Heap& heap, std::map<uint32_t, uint32_t>& out) {
    for (const sead::ListNode* n = heap.disposers.front(); n != heap.disposers.end(); n = n->next)
        if (const auto* r = dynamic_cast<const albw::display::BchResource*>(static_cast<const sead::TListNode<sead::IDisposer>*>(n)->data))
            out[a3(r)] = a3(r->fallback);
    for (const sead::ListNode* n = heap.children.front(); n != heap.children.end(); n = n->next)
        findResources(*static_cast<const sead::TListNode<sead::Heap>*>(n)->data, out);
}

// 'tobjs''s answer after its own: the bytes it sets, and the model files the profiles have.
std::string told() {
    std::string out = "," + hex(gObject.m7ABE) + "," + hex(gLink.m340) + "," + hex(gLinkPart.m10) + hex(gLinkPart.m11) +
                      hex(gLinkPart.m12) + "," + hex(gPlayerPart->m7C);
    for (uint32_t id = 0; id < albw::kActorIds; ++id) {
        const albw::ActorProfile& p = *albw::actorProfile(id);
        for (uint32_t k = 0; k < albw::gameTables().actorModelCounts[id]; ++k)
            if (p.models[k] && static_cast<void*>(p.models[k]) != &gLoaded)
                out += ";" + hex(id) + "." + hex(k) + "=" + hex(a3(p.models[k]));
    }
    out += "|" + hex(a3(albw::display::gModelFallback));
    std::map<uint32_t, uint32_t> resources;
    for (int32_t i = 0; i < sead::HeapMgr::sRootHeaps.count; ++i)
        findResources(*sead::HeapMgr::sRootHeaps.items[i], resources);
    for (const auto& [at, fallback] : resources)
        out += ";" + hex(at) + ">" + hex(fallback);
    return out;
}

// 'tstate': the room's machine to a state, with other handlers for the while.
void changeState(Room& r, int8_t to, const std::string& leaving, const std::string& entering, const std::string& names) {
    albw::StateMgr<Room>& m = r.state;
    Exit& exit = m.exit[m.current];
    Enter& enter = m.enter[to];
    const Enter own = enter;
    r.m3F8 = 1.0f;
    if (leaving != "-" && leaving != "n")
        exit = static_cast<Exit>(leaving == "0" ? &TestRoom::leave : &TestRoom::clear);
    if (entering != "-")
        enter = entering == "n" ? nullptr : entering == "0" ? static_cast<Enter>(&TestRoom::enter) : &Room::enterSleep;
    if (names != "5") {
        m.nameNum = std::stoi(names);
        static albw::StateTimeline log;
        m.timeline = &log;
    }
    m.changeState(to);
    exit = nullptr;
    enter = own;
}

}  // namespace

void placementImage(const BlockImage::Writer& w, const albw::Placement& p) { placement(w, p); }
const uint8_t* stageFile() { return gHasFile ? gFile.data() : nullptr; }
uint32_t stageFileSize() { return uint32_t(gFile.size()); }
std::string stageImage(const albw::StageObject& s, const std::function<void(BlockImage&)>& more) { return stage(s, false, more); }
albw::StageRails& stageRails() { return gRails; }
albw::Object0070C8E0& stageMap() { return gObject; }
albw::Object00706E20& stageActors() { return gActors; }
std::vector<albw::Placement>& stageQueue() { return gQueue; }

albw::Placement clearedRecord() {
    albw::Placement p;
    std::memset(p.scale, 0, sizeof p.scale);
    p.room = p.m52 = p.unique = p.serial = 0;
    return p;
}

bool stageOp(const std::string& text, std::vector<std::string>& calls, std::string& answer, std::string& blocks,
             std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    if (op != "tfile" && op != "tnew" && op != "trails" && op != "tjoin" && op != "tself" && op != "tlink" &&
        op != "tcount" && op != "tdrop" && op != "tnums" && op != "tparts" && op != "tstage" && op != "tsystem" &&
        op != "tmeet" && op != "tstate" && op != "ttext" && op != "tworld" && op != "tactors" && op != "tlinks" &&
        op != "tprof" && op != "tmodel" && op != "tobjs" && op != "tagain" && op != "tids" && op != "tloadarg" &&
        op != "tqueue" && op != "tcommon")
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    answer = "-";
    if (op == "tfile") {
        gHasFile = w.at(0) != "none";
        gFile.clear();
        if (w[0].compare(0, 6, "World/") == 0)
            gFile = readRom(w[0], calls);
        else if (gHasFile)
            for (size_t i = 0; i + 1 < w[0].size(); i += 2)
                gFile.push_back(uint8_t(std::stoul(w[0].substr(i, 2), nullptr, 16)));
        answer = hex(uint32_t(gFile.size()));
        gFile.resize(gFile.size() + 0x40);   // zeros past a file cut short, as on the original's side
        return true;
    }
    if (op == "tnums") {
        answer = numbers(w.at(0));
        return true;
    }
    if (op == "tparts") {
        answer = parts(w.at(0));
        return true;
    }
    if (op == "tnew") {
        gRails = albw::StageRails();
        return true;
    }
    if (op == "tstage") {
        albw::Object0070C8E0::sInstance = x(0) ? &gObject : nullptr;
        gObject.stage = nullptr;
        if (x(0) != 2)
            return true;
        sead::ScopedCurrentHeapSetter current(courseHeap());
        if (void* block = sead::allocFromCurrentHeap(albw::StageObject::k3dsSize, sizeof(albw::StageObject)))
            gObject.stage = new (block) albw::StageObject(sead::Heap::address3ds(block));
        answer = hex(a3(gObject.stage));
        blocks = stage(*gObject.stage);
        heaps.push_back(courseHeap());
        return true;
    }
    if (op == "tsystem") {   // 0x0027AE98 as far as its "Objs"
        const uint32_t bits[3] = {x(0), x(1), x(2)};
        float origin[3];
        std::memcpy(origin, bits, sizeof origin);
        {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            const albw::ByamlIter root(gHasFile ? gFile.data() : nullptr, uint32_t(gFile.size()));
            albw::ByamlIter list;
            root.tryGetIterByKey(&list, "System");
            const int32_t n = list.getSize();
            for (int32_t i = 0; i < n; ++i) {
                albw::ByamlIter entry;
                list.tryGetIterByIndex(&entry, i);
                int32_t id = 0;
                if (entry.tryGetIntByKey(&id, "ID"))
                    albw::StageObject::readSystem(uint16_t(id), entry, origin);
            }
            if (gObject.stage)
                gObject.stage->joinRooms();
        }
        blocks = stage(*gObject.stage);
        heaps.push_back(courseHeap());
        return true;
    }
    if (op == "tworld") {
        auto words = [&](size_t i, uint32_t* to, size_t n) {
            for (size_t k = 0; k < n; ++k)
                to[k] = uint32_t(std::stoul(w.at(i).substr(8 * k, 8), nullptr, 16));
        };
        objtest::renew(gSave);
        if (w.at(0) != "none")
            words(0, gSave.flags, 32);
        albw::Object0070B728::sInstance = w[0] == "none" ? nullptr : &gSave;
        words(1, gObject.m76A4, 2);
        albw::MapKind& kind = gObject.kinds[0];
        words(2, kind.bits11C, 20);
        gRow = albw::MapRow();
        words(3, &gRow.m1C, 1);
        kind.count = 1;
        kind.rows = kind.m10 = &gRow;
        gObject.m40 = &kind;
        gObject.stageNumber = x(4);
        gObject.stateCount = x(5);
        gStates.clear();
        if (w.at(6) != "none") {
            gStates.resize(w[6].size() / 8 / albw::StageState::kWords);
            for (size_t r = 0; r < gStates.size(); ++r)
                for (size_t k = 0; k < albw::StageState::kWords; ++k)
                    gStates[r].bits[k] = uint32_t(std::stoul(w[6].substr(8 * (r * albw::StageState::kWords + k), 8), nullptr, 16));
        }
        gObject.states = gStates.empty() ? nullptr : gStates.data();
        gObject.m7ABE = 0;
        gObject.bch7728 = nullptr;
        return true;
    }
    if (op == "tcommon") {
        auto model = [&](size_t i) {
            return w.at(i) == "none" ? nullptr : dynamic_cast<albw::display::BchResource*>(albw::actorProfile(x(i))->models[0]);
        };
        gObject.bch7728 = model(0);
        albw::display::gModelFallback = model(1);
        return true;
    }
    if (op == "tactors") {
        gActors.~Object00706E20();
        new (&gActors) albw::Object00706E20();
        gQueue.clear();
        albw::Object00706E20::sInstance = w.at(0) == "none" ? nullptr : &gActors;
        if (w[0] == "none")
            return true;
        gActors.queueRoom = int32_t(x(1));
        gActors.queueFirst = int32_t(x(2));
        gActors.queueCount = int32_t(x(3));
        if (w[0] != "0") {
            gQueue.assign(x(1), clearedRecord());
            gActors.queue = gQueue.empty() ? nullptr : gQueue.data();
        }
        return true;
    }
    if (op == "tlinks") {
        ::new (&gLink) albw::Object007142C8;
        gLinkPart = albw::Object007142C8::Part12C();
        renew(gPlayer);
        gPlayerPart.renew();
        albw::Object007142C8::sInstance = x(0) & 1 ? &gLink : nullptr;
        gLink.m12C = x(0) & 2 ? &gLinkPart : nullptr;
        albw::Object0070FB60::sInstance = x(0) & 4 ? &gPlayer : nullptr;
        gPlayer.m14 = x(0) & 8 ? &gPlayerPart.get() : nullptr;
        return true;
    }
    if (op == "tprof") {
        albw::ActorProfile& p = *albw::actorProfile(x(0));
        p.m20 = uint8_t(x(1));
        p.m21 = uint8_t(x(2));
        if (w.size() > 3)
            p.id = x(3);
        return true;
    }
    if (op == "tmodel") {
        auto* const loaded = reinterpret_cast<sead::LoadedResource*>(&gLoaded);
        if (w.at(0) == "all") {
            for (uint32_t id = 0; id < albw::kActorIds; ++id)
                for (sead::LoadedResource*& m : albw::actorProfile(id)->models)
                    m = loaded;
        } else {
            albw::actorProfile(x(0))->models[x(1)] = x(2) ? loaded : nullptr;
        }
        return true;
    }
    if (op == "tobjs") {
        const uint32_t bits[3] = {x(0), x(1), x(2)};
        float origin[3];
        std::memcpy(origin, bits, sizeof origin);
        {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            answer = hex(albw::StageObject::readLists(gHasFile ? gFile.data() : nullptr, uint32_t(gFile.size()), origin) ? 1 : 0);
        }
        answer += told();
        blocks = stage(*gObject.stage, true);
        heaps.push_back(courseHeap());
        return true;
    }
    if (op == "tagain") {
        std::string out;
        auto ask = [&](const albw::Placement& p) {
            out += hex((p.taken(gObject) ? 1 : 0) | (p.leftOut(gObject) ? 2 : 0) | (p.waitsAs(1) ? 4 : 0) |
                       (p.waitsAs(2) ? 8 : 0));
        };
        for (int32_t i = 0; i < gObject.stage->kept.ptrNum; ++i)
            ask(*gObject.stage->kept.at(i));
        out += ".";
        for (const albw::Placement& p : gQueue)
            if (p.profile)
                ask(p);
        answer = out;
        return true;
    }
    if (op == "tids") {
        std::string out;
        for (uint32_t id = 0; id < albw::kActorIds; ++id)
            out += hex((albw::actorMadeAtOnce(id) ? 1 : 0) | (albw::actorIsMapVR(id) ? 2 : 0));
        answer = out;
        return true;
    }
    if (op == "tloadarg") {
        const albw::display::RenderMgr::LoadArg a = albw::display::RenderMgr::loadArg(sead::SafeString(w.at(0).c_str()));
        char b[256];
        std::snprintf(b, sizeof b, "%s|%x|%x|%x|%x|%x|%x|%x|%x|%x|%s|%x%x%x%x%x|%s|%x|%x|%x", a.arg.path.cstr(), a3(a.arg.heap),
                      a3(a.arg.heap2), unsigned(a.arg.alignment), unsigned(a.arg.loadAlignment), a.arg.loadBuffer != nullptr,
                      unsigned(a.arg.loadBufferSize), a.arg.factory != nullptr, a.arg.device != nullptr, unsigned(a.arg.divSize),
                      a.arg.archiveName.cstr(), a.arg.b34, a.arg.b35, a.arg.b36, a.arg.b37, a.arg.b38, a.name.cstr(), a3(a.heap),
                      a.device != nullptr, a.m4C);
        answer = b;
        return true;
    }
    if (op == "tqueue") {   // 0x004C43E0 on the kept record n, or on a cleared one
        static const albw::Placement cleared;
        sead::ScopedCurrentHeapSetter current(courseHeap());
        albw::Object00706E20::queueRecord(albw::Object00706E20::sInstance, w.at(0) == "none" ? cleared : *gObject.stage->kept.at(int32_t(x(0))));
        answer = told();
        blocks = stage(*gObject.stage, true);
        heaps.push_back(courseHeap());
        return true;
    }
    if (op == "tmeet") {
        gObject.stage->joinRooms();
        blocks = stage(*gObject.stage);
        return true;
    }
    if (op == "tstate") {
        changeState(gObject.stage->rooms[x(0)], int8_t(x(1)), w.at(2), w.at(3), w.at(4));
        blocks = stage(*gObject.stage);
        return true;
    }
    if (op == "ttext") {
        const uint32_t n = x(0);
        char* text;
        void* block;
        {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            text = static_cast<char*>(sead::allocFromCurrentHeap(n + 1, n + 1));
            block = sead::allocFromCurrentHeap(albw::HeapSafeString::k3dsSize, sizeof(albw::HeapSafeString));
        }
        std::memset(text, 'a', n);
        text[n] = '\0';
        const bool given = w.at(1) == "1";
        sead::ScopedCurrentHeapSetter current(given ? nullptr : courseHeap());
        const albw::HeapSafeString* const s = albw::makeHeapText(block, given ? courseHeap() : nullptr, sead::SafeString(text));
        BlockImage img;
        heapText(img, *s);
        std::ostringstream out;
        img.print(out);
        blocks = out.str();
        answer = hex(a3(s));
        heaps.push_back(courseHeap());
        return true;
    }
    if (op == "tself") {
        gRails.at(int32_t(x(0)))->points.at(int32_t(x(1)))->self = {int32_t(x(2)), int32_t(x(3))};
        return true;
    }
    if (op == "tlink") {
        albw::RailPoint& p = *gRails.at(int32_t(x(1)))->points.at(int32_t(x(2)));
        *(w[0] == "l" ? p.links : p.back).at(int32_t(x(3))) = {int32_t(x(4)), int32_t(x(5))};
        return true;
    }
    if (op == "tcount") {
        gRails.at(int32_t(x(0)))->points.ptrNum = int32_t(x(1));
        return true;
    }
    if (op == "tdrop") {
        for (int i = 0; i < 2; ++i)
            gRails.at(int32_t(x(0)))->points.freeBuffer();
    } else {
        sead::ScopedCurrentHeapSetter current(courseHeap());
        if (op == "trails") {
            const uint32_t bits[3] = {x(0), x(1), x(2)};
            float origin[3];
            std::memcpy(origin, bits, sizeof origin);
            answer = hex(gRails.readFile(gHasFile ? gFile.data() : nullptr, uint32_t(gFile.size()), origin) ? 1 : 0);
        } else {
            gRails.join();
        }
    }
    blocks = rails();
    if (courseHeap())
        heaps.push_back(courseHeap());
    return true;
}

}  // namespace objtest
