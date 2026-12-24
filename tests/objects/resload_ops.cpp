// Our side of startup_resload.py's operations (the resource root's load and the factory loader), run from
// startup_cli.cpp. The test's factory, resources and devices stand in for what is not ported, as the original's
// side's hooked stubs do.
#include "resload_ops.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <new>
#include <sstream>
#include <vector>

#include "anim_ops.h"
#include "bch_image.h"
#include "block_image.h"
#include "cull_ops.h"
#include "pose_ops.h"
#include "instance_image.h"
#include "prim_image.h"
#include "told_ops.h"
#include "game/app/resource_root.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_mgr.h"
#include "game/sead/file_device.h"
#include "game/sead/heap.h"
#include "game/common/actors.h"
#include "game/common/object_0070bb18.h"
#include "game/common/not_ported.h"
#include "game/common/world_objects.h"
#include "game/sead/resource_mgr.h"
#include "game/sdk/ctr_host.h"
#include "game/sdk/h3d_model.h"
#include "game/sdk/rom_fs.h"
#include "platform/fs/rom_host.h"

namespace objtest {

namespace {

using albw::ResourceRoot;

std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}

std::vector<std::string> gLog;   // what the stand-ins were asked, in order

class TestResource : public sead::NamedResource {};
class OtherResource : public sead::LoadedResource {};

std::unique_ptr<sead::LoadedResource> gRes[8];
sead::LoadedResource* gResult = nullptr;

class TestDevice : public sead::FileDevice {
public:
    TestDevice() : FileDevice(sead::SafeString(""), 0) {}
    uint32_t doIsExistFile_(int8_t* isExist, const sead::SafeString& path) override;
    uint8_t* doLoad_(LoadArg& arg) override;
    // The original's test device has nothing in these slots: no operation reaches them.
    bool isAvailable_() override { albw::notPorted(0); }
    sead::FileDevice* doOpen_(sead::FileHandle*, const sead::SafeString&, int32_t) override { albw::notPorted(0); }
    bool doClose_(sead::FileHandle*) override { albw::notPorted(0); }
    bool doRead_(uint32_t*, sead::FileHandle*, uint8_t*, uint32_t) override { albw::notPorted(0); }
    bool doGetFileSize_(uint32_t*, sead::FileHandle*) override { albw::notPorted(0); }
    char mode = 'a';
};

int32_t gSlowRead = 0;     // slowRead
int64_t gSlowNs = 0;
int32_t gStopAtRead = 0;   // 'nstream' (neighbor_ops.h): the read that finds the root's reading stopped as it starts (0: none)

// The dump's RomFS, each call logged and the queued answers given first (startup_romfs.py).
std::string unitsText(const char16_t* path) {
    std::string out;
    for (int i = 0; path[i] && i < 0x200; ++i) {
        const char16_t u = path[i];
        if (u < 0x80) {
            out += char(u);
        } else {
            char b[8];
            std::snprintf(b, sizeof b, "\\u%04x", unsigned(u));
            out += b;
        }
    }
    return out;
}

class LoggedRom final : public albw::RomFileSystem {
public:
    albw_fs::RomHost host;
    std::vector<std::string>* calls = nullptr;
    std::map<char, std::vector<uint64_t>> queue;

    bool take(char tag, uint64_t* v) {
        auto it = queue.find(tag);
        if (it == queue.end() || it->second.empty())
            return false;
        *v = it->second.front();
        it->second.erase(it->second.begin());
        return true;
    }
    uint32_t openDirectory(uint32_t* handle, const char16_t* path) override {
        uint64_t q;
        const uint32_t got = take('d', &q) ? uint32_t(q) : host.openDirectory(handle, path);
        calls->push_back("Rd:" + unitsText(path) + "=" + hex(got));
        return got;
    }
    void closeDirectory(uint32_t handle) override {
        calls->push_back(std::string("Rc:") + (handle ? "1" : "0"));
        host.closeDirectory(handle);
    }
    uint32_t openFile(uint32_t* handle, const char16_t* path, uint32_t mode) override {
        uint64_t q;
        const bool queued = take('o', &q);
        const uint32_t got = queued ? uint32_t(q) : host.openFile(handle, path, mode);
        if (!queued && !albw::fs_result::failed(got) && take('b', &q))
            *handle |= uint32_t(q);
        calls->push_back("Ro:" + unitsText(path) + "," + hex(mode) + "=" + hex(got));
        return got;
    }
    uint32_t read(albw::FsFile* file, int32_t* done, void* data, uint32_t size) override {
        if (gStopAtRead > 0 && --gStopAtRead == 0)
            ResourceRoot::sInstance->stopReading = 1;
        const int64_t position = file->position;
        uint64_t q, cap;
        const bool failing = take('R', &q) && q != 0;
        const bool capped = take('r', &cap);
        uint32_t got;
        int32_t count = 0;
        if (failing) {
            got = uint32_t(q);
        } else {
            got = host.read(file, &count, data, capped && cap < size ? uint32_t(cap) : size);
            if (!albw::fs_result::failed(got))
                *done = count;
            else
                count = 0;
        }
        calls->push_back("Rr:" + hex(size) + "@" + hex(uint64_t(position)) + "=" + hex(got) + "," + hex(uint32_t(count)));
        if (gSlowRead > 0 && --gSlowRead == 0)
            nn::os::SleepThread(gSlowNs);
        return got;
    }
    uint32_t getSize(uint32_t handle, int64_t* size) override {
        uint64_t q, forced;
        const bool failing = take('S', &q) && q != 0;
        const bool sized = take('s', &forced);
        uint32_t got;
        std::string value = "-";
        if (failing) {
            got = uint32_t(q);
        } else {
            got = host.getSize(handle, size);
            if (!albw::fs_result::failed(got)) {
                if (sized)
                    *size = int64_t(forced);
                value = hex(uint64_t(*size));
            }
        }
        calls->push_back("Rs:=" + hex(got) + "," + value);
        return got;
    }
    uint32_t flush(albw::FsFile* file) override {
        const uint32_t got = host.flush(file);
        calls->push_back("Rf:=" + hex(got));
        return got;
    }
    void close(uint32_t handle) override {
        calls->push_back("Rx:");
        host.close(handle);
    }
};

LoggedRom gRom;

TestDevice gRecordDevices[7];
TestDevice gZ;
TestDevice gMounted[4];   // startup_resload.py's MDEV
int gMountedCount = 0;
constexpr uint32_t kMountedAt = 0x20183400, kMountedSize = 0x80;   // arm_original.HEAP + 0x183400

uint8_t* gBuffer = nullptr;   // what the test's devices' read gives back
char gRead = 'n';
std::map<const void*, std::string> gMade;   // the resources the loader made, by their first sight
sead::LoadedResource* gLast = nullptr;
uint8_t* gBchFile = nullptr;   // the file the .bch operations prepare (bfile)
uint32_t gBchSize = 0;

sead::ResourceFactory* factoryOf(char kind) {
    static sead::ResourceFactory* const factories[4] = {
        new sead::NamedResourceFactory(0), new albw::display::BchResourceFactory(0),
        new albw::display::CtpkResourceFactory(0), new sead::DirectResourceFactory(0)};   // never destroyed
    return factories[std::string("nbcd").find(kind)];
}
alignas(albw::ArchiveRecord) unsigned char gRecordStore[7][sizeof(albw::ArchiveRecord)];
albw::ArchiveRecord* gRecords[7];

std::string resLabel(const void* p) {
    if (!p)
        return "0";
    for (int i = 0; i < 8; ++i)
        if (gRes[i] && (p == gRes[i].get() || p == dynamic_cast<sead::NamedResource*>(gRes[i].get())))
            return "q" + std::to_string(i);
    auto it = gMade.find(p);
    if (it == gMade.end())
        it = gMade.emplace(p, "r" + std::to_string(gMade.size())).first;
    return it->second;
}

bool isTestResource(const void* p) {
    for (int i = 0; i < 8; ++i)
        if (gRes[i] && (p == gRes[i].get() || p == dynamic_cast<sead::NamedResource*>(gRes[i].get())))
            return true;
    return false;
}

std::string bufLabel(const void* p) {
    if (!p)
        return "0";
    if (p == gBuffer)
        return "b";
    const uintptr_t raw = reinterpret_cast<uintptr_t>(p);
    if (raw < 0x10000)   // the test's own numbers given as buffers (0x55)
        return hex(uint64_t(raw));
    return hex(sead::Heap::address3ds(p));   // a block a read made: the original's address
}

std::string heapLabel(const sead::Heap* h) {
    if (!h)
        return "0";
    ResourceRoot* root = ResourceRoot::sInstance;
    for (int s = 0; s < 7; ++s)
        if (root->slots[s].heap == h)
            return "h" + std::to_string(s);
    return h == root->currentHeap ? "c" : "x";
}

std::string deviceLabel(const sead::FileDevice* d) {
    if (!d)
        return "0";
    if (d == ResourceRoot::sInstance->anyDevice)
        return "any";
    if (d == &gZ)
        return "z";
    const sead::AnyFileDevice* any = ResourceRoot::sInstance->anyDevice;
    if (any && any->devices.size() && d == any->devices.at(0))
        return "ctr";
    for (int i = 0; i < gMountedCount; ++i)
        if (d == &gMounted[i])
            return "v" + std::to_string(i);
    if (sead::FileDeviceMgr::sInstance && d == sead::FileDeviceMgr::sInstance->mainDevice)
        return "main";
    for (int r = 0; r < 7; ++r)
        if (d == &gRecordDevices[r])
            return "d" + std::to_string(r);
    return "?";
}

uint32_t TestDevice::doIsExistFile_(int8_t* isExist, const sead::SafeString& path) {
    gLog.push_back("D" + deviceLabel(this) + ":" + path.cstr());
    *isExist = mode == 'x' ? 1 : 0;
    return mode == 'f' ? 0 : 1;
}

uint8_t* TestDevice::doLoad_(LoadArg& a) {
    gLog.push_back("R" + deviceLabel(this) + ":" + a.path.cstr() + "|" + bufLabel(a.buffer) + "|" +
                   hex(a.bufferSize) + "|" + heapLabel(a.heap) + "|" + hex(uint32_t(a.alignment)) + "|" + hex(a.divSize));
    if (gRead == 'n')
        return nullptr;
    a.readSize = 0x40;
    a.roundupSize = 0x60;
    a.needUnload = gRead == 'u' ? 1 : 0;
    return gBuffer;
}

// A disposer's node as the original holds it: its heap's list head (+0x40 of the heap) or another disposer's node.
uint32_t disposerNode(const sead::ListNode* n, const sead::IDisposer& d) {
    if (!n)
        return 0;
    if (d.disposerHeap && n == &d.disposerHeap->disposers.startEnd)
        return d.disposerHeap->objectAddress3ds + 0x40;
    return static_cast<const sead::TListNode<sead::IDisposer>*>(n)->data->objectAddress3ds + 8;
}

// What a .ctpk resource's create_ (0x0023480C) wrote: its four words, its arrays (each texture's commands, 0x00103D1C
// clearing them first, and its texture units, prim_image.h's 0x003CD3DC) and each texture's command words.
void writeCtpk(BlockImage& image, const albw::display::CtpkResource& r) {
    using albw::display::CtpkCommands;
    const BlockImage::Writer w = image.block(dynamic_cast<const void*>(&r));
    if (r.commands) {
        w.u32(0xB4, uint32_t(r.commandCount));
        w.ptr(0xB8, r.commands);
    }
    if (r.textures) {
        w.u32(0xBC, uint32_t(r.textureCount));
        w.ptr(0xC0, r.textures);
    }
    if (r.commands) {
        const BlockImage::Writer a = image.block(r.commands);
        for (int32_t i = 0; i < r.commandCount; ++i) {
            const CtpkCommands& c = r.commands[i];
            const BlockImage::Writer e = a.sub(CtpkCommands::k3dsSize * uint32_t(i));
            e.u32(0, uint32_t(c.num));
            e.u32(4, uint32_t(c.max));
            e.ptr(8, c.words);
            if (c.words) {
                const BlockImage::Writer d = image.block(c.words);
                for (int32_t k = 0; k < c.num; ++k)
                    d.u32(4 * uint32_t(k), c.words[k]);
            }
        }
    }
    if (r.textures)
        for (int32_t i = 0; i < r.textureCount; ++i)
            prim_image::unitSet(image.block(r.textures).sub(0xA8 * uint32_t(i)), r.textures[i]);
}

// A resource the loader made, in the 3DS layout. `copied`: the resource root's load copied its name in.
void writeResource(BlockImage& image, const sead::LoadedResource* r, bool copied) {
    using albw::display::BchResource;
    using albw::display::CtpkResource;
    const BlockImage::Writer w = image.block(dynamic_cast<const void*>(r));
    const auto* bch = dynamic_cast<const BchResource*>(r);
    const auto* ctpk = dynamic_cast<const CtpkResource*>(r);
    const auto* named = dynamic_cast<const sead::NamedResource*>(r);
    if (ctpk) {
        static const uint8_t kZero[CtpkResource::k3dsSize] = {};
        w.bytes(0, kZero, CtpkResource::k3dsSize);   // 0x00110490
    }
    w.u32(0, bch ? 0x006D3BC8 : ctpk ? 0x006D3C04 : named ? 0x006C7C18 : 0x006F57F0);
    w.u32(4, 0);
    w.u32(8, 0);
    w.u32(0xC, w.address());
    w.u32(0x10, 0);
    w.ptr(0x14, r->data);
    w.u32(0x18, r->dataSize);
    w.u32(0x1C, r->roundupSize);
    w.u32(0x20, r->flags);
    if (!named)
        return;
    w.u32(0x24, 0x006F5B80);
    w.u32(0x28, w.address() + 0x30);
    w.u32(0x2C, 0x80);
    w.u8(0x30, uint8_t(named->name.buffer[0]));
    w.u8(0x30 + 0x7F, uint8_t(named->name.buffer[0x7F]));
    if (copied)
        w.bytes(0x30, named->name.buffer, uint32_t(std::strlen(named->name.buffer) + 1));
    w.u8(0xB0, named->slotIndex);
    w.u8(0xB1, uint8_t(named->recordIndex));
    if (ctpk)
        writeCtpk(image, *ctpk);
    if (bch) {
        const sead::IDisposer& d = *bch;
        const BlockImage::Writer x = w.sub(BchResource::kDisposerAt);
        x.u32(0, 0x006D3BF4);
        x.u32(4, d.disposerHeap ? d.disposerHeap->objectAddress3ds : 0);
        x.u32(8, disposerNode(d.listNode.prev, d));
        x.u32(0xC, disposerNode(d.listNode.next, d));
        w.ptr(0xC4, bch->h3d);
        const sead::PtrArrayImpl* arrays[2] = {&bch->models, &bch->animations};
        for (uint32_t i = 0; i < 2; ++i) {
            w.u32(0xC8 + 12 * i, uint32_t(arrays[i]->ptrNum));
            w.u32(0xCC + 12 * i, uint32_t(arrays[i]->ptrNumMax));
            w.ptr(0xD0 + 12 * i, arrays[i]->ptrs);
        }
        w.u32(0xE0, bch->fallback ? sead::Heap::address3dsOf(dynamic_cast<const void*>(bch->fallback)) : 0);
        if (bch->sectionsSet) {
            for (uint32_t i = 0; i < 8; ++i)
                w.u32(0xE4 + 4 * i, bch->sections[i].address3ds);
            w.u32(0x110, bch->dataRead.address3ds);
            w.u32(0x114, bch->dataExtRead.address3ds);
            w.u32(0x118, bch->commandsRead.address3ds);
        }
        w.u32(0x104, bch->sections[albw::display::kBchCommandsRead].address3ds);
        w.u32(0x108, bch->sections[albw::display::kBchBlockBHeap].address3ds);
        w.u32(0x10C, bch->m10C);
        w.u8(0x11C, bch->moved);
        w.u8(0x11D, bch->m11D);
        if (bch->h3d) {
            const BlockImage::Writer h = image.block(bch->h3d);
            for (uint32_t off = 0x20; off <= 0x30; off += 4)
                h.u32(off, 0);
        }
        writeBchPrepared(image, *bch, bch->data);
        listBchBlocks(image, *bch, nullptr);
        writeBchSetUp(image, *bch, bch->data);
        writeBchModels(image, *bch);
        writeBchModelObjects(image, *bch);
    }
}

// The file devices' operations (startup_resload.py's 'c' operations).
uint32_t crc32Of(const uint8_t* p, size_t n) {
    uint32_t c = 0xFFFFFFFF;
    for (size_t i = 0; i < n; ++i) {
        c ^= p[i];
        for (int k = 0; k < 8; ++k)
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}

std::string hex8(uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "%08x", v);
    return b;
}

sead::FileDevice* namedDevice(const std::string& name) {
    sead::AnyFileDevice* any = ResourceRoot::sInstance->anyDevice;
    if (name == "any")
        return any;
    if (name == "ctr")
        return any && any->devices.size() ? any->devices.at(0) : nullptr;
    if (name == "main")
        return sead::FileDeviceMgr::sInstance->mainDevice;
    return nullptr;
}

constexpr uint32_t kReadBufferSize = 0x8000;   // startup_resload.py's RBUF
alignas(sead::FileHandle) unsigned char gHandleStore[sizeof(sead::FileHandle)];
sead::FileHandle* gHandle = nullptr;
uint8_t gReadBuffer[kReadBufferSize];

bool deviceOp(const std::string& op, const std::vector<std::string>& words, std::string& answer, std::string& blocks) {
    static std::string path;
    auto x = [&](size_t i) { return i < words.size() ? uint32_t(std::stoul(words[i], nullptr, 16)) : 0u; };
    auto* ctr = static_cast<sead::CtrFileDevice*>(namedDevice("ctr"));
    if (!words.empty())
        path = words[0] == "-" ? "" : words[0];
    if (op == "cex") {
        int8_t isExist = 0x55;
        const uint32_t got = namedDevice(words[1])->tryIsExistFile(&isExist, sead::SafeString(path.c_str()));
        char b[8];
        std::snprintf(b, sizeof b, "%02x", uint8_t(isExist));
        answer = hex(got) + "|" + b;
        return true;
    }
    if (op == "cfind") {
        auto* any = static_cast<sead::AnyFileDevice*>(namedDevice("any"));
        answer = deviceLabel(any->findDevice(sead::SafeString(path.c_str())));
        return true;
    }
    if (op == "cavail") {
        answer = hex(namedDevice(words[0])->isAvailable() ? 1 : 0);
        return true;
    }
    if (op == "cperm") {
        namedDevice(words[0])->permission = uint8_t(x(1));
        return true;
    }
    if (op == "copen") {
        gHandle = new (gHandleStore) sead::FileHandle();   // a fresh one; the last is dropped as the test drops it
        sead::FileDevice* got = ctr->doOpen_(gHandle, sead::SafeString(path.c_str()), int32_t(x(1)));
        gHandle->device = got;
        gHandle->originalDevice = ctr;
        const sead::CtrFileDevice::Stream& s = sead::CtrFileDevice::stream(gHandle);
        answer = deviceLabel(got) + "|" + hex(s.mode) + "|" + (s.file.handle ? "1" : "0");
        return true;
    }
    if (op == "chd") {
        gHandle->device = namedDevice(words[0]);
        return true;
    }
    if (op == "csize") {
        uint32_t size = 0xAAAAAAAA;
        const bool got = ctr->doGetFileSize_(&size, gHandle);
        answer = hex(got ? 1 : 0) + "|" + hex(size);
        return true;
    }
    if (op == "cread" || op == "ctry") {
        const uint32_t n = x(0);
        std::memset(gReadBuffer, 0xEE, kReadBufferSize);
        uint32_t count = 0xAAAAAAAA;
        bool got;
        if (op == "cread") {
            got = ctr->doRead_(words[1] == "1" ? &count : nullptr, gHandle, gReadBuffer, n);
        } else {
            gHandle->divSize = x(1);
            const std::string f = words[2];
            got = ctr->tryRead(f.find('o') != std::string::npos ? nullptr : &count,
                               f.find('h') != std::string::npos ? nullptr : gHandle,
                               f.find('b') != std::string::npos ? nullptr : gReadBuffer, n);
        }
        answer = hex(got ? 1 : 0) + "|" + hex(count) + "|" +
                 hex8(n > 0 && n <= kReadBufferSize ? crc32Of(gReadBuffer, n) : 0);
        return true;
    }
    if (op == "cclose") {
        answer = hex(ctr->doClose_(gHandle) ? 1 : 0);
        return true;
    }
    if (op == "cdrop") {
        gHandle->FileHandle::~FileHandle();   // not through the vtable: called again, as the test calls 0x0048A218
        answer = deviceLabel(gHandle->device) + "|" + deviceLabel(gHandle->originalDevice);
        return true;
    }
    if (op == "cload") {
        sead::FileDevice::LoadArg arg;
        arg.path = sead::SafeString(path.c_str());
        arg.buffer = words[2] == "b" ? gBuffer : nullptr;
        arg.bufferSize = x(3);
        arg.heap = words[4] == "r" ? ResourceRoot::sInstance->slots[0].heap : nullptr;
        arg.alignment = int32_t(x(5));
        arg.divSize = x(6);
        arg.readSize = 0xAAAAAAAA;
        arg.roundupSize = 0xAAAAAAAA;
        arg.needUnload = int8_t(0xBB);
        sead::FileDevice* device = namedDevice(words[1][0] == '!' ? words[1].substr(1) : words[1]);
        uint8_t* got = words[1][0] == '!' ? device->doLoad_(arg) : device->tryLoad(arg);
        const std::string label = !got ? "0" : got == gBuffer ? "b" : "n";
        char b[8];
        std::snprintf(b, sizeof b, "%02x", uint8_t(arg.needUnload));
        answer = label + "|" + hex(arg.readSize) + "|" + hex(arg.roundupSize) + "|" + b + "|" +
                 hex8(got ? crc32Of(got, arg.readSize) : 0);
        if (got && got != gBuffer) {
            BlockImage image;
            image.block(got).bytes(0, got, arg.readSize);
            std::ostringstream out;
            image.print(out);
            blocks = out.str();
        }
        return true;
    }
    return false;
}

// The blocks line for a resource made by this operation (none: empty).
std::string madeBlocks(const sead::LoadedResource* r, bool copied) {
    if (!r)
        return "";
    BlockImage image;
    if (r->data && r->data != gBuffer && reinterpret_cast<uintptr_t>(r->data) >= 0x10000)   // a block a read made
        image.block(r->data).bytes(0, r->data, r->dataSize);
    else if (r->data)
        image.name(r->data, sead::Heap::address3ds(r->data));
    writeResource(image, r, copied);
    std::ostringstream out;
    image.print(out);
    return out.str();
}

// What the loader made: its kind, bytes and words, and (named ones) its name and bytes.
std::string madeWords(const sead::LoadedResource* r) {
    const bool bch = dynamic_cast<const albw::display::BchResource*>(r);
    const bool ctpk = dynamic_cast<const albw::display::CtpkResource*>(r);
    const auto* named = dynamic_cast<const sead::NamedResource*>(r);
    std::string out = std::string(" M:") + (bch ? "b" : ctpk ? "c" : named ? "n" : "d") + "|" + bufLabel(r->data) +
                      "|" + hex(r->dataSize) + "|" + hex(r->roundupSize) + "|" + hex(r->flags);
    if (named) {
        char b[16];
        std::snprintf(b, sizeof b, "|%02x|%02x", named->slotIndex, uint8_t(named->recordIndex));
        out += std::string(" N:") + named->name.cstr() + b;
    }
    return out;
}

class TestFactory : public sead::ResourceFactory {
public:
    TestFactory() : ResourceFactory(0) {}
    sead::LoadedResource* newResource_(sead::Heap*, int32_t) override { return nullptr; }
    sead::LoadedResource* create_(const sead::ResourceLoadArg& a) override {
        char bytes[16];
        std::snprintf(bytes, sizeof bytes, "%02x%02x%02x%02x%02x", a.b34, a.b35, a.b36, a.b37, a.b38);
        const std::string factory = this == a.factory ? "s" : (a.factory ? "l" : "?");
        gLog.push_back("F:" + std::string(a.path.cstr()) + "|" + heapLabel(a.heap) + "|" + heapLabel(a.heap2) + "|" +
                       hex(uint32_t(a.alignment)) + "|" + hex(uint32_t(a.loadAlignment)) + "|" + hex(uint32_t(reinterpret_cast<uintptr_t>(a.loadBuffer))) + "|" + hex(a.loadBufferSize) + "|" +
                       factory + "|" + deviceLabel(a.device) + "|" + hex(a.divSize) + "|" + a.archiveName.cstr() + "|" +
                       bytes + "|" + heapLabel(sead::HeapMgr::getCurrentHeap()) + "|" +
                       hex(uint32_t(ResourceRoot::sInstance->cs.cs.count)));
        return gResult;
    }
};
TestFactory gFactory;

std::string slots() {
    std::string out;
    for (int s = 0; s < 7; ++s) {
        const sead::PtrArrayImpl& a = ResourceRoot::sInstance->slots[s].resources;
        int32_t n = a.ptrNum < a.ptrNumMax ? a.ptrNum : a.ptrNumMax;
        if (n > 0xC4)
            n = 0xC4;
        std::string entries;
        for (int32_t i = 0; i < n; ++i)
            entries += (i ? "," : "") + resLabel(a.ptrs[i]);
        out += (s ? " " : "") + hex(uint32_t(a.ptrNum)) + "/" + hex(uint32_t(a.ptrNumMax)) + ":" + entries;
    }
    return out;
}

std::string answerLine(const std::string& label, const sead::LoadedResource* got) {
    std::string line = label;
    for (const std::string& l : gLog)
        line += " " + l;
    gLog.clear();
    const auto* named = dynamic_cast<const sead::NamedResource*>(got);
    if (named && dynamic_cast<const TestResource*>(named)) {
        char b[16];
        std::snprintf(b, sizeof b, "|%02x|%02x", named->slotIndex, uint8_t(named->recordIndex));
        line += std::string(" N:") + named->name.cstr() + b;
    } else if (got && !isTestResource(got)) {
        line += madeWords(got);
    }
    return line + " " + slots();
}

}  // namespace

uint32_t resloadRecordAddress(const void* record) {
    for (uint32_t r = 0; r < 7; ++r)
        if (record && record == gRecords[r])
            return 0x20182000 + r * 0x200;   // arm_original.HEAP + 0x182000
    return 0;
}

const albw::display::H3dResource* lastBchFile() {
    const auto* const bch = dynamic_cast<albw::display::BchResource*>(gLast);
    return bch ? bch->h3d : nullptr;
}

albw::display::ModelInstance* gInstance = nullptr;        // 'minst': the last instance made
albw::display::MeshAttachment gAttachments[2];            // 'mattach': the test's two attachments
constexpr uint32_t kAttachments3ds = 0x20186200;          // startup_resload.py's MATT

void writeLoadedFile(BlockImage& image, const sead::LoadedResource* r) {
    if (!r)
        return;
    if (r->data)
        image.block(r->data).bytes(0, r->data, r->dataSize);
    writeResource(image, r, true);
}

bool resloadOp(const std::string& text, std::string& answer, std::string& blocks) {
    std::stringstream in(text);
    std::string op;
    in >> op;
    static const char* const kOps[] = {"lres", "lslot", "lcnt", "lmax", "lsh", "lcur", "lch", "lrec", "lzdev", "lany",
                                       "lload", "lfind", "ldev", "lbuf", "lread", "lmount", "ldefault", "fload",
                                       "lnew", "ldel", "lidx", "ldrive", "lnodrive", "lfill", "lhold", "lrel",
                                       "lfrom", "cex", "cfind", "cavail", "cperm", "copen", "chd", "csize", "cread", "ctry",
                                       "cclose", "cdrop", "cload", "rq", "bfile", "bflag", "bpoke", "bcreate", "bsetup",
                                       "bfull", "bmodels", "brel", "cfull", "bmgr", "bfall", "bmap", "minst", "mshow", "mattach",
                                       "mword",
                                       "mworld", "mmode", "mslot", "mclaim", "mfree", "mflags", "mattflag", "mlist", "mdel", "mtake", "mnomesh", "mcount", "mtwin", "mbb18",
                                       "mbox", "mcull", "mlayer", "mgive", "ctex", "atex"};
    static const char* const kCullOps[] = {"vflip", "vmade", "vview", "vslot", "vslotn", "vi", "vb", "vme", "vbits", "vst", "vco",   // cull_ops.h
                                           "venv", "vsteps", "vactors", "vactor", "vpair", "vlink", "vmap", "vstage", "vroom",
                                           "vlights", "vlset", "vskel", "vskelf", "vnone", "vdrawn", "vback", "vcull", "vpast", "vpick",
                                           "vdraw", "vfade", "vstep", "vseen", "vput", "vmesh", "vact", "vlit", "vroomn", "vroomc",
                                           "vhand", "vtimes", "vwork", "vslots", "vsee", "vhold", "vfree"};
    static const char* const kPoseOps[] = {"jflag", "jscale", "jown", "jat", "jall", "jparent", "jkind", "jcount", "ji", "jskin", "jcall",   // pose_ops.h
                                           "jlean", "jnone", "jshare", "jturn", "jplace", "jpose"};
    bool known = false;
    for (const char* k : kOps)
        known = known || op == k;
    bool cull = false;
    for (const char* k : kCullOps)
        cull = cull || op == k;
    bool pose = false;
    for (const char* k : kPoseOps)
        pose = pose || op == k;
    static const char* const kAnimOps[] = {"yanew", "yaask", "yaplay", "yastep", "yawrite", "yap", "yaa", "yai",   // anim_ops.h
                                           "yaw", "yapose", "yatarget", "yaword", "yabytes", "yaslot", "yacurve", "yatrack", "yadoor",
                                           "yafind", "yabind", "yaagain", "yawant", "yareq", "yaout", "yasetup", "yajoint", "yamesh", "yarest", "yaarg", "yastates", "yaname"};
    bool anim = false;
    for (const char* k : kAnimOps)
        anim = anim || op == k;
    if (!known && !cull && !pose && !anim)
        return false;
    std::vector<std::string> words;
    for (std::string w; in >> w;)
        words.push_back(w);
    auto x = [&](size_t i) { return i < words.size() ? uint32_t(std::stoul(words[i], nullptr, 16)) : 0u; };
    auto word = [&](size_t i) { return i < words.size() ? words[i] : std::string(); };
    ResourceRoot* root = ResourceRoot::sInstance;
    answer = "-";
    if (cull)
        return cull_ops::op(op, words, x, gInstance, answer);
    if (pose)
        return pose_ops::op(op, words, x, gInstance, answer);
    if (anim)
        return anim_ops::op(op, words, x, gInstance, gLast, answer);
    static std::string texts[3];   // the path, the archive name and a looked-for name
    if (op == "rq") {
        for (size_t j = 1; j < words.size(); ++j)
            gRom.queue[words[0][0]].push_back(std::stoull(words[j], nullptr, 16));
        return true;
    }
    if (op[0] == 'c' && op != "cfull" && op != "ctex")
        return deviceOp(op, words, answer, blocks);

    if (op == "lres") {
        const int i = std::stoi(words[0]);
        if (std::stoi(words[1])) {
            auto r = std::make_unique<TestResource>();
            r->name.copy(sead::SafeString(word(2).c_str()));
            gRes[i] = std::move(r);
        } else {
            gRes[i] = std::make_unique<OtherResource>();
        }
        return true;
    }
    if (op == "lslot" || op == "lcnt" || op == "lmax" || op == "lsh") {
        albw::ResourceSlot& slot = root->slots[std::stoi(words[0])];
        if (op == "lslot") {
            for (size_t j = 1; j < words.size(); ++j)
                slot.resources.ptrs[j - 1] =
                    words[j] == "n" ? nullptr
                : words[j] == "l" ? static_cast<void*>(dynamic_cast<sead::NamedResource*>(gLast))
                                  : static_cast<void*>(dynamic_cast<sead::NamedResource*>(gRes[std::stoi(words[j])].get()));
            slot.resources.ptrNum = int32_t(words.size() - 1);
        } else if (op == "lcnt") {
            slot.resources.ptrNum = int32_t(x(1));
        } else if (op == "lmax") {
            slot.resources.ptrNumMax = int32_t(x(1));
        } else {
            slot.heap = words[1] == "r" ? root->slots[0].heap : nullptr;
        }
        answer = slots();
        return true;
    }
    if (op == "lch") {
        root->currentHeap = words[0] == "r" ? root->slots[0].heap : nullptr;
        return true;
    }
    if (op == "lcur") {
        root->current = int32_t(x(0));
        return true;
    }
    if (op == "lrec") {
        const int r = std::stoi(words[0]);
        if (words[1] == "n") {
            root->records[r] = nullptr;
        } else {
            if (!gRecords[r])
                gRecords[r] = new (gRecordStore[r])
                    albw::ArchiveRecord(nullptr, sead::IDisposer::HeapNullOption::NoHeap, 0);
            gRecords[r]->device = &gRecordDevices[r];
            gRecordDevices[r].mode = words[1][0];
            gRecordDevices[r].permission = words[1] == "p" ? 0 : 1;
            root->records[r] = gRecords[r];
        }
        return true;
    }
    if (op == "lzdev") {
        gZ.mode = words[0][0];
        gZ.permission = words[0] == "p" ? 0 : 1;
        return true;
    }
    if (op == "lany") {
        root->anyDevice->permission = uint8_t(x(0));
        return true;
    }
    if (op == "lload") {
        const std::string q = words[0], fac = words[1], dev = words[2];
        gResult = q == "n" ? nullptr : gRes[std::stoi(q)].get();
        sead::ResourceLoadArg arg;
        texts[0] = word(9);
        texts[1] = words.size() > 10 ? words[10] : "World";
        arg.path = sead::SafeString(texts[0].c_str());
        arg.archiveName = sead::SafeString(texts[1].c_str());
        arg.heap = words[3] == "r" ? root->slots[0].heap : nullptr;
        arg.heap2 = words[4] == "r" ? root->slots[0].heap : nullptr;
        arg.alignment = 0x20;
        arg.loadAlignment = 0x80;
        arg.loadBuffer = words.size() > 11 ? nullptr : reinterpret_cast<uint8_t*>(uintptr_t(0x55));
        arg.loadBufferSize = words.size() > 11 ? x(11) : 0x66;
        arg.factory = fac == "s" ? &gFactory : nullptr;
        if (dev == "0")
            arg.device = nullptr;
        else if (dev == "any")
            arg.device = root->anyDevice;
        else if (dev == "z")
            arg.device = &gZ;
        else
            arg.device = &gRecordDevices[std::stoi(dev.substr(1))];
        arg.divSize = 0x77;
        arg.b34 = uint8_t(x(5));
        arg.b35 = uint8_t(x(6));
        arg.b36 = 0xF;
        arg.b37 = uint8_t(x(7));
        arg.b38 = uint8_t(x(8));
        gLog.clear();
        sead::NamedResource* got = root->load(arg);
        const bool made = got && !isTestResource(got) && !gMade.count(got);
        answer = answerLine(resLabel(got), got);
        blocks = made ? madeBlocks(got, true) : "";
        return true;
    }
    if (op == "lhold" || op == "lrel") {   // a block of k bytes from slot 0's heap kept, then given back (sead's delete)
        static void* held = nullptr;
        sead::Heap* heap = root->slots[0].heap;
        if (op == "lhold") {
            held = sead::allocFromHeap(x(0), heap, 4, x(0));
        } else {
            sead::freeBlock(held);
            held = nullptr;
        }
        answer = hex(heap->getMaxAllocatableSize(4));
        return true;
    }
    if (op == "lfill") {
        sead::Heap* heap = root->slots[0].heap;
        const uint32_t room = heap->getMaxAllocatableSize(4);
        if (room > x(0))
            sead::allocFromHeap(room - x(0), heap, 4, room - x(0));
        answer = hex(heap->getMaxAllocatableSize(4));
        return true;
    }
    if (op == "lbuf") {
        const uint32_t n = x(0);
        gBuffer = static_cast<uint8_t*>(sead::allocFromHeap(n, root->slots[0].heap, 4, n));
        if (gBuffer)
            std::memset(gBuffer, 0, n);
        answer = bufLabel(gBuffer);
        return true;
    }
    if (op == "lread") {
        gRead = words[0][0];
        return true;
    }
    if (op == "lmount") {
        const int i = gMountedCount++;
        TestDevice& d = gMounted[i];
        d.objectAddress3ds = kMountedAt + uint32_t(i) * kMountedSize;
        d.permission = uint8_t(x(1));
        texts[2] = words[0] == "-" ? "" : words[0];
        sead::FileDeviceMgr::sInstance->mount(&d, sead::SafeString(texts[2].c_str()));
        answer = "v" + std::to_string(i);
        return true;
    }
    if (op == "ldefault") {
        sead::FileDeviceMgr* mgr = sead::FileDeviceMgr::sInstance;
        const std::string d = words[0];
        mgr->defaultDevice = d == "0" ? nullptr
                             : d == "main" ? static_cast<sead::FileDevice*>(mgr->mainDevice)
                                           : &gMounted[std::stoi(d.substr(1))];
        return true;
    }
    if (op == "fload" || op == "lnew") {
        const char kind = words[0][0];
        sead::LoadedResource* got;
        if (op == "fload") {
            sead::ResourceLoadArg arg;
            texts[0] = words[1] == "-" ? "" : words[1];
            arg.path = sead::SafeString(texts[0].c_str());
            arg.archiveName = sead::SafeString("World");
            const std::string dev = words[2];
            if (dev == "0")
                arg.device = nullptr;
            else if (dev == "any")
                arg.device = root->anyDevice;
            else if (dev == "z")
                arg.device = &gZ;
            else if (dev[0] == 'v')
                arg.device = &gMounted[std::stoi(dev.substr(1))];
            else if (dev[0] == 'a') {   // boot record r's archive device, the record made by 'brec'
                albw::ArchiveRecord* rec = root->records[std::stoi(dev.substr(1))];
                arg.device = rec ? &rec->archiveDevice : nullptr;
            } else
                arg.device = &gRecordDevices[std::stoi(dev.substr(1))];
            arg.heap = words[3] == "r" ? root->slots[0].heap : nullptr;
            arg.heap2 = words[4] == "r" ? root->slots[0].heap : nullptr;
            arg.alignment = int32_t(x(5));
            arg.loadAlignment = int32_t(x(6));
            arg.loadBuffer = words[7] == "b" ? gBuffer : nullptr;
            arg.loadBufferSize = words.size() > 8 ? x(8) : 0x66;
            arg.divSize = 0x77;
            arg.b34 = 7;
            arg.b35 = 4;
            gLog.clear();
            got = factoryOf(kind)->create_(arg);
        } else {
            sead::Heap* prev = nullptr;
            const bool current = words.size() > 3;
            if (current)
                prev = sead::HeapMgr::setCurrentHeap_(root->slots[0].heap);
            got = factoryOf(kind)->newResource_(words[1] == "r" ? root->slots[0].heap : nullptr, int32_t(x(2)));
            if (current)
                sead::HeapMgr::setCurrentHeap_(prev);
        }
        if (got)
            gLast = got;
        if (const auto* const bch = dynamic_cast<albw::display::BchResource*>(got))
            objtest::ownFiles().insert(bch);
        answer = answerLine(resLabel(got), got);
        blocks = madeBlocks(got, false);
        return true;
    }
    // A .bch file prepared in two steps, each compared where the original calls on (bch_image.h): `bfile` takes the
    // last resource's bytes as the file, `bflag` sets what the last load was given (0x0070BC20, 0x0070BC21),
    // `bpoke` changes a byte of the file, `bcreate` runs the last resource's create_ up to 0x003FCCF8, `bsetup` all of that (its error bits).
    if (op == "bfile") {
        gBchFile = gLast ? gLast->data : nullptr;
        gBchSize = gLast ? gLast->dataSize : 0;
        return true;
    }
    if (op == "bpoke") {   // a byte of the file changed (an edge the dump's files do not reach)
        gBchFile[x(0)] = uint8_t(x(1));
        return true;
    }
    if (op == "bflag") {
        albw::display::gLoadFlag = uint8_t(x(0));
        albw::display::gLoadByte37 = uint8_t(x(1));
        return true;
    }
    // `bfull` runs all of the last resource's create_; `bmodels` its walk of the models alone (0x0023437C);
    // `bmgr s|l` makes the last resource the render manager's default shader or LUT file ('bmgr s 0': none);
    // `bfall 0|1` and `bmap 0|1|2` the resource at 0x0070BC24, and the object at 0x0070C8E0 (none, with no +0x7728,
    // with the last resource there).
    if (op == "bmgr") {
        if (!albw::display::RenderMgr::sInstance) {
            std::fprintf(stderr, "resload: bmgr without a render manager\n");
            std::exit(2);
        }
        sead::LoadedResource* r = words.size() > 1 && words[1] == "0" ? nullptr : gLast;
        (words[0] == "s" ? albw::display::RenderMgr::sInstance->shader : albw::display::RenderMgr::sInstance->lut) = r;
        return true;
    }
    if (op == "bfall") {
        albw::display::gModelFallback = x(0) ? dynamic_cast<albw::display::BchResource*>(gLast) : nullptr;
        return true;
    }
    if (op == "bmap") {
        static albw::Object0070C8E0 map;
        map.bch7728 = x(0) == 2 ? dynamic_cast<albw::display::BchResource*>(gLast) : nullptr;
        albw::Object0070C8E0::sInstance = x(0) ? &map : nullptr;
        return true;
    }
    // `mworld k [b]` and `mmode m` (startup_resload.py): the object at 0x00706E20 and the instances' shadow mode.
    if (op == "mworld") {
        static albw::Object00706E20 world;
        static albw::ActorProfile object;
        object.m23 = uint8_t(x(1));
        object.m2C = 0x3E800000;   // 0.25
        object.m30 = 0x3F400000;   // 0.75
        world.m3DBDC = x(0) == 2 ? &object : nullptr;
        world.m3DBE0 = 0x1234;
        worldObject() = &object;
        albw::Object00706E20::sInstance = x(0) ? &world : nullptr;
        return true;
    }
    if (op == "mbb18") {   // the object at 0x0070BB18 as startup_resload.py's 'mbb18' says
        static albw::Object70BB18 object;
        static albw::Object70BB18Entry part;
        static albw::LightColorSet part14;
        part14.m04 = 0xABCD0000 | x(1);
        part.sets[3] = x(0) >= 3 ? &part14 : nullptr;
        object.mF74 = x(0) >= 2 ? &part : nullptr;
        albw::Object70BB18::sInstance = x(0) ? &object : nullptr;
        return true;
    }
    if (op == "mmode") {
        albw::display::ModelInstance::sShadowMode = std::stoi(words[0]);
        return true;
    }
    // `minst t m o l f k [res [model]] [s] [k]`: a model instance made (0x002C2D00) with slot 0's heap current, as
    // startup_resload.py's 'minst' says; the instance's address, then what it made and wrote (instance_image.h).
    if (op == "minst") {
        using namespace albw::display;
        static std::string names[2];
        names[0] = words.size() > 6 && word(6) != "-" ? word(6) : "";
        names[1] = words.size() > 7 && word(7) != "-" ? word(7) : "";
        ModelInstanceArg arg;
        arg.resourceName = sead::SafeString(names[0].c_str());
        arg.modelName = sead::SafeString(names[1].c_str());
        if (names[1].size() > 1 && names[1][0] == '=') {   // the last file's model k's own name, the file's characters
            auto* bch = dynamic_cast<BchResource*>(gLast);
            const BchModel* const m = static_cast<BchModel*>(bch->models.ptrs[std::stoul(names[1].substr(1), nullptr, 16)]);
            const BchTarget n = bchTarget(*m->h3d, BchRef{m->model.section, m->model.offset + 0x84}, 0x00533438);
            arg.modelName = sead::SafeString(reinterpret_cast<const char*>(n.host));
        }
        arg.flags = x(4);
        arg.type = uint8_t(x(0));
        arg.mode = uint8_t(x(1));
        arg.ownStates = uint8_t(x(2));
        arg.layer = uint8_t(x(3));
        if (word(5) == "i") {
            arg.source = gInstance;
        } else if (word(5) != "n") {
            auto* bch = dynamic_cast<BchResource*>(gLast);
            arg.model = static_cast<BchModel*>(bch->models.ptrs[x(5)]);
        }
        for (size_t j = word(5) == "n" ? 8 : 6; j < words.size(); ++j) {   // the last instance's states or skeleton
            if (words[j] == "s")
                arg.states = gInstance->states;
            else if (words[j] == "k")
                arg.skeleton = gInstance->skeleton;
            else if (words[j] == "h")
                arg.slotHeap = root->slots[0].heap;
            else if (words[j] == "H")
                arg.slotHeap2 = root->slots[1].heap;
        }
        BchModel* model = arg.source ? arg.source->model : arg.model;   // the lists' model (a lookup has no effects)
        if (!model)
            if (BchResource* r = findBchResource(arg.resourceName))
                model = findModel(*r, names[1].empty() ? arg.resourceName : arg.modelName);
        InstanceBefore before = InstanceBefore::take(model);
        before.builtStates = !arg.states && (!arg.ownStates || (arg.flags & 1));
        before.builtSkeleton = !arg.skeleton;
        sead::Heap* const prev = sead::HeapMgr::setCurrentHeap_(root->slots[0].heap);
        ModelInstance* const inst = createModelInstance(arg);
        sead::HeapMgr::setCurrentHeap_(prev);
        gInstance = inst;
        for (MeshAttachment& a : gAttachments) {   // as the test's memory is cleared
            a.node.prev = a.node.next = nullptr;
            a.node.list = nullptr;
            a.attached = 0;
        }
        answer = hex(instanceAddress(inst));
        BlockImage image;
        writeModelInstance(image, *inst, before);
        std::ostringstream out;
        image.print(out);
        blocks = out.str();
        return true;
    }
    // `mshow v`, `mattach k i`, `mword i w` on the last instance (startup_resload.py): what each wrote
    // (instance_image.h), and `mword`'s answer, the 3DS address of the word.
    if (op == "mattflag") {
        gAttachments[x(0)].attached = uint8_t(x(1));
        return true;
    }
    if (op == "mflags") {
        gInstance->flags = x(0);
        return true;
    }
    if (op == "mfree") {
        albw::display::Holder2330F8::sInstance->halves[x(0)].entries2[x(1)].used = 0;
        return true;
    }
    if (op == "mcount") {   // the render holder's half h's count of its first (a 1) or second (a 2) array set to n
        auto& half = albw::display::Holder2330F8::sInstance->halves[x(0)];
        (x(1) == 1 ? half.count : half.count2) = x(2);
        return true;
    }
    if (op == "mtwin") {   // `mtwin 1`: the last instance's meshes kept; `mtwin 0 [n]`: its second list of meshes
        static sead::PtrArrayImpl kept = {0, 0, nullptr};   // (+0x68) made the array kept, its count n when given
        if (x(0))
            kept = gInstance->meshes;
        else {
            gInstance->meshes68 = kept;
            if (words.size() > 1)
                gInstance->meshes68.ptrNum = int32_t(x(1));
        }
        return true;
    }
    // `mbox h m n b0..b5`: in the render holder's half h, the last instance's slot's boxes for mesh m, node n's box
    // written (six float words; not compared). `mcull h m box planes b0..b5 p0..p23`: mesh m culled (0x005688C0)
    // into that slot's runs through a view of that box (used when `box` is 1) and `planes` of those planes; what it
    // wrote (the runs).
    if (op == "mbox" || op == "mcull") {
        using namespace albw::display;
        Half2334E0& half = Holder2330F8::sInstance->halves[x(0)];
        const uint32_t slot = uint32_t(gInstance->shadowSlot);
        Entry1B80C0& e = half.array[half.count > slot ? slot : 0];
        const uint32_t m = x(1);
        auto f = [&](size_t k) {
            const uint32_t v = x(k);
            float r;
            std::memcpy(&r, &v, 4);
            return r;
        };
        if (op == "mbox") {
            for (int k = 0; k < 6; ++k)
                e.culling.boxes[m].boxes[x(2)][k] = f(3 + size_t(k));
            return true;
        }
        H3dCullView view;
        view.hasBox = uint8_t(x(2));
        view.planeCount = uint8_t(x(3));
        for (int k = 0; k < 6; ++k)
            view.box[k] = f(4 + size_t(k));
        for (int k = 0; k < 24; ++k)
            view.planes[k / 4][k % 4] = f(10 + size_t(k));
        const BchModel* const model = gInstance->model;
        const BchTarget list = bchTarget(*model->h3d, BchRef{model->model.section, model->model.offset + 0x40}, 0);
        H3dRuns& runs = e.culling.runs[m];
        h3dCullMesh(*list.file, BchRef{list.ref.section, list.ref.offset + 0x38 * m}, runs, e.culling.boxes[m], view);
        BlockImage image;
        const BlockImage::Writer w = image.block(e.culling.runsBlock);
        w.u8(12 * m + 8, runs.used);
        for (uint32_t k = 0; k < runs.used; ++k) {
            w.u32(runs.at - w.address() + 8 * k, runs.runs[k][0]);
            w.u32(runs.at - w.address() + 8 * k + 4, runs.runs[k][1]);
        }
        std::ostringstream out;
        image.print(out);
        blocks = out.str();
        return true;
    }
    // `mlayer l a`: the last instance's +0x154 set to the float of bits a (not compared), then its layer set to l (slot
    // +0x10); what that wrote: +0x16A, and each mesh's layer, +0x88 and key (+0x7C).
    if (op == "mlayer") {
        using namespace albw::display;
        ModelInstance* const inst = gInstance;
        const uint32_t bits = x(1);
        std::memcpy(&inst->m154, &bits, 4);
        inst->setLayer(uint8_t(x(0)));
        BlockImage image;
        image.block(dynamic_cast<void*>(inst)).u8(0x16A, inst->layer);
        auto each = [&](const sead::PtrArrayImpl& a) {
            for (int32_t i = 0; i < a.ptrNum; ++i) {
                const auto* d = static_cast<const MeshDraw*>(a.ptrs[i]);
                const BlockImage::Writer w = image.block(d);
                w.u8(0x87, d->layer);
                w.u8(0x88, d->m88);
                w.u32(0x7C, d->keyHigh);
            }
        };
        if (auto* t0 = dynamic_cast<ModelInstance0*>(inst)) {
            each(t0->firsts);
            each(t0->seconds);
        } else {
            each(inst->meshes);
        }
        std::ostringstream out;
        image.print(out);
        blocks = out.str();
        return true;
    }
    if (op == "mnomesh") {   // the last instance's count of meshes (+0x5C) made 0: its meshes left where they are
        gInstance->meshes.ptrNum = 0;
        return true;
    }
    if (op == "mgive") {   // the render holder's half h's first-array entry i given back (+0x6D set, +0x6C cleared)
        auto& e = albw::display::Holder2330F8::sInstance->halves[x(0)].entries[int(x(1))];
        e.m6C = 0;
        e.m6D = 1;
        return true;
    }
    if (op == "mtake") {   // the render holder's half h's first-array entry i taken (+0x6C set), and its count
        auto& half = albw::display::Holder2330F8::sInstance->halves[x(0)];
        half.entries[int(x(1))].m6C = 1;
        if (half.count <= x(1))
            half.count = x(1) + 1;
        return true;
    }
    if (op == "mslot" || op == "mclaim") {   // n times; the last answer, and what they wrote (instance_image.h)
        using namespace albw::display;
        ModelInstance* const inst = gInstance;
        BlockImage image;
        if (op == "mslot") {
            const InstanceBefore before = InstanceBefore::take(inst->model);
            PoolSlot* got = nullptr;
            for (uint32_t k = 0; k < x(0); ++k)
                got = RenderSingleton::sInstance->takeSlot(inst);
            answer = hex(got ? poolSlotAddress(got) : 0);
            writeSlotsTaken(image, *inst, before);
        } else {
            const ClaimsBefore before = ClaimsBefore::take();
            int32_t got = 0;
            for (uint32_t k = 0; k < x(0); ++k)
                got = Holder2330F8::sInstance->claimShadowSlot(inst);
            answer = hex(uint32_t(got));
            writeClaims(image, before);
        }
        std::ostringstream out;
        image.print(out);
        blocks = out.str();
        return true;
    }
    if (op == "mlist" || op == "mdel") {   // a walk over the draw lists, or the destructor, on the last instance
        using namespace albw::display;
        ModelInstance* const inst = gInstance;
        const InstanceDownBefore before = InstanceDownBefore::take(*inst);
        BlockImage image;
        if (op == "mlist") {
            const int32_t k = int32_t(x(0)), on = int32_t(x(1)), index = words.size() > 2 ? int32_t(x(2)) : -1;
            if (k == 1)
                inst->drawList1(on, index);
            else if (k == 2)
                inst->drawList2(on, index);
            else if (k == 3)
                inst->drawList3(on);
            else
                inst->drawList4(on);
            writeDrawListWalk(image, *inst, before, k, on, index);
        } else {
            const HolderRelease release = holderRelease(*inst);
            inst->~ModelInstance();
            release.write(image);
            writeInstanceDown(image, *inst, before);
        }
        std::ostringstream out;
        image.print(out);
        blocks = out.str();
        return true;
    }
    if (op == "mshow" || op == "mattach" || op == "mword") {
        using namespace albw::display;
        ModelInstance* const inst = gInstance;
        BlockImage image;
        if (op == "mshow") {
            const InstanceShowBefore before = InstanceShowBefore::take(*inst);
            inst->setShown(int32_t(x(0)));
            writeInstanceShown(image, *inst, before);
        } else if (op == "mattach") {
            MeshAttachment& a = gAttachments[x(0)];
            const uint32_t at = kAttachments3ds + 0x40 * x(0);
            MeshLinks* const old = a.node.list ? linksOf(*inst, a.node.list) : nullptr;
            inst->attach(x(1), &a);
            writeAttached(image, *inst, a, at, old);
        } else {
            const uint32_t* const p = inst->stateWord(int32_t(x(0)), int32_t(x(1)));
            const BchMaterialState& s = inst->states->states[x(0)];
            const uint32_t base = sead::Heap::address3ds(inst->states->block) + BchMaterialState::k3dsSize * x(0);
            answer = hex(p == &s.m50 ? base + 0x50 : base + 0x24 + 4 * uint32_t(p - s.m24));
        }
        std::ostringstream out;
        image.print(out);
        blocks = out.str();
        return true;
    }
    if (op == "ctex") {   // 0x0011E4B4 alone, some of what it is given null
        int32_t levels = int32_t(0xAAAAAAAA);
        uint32_t sizes[albw::display::kCtpkLevelRoom];
        std::fill(std::begin(sizes), std::end(sizes), 0xAAAAAAAAu);
        const uint32_t w = x(1);
        answer = hex(albw::display::ctpkTextureImage(w & 1 ? nullptr : &levels, w & 2 ? nullptr : sizes,
                                                     w & 4 ? nullptr : gBchFile, gBchSize,
                                                     sead::Heap::address3dsOf(gBchFile), int32_t(x(0))));
        answer += "," + hex(uint32_t(levels));
        for (int i = 0; i < 4; ++i)
            answer += "," + hex(sizes[i]);
        return true;
    }
    if (op == "atex") {   // 0x003FB084 alone on an animation's record, with an array made up here
        using namespace albw::display;
        const auto* bch = dynamic_cast<BchResource*>(gLast);
        const auto* anim = static_cast<const BchAnimation*>(bch->animations.ptrs[x(0)]);
        static const H3dResource there;
        std::vector<BchWordFrom> data(x(1));
        for (size_t i = 0; i < data.size(); ++i)
            if (x(2 + i))
                data[i].file = &there;
        H3dTextures t{data.data(), uint32_t(data.size())};
        answer = hex(h3dBindTextures(t, *anim->h3d, anim->record, *anim->model->h3d));
        for (const BchWordFrom& v : data)
            answer += "," + (v.file == &there ? std::string("m") : hex(bchWordFrom(v)));
        return true;
    }
    if (op == "cfull") {
        auto* ctpk = dynamic_cast<albw::display::CtpkResource*>(gLast);
        if (!ctpk) {
            std::fprintf(stderr, "resload: cfull without a .ctpk resource\n");
            std::exit(2);
        }
        ctpk->create_(gBchFile, gBchSize, words.size() > 0 && words[0] == "0" ? nullptr : root->slots[0].heap);
        BlockImage image;
        writeCtpk(image, *ctpk);
        std::ostringstream out;
        image.print(out);
        blocks = out.str();
        return true;
    }
    if (op == "bfull" || op == "bmodels") {
        auto* bch = dynamic_cast<albw::display::BchResource*>(gLast);
        if (!bch || !gBchFile) {
            std::fprintf(stderr, "resload: %s without a .bch resource and a file\n", op.c_str());
            std::exit(2);
        }
        if (op == "bfull")
            bch->create_(gBchFile, gBchSize, words.size() > 0 && words[0] == "0" ? nullptr : root->slots[0].heap);
        else
            bch->bindModels();
        BlockImage image;
        listBchBlocks(image, *bch, gBchFile);
        if (op == "bfull") {
            writeBchPlaced(image, *bch);
            writeBchPrepared(image, *bch, gBchFile);
            writeBchSetUp(image, *bch, gBchFile);
        } else {
            if (bch->fallback)
                BlockImage::Writer(&image, sead::Heap::address3dsOf(dynamic_cast<const void*>(bch)))
                    .u32(0xE0, sead::Heap::address3dsOf(dynamic_cast<const void*>(bch->fallback)));
        }
        writeBchModels(image, *bch);
        writeBchModelObjects(image, *bch);
        std::ostringstream out;
        image.print(out);
        blocks = out.str();
        return true;
    }
    if (op == "brel") {   // 0x003FD0C8 on the resource's prepared file: each word it wrote, the flags and +0x2C
        auto* bch = dynamic_cast<albw::display::BchResource*>(gLast);
        if (!bch || !gBchFile) {
            std::fprintf(stderr, "resload: %s without a .bch resource and a file\n", op.c_str());
            std::exit(2);
        }
        albw::display::H3dResource* const h = bch->h3d;
        const bool prepared = h && h->header && (h->header[0x40] & 6) == 2;
        if (words.empty())
            answer = hex(albw::display::releaseBch(h));
        else
            bch->letGo();
        BlockImage image;
        listBchBlocks(image, *bch, gBchFile);
        for (size_t i = 0; prepared && i < h->released.size(); ++i) {
            const albw::display::BchReleased& r = h->released[i];
            const albw::display::BchPlace& p = h->sections[r.place];
            BlockImage::Writer(&image, p.address3ds + r.offset).bytes(0, p.host + r.offset, 4);
        }
        if (prepared) {
            BlockImage::Writer(&image, sead::Heap::address3dsOf(gBchFile)).u8(0x40, gBchFile[0x40]);
            image.block(h).u32(0x2C, sead::Heap::address3dsOf(h->header));
        }
        std::ostringstream out;
        image.print(out);
        blocks = out.str();
        return true;
    }
    if (op == "bcreate" || op == "bsetup") {
        auto* bch = dynamic_cast<albw::display::BchResource*>(gLast);
        if (!bch || !gBchFile) {
            std::fprintf(stderr, "resload: %s without a .bch resource and a file\n", op.c_str());
            std::exit(2);
        }
        if (op == "bcreate") {
            bch->place_(gBchFile, gBchSize, words.size() > 0 && words[0] == "0" ? nullptr : root->slots[0].heap);
        } else {
            answer = hex(uint32_t(albw::display::setUpBch(bch->h3d, gBchFile, gBchSize, bch->sections)));
        }
        BlockImage image;
        listBchBlocks(image, *bch, gBchFile);
        if (op == "bcreate")
            writeBchPlaced(image, *bch);
        else {
            writeBchPrepared(image, *bch, gBchFile);
            writeBchSetUp(image, *bch, gBchFile);
        }
        std::ostringstream out;
        image.print(out);
        blocks = out.str();
        return true;
    }
    if (op == "ldel") {
        sead::LoadedResource* p = gLast;
        gLast = nullptr;
        if (p) {
            gMade.erase(p);
            objtest::ownFiles().erase(dynamic_cast<albw::display::BchResource*>(p));
            p->destroy();
        }
        return true;
    }
    if (op == "lidx" || op == "ldrive" || op == "lnodrive" || op == "lfrom") {
        texts[0] = words[0] == "-" ? "" : words[0];
        const sead::SafeString path(texts[0].c_str());
        if (op == "lidx") {
            texts[2] = words[1] == "-" ? "" : words[1];
            const sead::SafeString needle(words[1] == "=" ? texts[0].c_str() : texts[2].c_str());
            answer = hex(uint32_t(sead::findIndex(path, needle)));
            return true;
        }
        auto bytesOf = [](const char* p, int n) {
            std::string out;
            for (int i = 0; i < n; ++i) {
                char b[4];
                std::snprintf(b, sizeof b, "%02x", uint8_t(p[i]));
                out += b;
            }
            return out;
        };
        if (op == "lfrom") {
            sead::FixedSafeString<256> out;
            std::memset(out.buffer, 'Q', 255);
            sead::FileDevice* got = sead::FileDeviceMgr::findDeviceFromPath(sead::FileDeviceMgr::sInstance, path,
                                                                             words[1] == "1" ? &out : nullptr);
            answer = deviceLabel(got) + "|" + bytesOf(out.buffer, 256);
        } else if (op == "ldrive") {
            sead::FixedSafeString<32> out;
            std::memset(out.buffer, 'Q', 31);
            const bool got = sead::getDrive(out, path);
            answer = hex(got ? 1 : 0) + "|" + bytesOf(out.buffer, 32);
        } else {
            sead::FixedSafeString<256> out;
            std::memset(out.buffer, 'Q', 255);
            sead::removeDrive(out, path);
            answer = "0|" + bytesOf(out.buffer, 256);
        }
        return true;
    }
    if (op == "lfind") {
        texts[2] = words[0];
        sead::NamedResource* got = root->findResource(sead::SafeString(texts[2].c_str()), int32_t(x(1)));
        answer = answerLine(resLabel(got), got);
        return true;
    }
    if (op == "ldev") {
        texts[2] = words[0];
        gLog.clear();
        sead::FileDevice* got = root->findDevice(sead::SafeString(texts[2].c_str()), int32_t(x(1)));
        answer = answerLine(deviceLabel(got), nullptr);
        return true;
    }
    return false;
}

}  // namespace objtest

#include "neighbor_ops.h"

namespace objtest {

void slowRead(int32_t k, int64_t ns) {
    gSlowRead = k;
    gSlowNs = ns;
}

std::string archiveRecordWords(const albw::ArchiveRecord* record) { return recordWords(record); }

void installTestRom(std::vector<std::string>* calls) {
    gRom.calls = calls;
    const char* dump = std::getenv("ALBW_DUMP");
    std::string why;
    if (dump && *dump && gRom.host.open(dump, &why))
        albw::setRomFileSystem(&gRom);
}

}  // namespace objtest
