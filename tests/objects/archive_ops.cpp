// Our side of startup_archive.py's operations: the same calls on our objects, answered in the same words.
#include "archive_ops.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <sstream>
#include <vector>

#include "game/app/resource_root.h"
#include "game/sead/archive_res.h"
#include "game/sead/file_device.h"
#include "game/sead/resource_mgr.h"

namespace objtest {

namespace {

using albw::ArchiveRecord;
using albw::ResourceRoot;
using sead::ArchiveFileDevice;
using sead::ArchiveRes;
using sead::FileDevice;
using sead::FileDeviceMgr;
using sead::FileHandle;
using sead::SafeString;
using sead::SharcArchiveRes;
using sead::SZSDecompressor;

constexpr uint32_t kUnwritten = 0xAAAAAAAA;
constexpr uint32_t kReadBufferSize = 0x8000;
constexpr uint32_t kSarcSize = 0x10000;
constexpr uint32_t kDestSize = 0x40000;

alignas(8) uint8_t gReadBuffer[kReadBufferSize];
alignas(8) uint8_t gSarc[kSarcSize];
const uint8_t* gOwnData = gSarc;   // the bytes the reader was last given
alignas(8) uint8_t gDestArea[0x1000 + kDestSize];   // 0x1000 zero bytes, then the output
alignas(SharcArchiveRes) unsigned char gOwnStore[sizeof(SharcArchiveRes)];
SharcArchiveRes* gOwn;
ArchiveRecord* gNew;            // the record 'arnew' made
FileHandle* gHandle;            // made once, never destroyed (its destructor would close through stale devices)
ArchiveFileDevice* gOpened;     // the device 'aropen' last opened with

std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}

std::string hex8(uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "%08x", v);
    return b;
}

uint32_t crc32Of(const uint8_t* p, size_t n) {
    uint32_t c = 0xFFFFFFFF;
    for (size_t i = 0; i < n; ++i) {
        c ^= p[i];
        for (int k = 0; k < 8; ++k)
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}

std::string offset(const void* p, const void* base) {
    if (!p)
        return "z";
    return hex(uint32_t(static_cast<const uint8_t*>(p) - static_cast<const uint8_t*>(base)));
}

ArchiveRecord* record(int i) {
    ResourceRoot* r = ResourceRoot::sInstance;
    return r && i >= 0 && i < 7 ? r->records[i] : nullptr;
}

std::string label(const FileDevice* d) {
    if (!d)
        return "0";
    FileDeviceMgr* mgr = FileDeviceMgr::sInstance;
    const FileDevice* main = mgr ? mgr->mainDevice : nullptr;
    if (d == main)
        return "main";
    if (main && d == mgr->mainDevice->fileDevice)
        return "ctr";
    for (int i = 0; i < 7; ++i)
        if (ArchiveRecord* r = record(i); r && d == &r->archiveDevice)
            return "arc" + std::to_string(i);
    return "x";
}

FileDevice* device(const std::string& name) {
    FileDeviceMgr* mgr = FileDeviceMgr::sInstance;
    if (name == "main")
        return mgr->mainDevice;
    if (name == "ctr")
        return mgr->mainDevice->fileDevice;
    if (name.rfind("arc", 0) == 0) {
        ArchiveRecord* r = record(std::stoi(name.substr(3)));
        return r ? &r->archiveDevice : nullptr;
    }
    return nullptr;
}

FileHandle& freshHandle() {
    if (!gHandle)
        gHandle = new FileHandle();
    gHandle->device = nullptr;
    gHandle->originalDevice = nullptr;
    std::memset(gHandle->handleBuffer, 0, sizeof gHandle->handleBuffer);
    gHandle->divSize = 0;
    return *gHandle;
}

std::string tables(const SharcArchiveRes& a, const void* base) {
    return "e" + hex(a.enable) + ",h" + offset(a.header, base) + ",t" + offset(a.fatHeader, base) + ",n" +
           offset(a.names, base) + ",c" + hex(uint32_t(a.entryCount)) + ",y" + offset(a.entries, base) + ",b" +
           offset(a.fileData, base) + ",o" + hex(a.endian);
}

std::string fileAnswer(const uint8_t* got, const void* base, const ArchiveRes::FileInfo& info) {
    return offset(got, base) + "," + hex(info.start) + "," + hex(info.length);
}

ArchiveRes::FileInfo unwritten() {
    ArchiveRes::FileInfo info;
    info.start = kUnwritten;
    info.length = kUnwritten;
    return info;
}

// The rest of the line after `n` words.
std::string after(const std::string& text, int n) {
    size_t at = 0;
    for (int i = 0; i < n; ++i) {
        at = text.find(' ', at);
        if (at == std::string::npos)
            return "";
        ++at;
    }
    return text.substr(at);
}

// A path as the operations give it: '@null' a SafeString whose text pointer is null.
SafeString pathOf(const std::string& text) { return SafeString(text == "@null" ? nullptr : text.c_str()); }

std::vector<uint8_t> fromHex(const std::string& h) {
    std::vector<uint8_t> out;
    for (size_t i = 0; i + 1 < h.size(); i += 2)
        out.push_back(uint8_t(std::stoul(h.substr(i, 2), nullptr, 16)));
    return out;
}

std::string own(const std::string& op, const std::string& text, const std::vector<std::string>& w) {
    if (op == "arsarc") {
        gOwn = new (gOwnStore) SharcArchiveRes();
        const uint8_t* data = nullptr;
        if (w[1] != "0") {
            std::vector<uint8_t> blob = fromHex(w[1]);
            static std::vector<uint8_t> longOne;   // one too long for the room there
            if (blob.size() > sizeof gSarc) {
                longOne = blob;
                data = longOne.data();
            } else {
                std::memset(gSarc, 0, sizeof gSarc);
                std::memcpy(gSarc, blob.data(), blob.size());
                data = gSarc;
            }
        }
        gOwnData = data ? data : gSarc;
        const bool got = gOwn->prepareArchive_(data);
        return hex(got) + "," + tables(*gOwn, gOwnData);
    }
    if (op == "arsid" && w.size() > 2 && w[1] == "@at")   // the text is the archive's own bytes from that offset on
        return hex(uint32_t(gOwn->convertPathToEntryID(
            SafeString(reinterpret_cast<const char*>(gOwnData) + std::stoul(w[2], nullptr, 16)))));
    if (op == "arsid")
        return hex(uint32_t(gOwn->convertPathToEntryID(SafeString(after(text, 1).c_str()))));
    if (op == "arsfile") {
        ArchiveRes::FileInfo info = unwritten();
        const uint8_t* got = gOwn->getFileFastImpl(int32_t(std::stoul(w[1], nullptr, 16)), w[2] == "1" ? &info : nullptr);
        return fileAnswer(got, gSarc, info);
    }
    // arszs
    const int32_t force = int32_t(std::stoul(w[1], nullptr, 16));
    std::vector<uint8_t> blob = fromHex(w[3]);
    std::memset(gDestArea, 0, 0x1000);
    std::memset(gDestArea + 0x1000, 0xCC, kDestSize);
    uint8_t* dest = gDestArea + 0x1000;
    SZSDecompressor::StreamContext context;
    context.dest = dest;
    context.forceDestCount = force;
    context.destStart = dest;
    std::string answers;
    size_t at = 0;
    std::stringstream sizes(w[2]);
    std::string s;
    while (std::getline(sizes, s, ',')) {
        const uint32_t n = s == "*" ? uint32_t(blob.size() - at) : uint32_t(std::stoul(s, nullptr, 16));
        const int32_t got = SZSDecompressor::streamDecomp(context, blob.data() + at, n);
        answers += (answers.empty() ? "" : " ") + std::to_string(got);
        at += n;
        if (got <= 0)
            break;
    }
    const uint32_t made = uint32_t(context.dest - dest);
    std::string bytes;
    if (made <= 0x200) {
        for (uint32_t i = 0; i < made; ++i) {
            char b[4];
            std::snprintf(b, sizeof b, "%02x", dest[i]);
            bytes += b;
        }
    } else {
        bytes = hex8(crc32Of(dest, made));
    }
    return answers + "|" + hex(made) + "," + std::to_string(context.destCount) + "," +
           std::to_string(context.forceDestCount) + "," + hex(context.flagMask) + "," + hex(context.flags) + "," +
           hex(context.packHigh) + "," + hex(context.step) + "," + hex(context.distance) + "," +
           hex(context.headerSize) + "|" + bytes;
}

std::string manager(const std::string& op, const std::string& text, const std::vector<std::string>& w) {
    FileDeviceMgr* mgr = FileDeviceMgr::sInstance;
    if (op == "armount") {
        FileDevice* dev = device("arc" + w[1]);
        mgr->mount(dev, SafeString("arc"));
        if (w[2] == "1")
            mgr->defaultDevice = dev;
        return "-";
    }
    if (op == "armopen" || op == "armopen0") {
        FileHandle& h = freshHandle();
        const std::string path = w[1];
        FileDevice* got = FileDeviceMgr::tryOpen(mgr, op == "armopen" ? &h : nullptr, pathOf(path), 0, 0);
        return label(got) + "," + label(h.device) + "," + label(h.originalDevice);
    }
    if (op == "armhd") {
        gHandle->device = device(w[1]);
        return "-";
    }
    if (op == "armperm") {
        device(w[1])->permission = uint8_t(std::stoul(w[2], nullptr, 16));
        return "-";
    }
    if (op == "armex") {
        int8_t exists = 0x55;
        const std::string path = w[1];
        const uint32_t got = device(w[2])->tryIsExistFile(&exists, pathOf(path));
        return hex(got) + "," + hex(uint8_t(exists));
    }
    if (op == "armread") {
        const uint32_t n = uint32_t(std::stoul(w[1], nullptr, 16));
        std::memset(gReadBuffer, 0xEE, sizeof gReadBuffer);
        const uint32_t got = gHandle->read(gReadBuffer, n);
        return hex(got) + "," + hex8(crc32Of(gReadBuffer, n < kReadBufferSize ? n : kReadBufferSize));
    }
    FileDevice* dev = device(w[1]);
    if (op == "armsize") {
        uint32_t size = kUnwritten;
        const bool got = dev->tryGetFileSize(w[3] == "0" ? nullptr : &size, w[2] == "0" ? nullptr : gHandle);
        return hex(got) + "," + hex(size);
    }
    const bool got = dev->tryClose(w.size() > 2 && w[2] == "0" ? nullptr : gHandle);
    return hex(got) + "," + label(gHandle->device) + "," + label(gHandle->originalDevice);
}

}  // namespace

bool archiveOp(const std::string& text, sead::Heap* root, std::string& answer, std::vector<const sead::Heap*>& heaps) {
    std::vector<std::string> w;
    {
        std::stringstream words(text);
        std::string x;
        while (words >> x)
            w.push_back(x);
    }
    if (w.empty() || w[0].rfind("ar", 0) != 0)
        return false;
    const std::string& op = w[0];
    static const char* const kOps[] = {"arinfo", "arid", "arfile", "arget", "arex", "aropen", "arread", "arsize",
                                       "arload", "arnull", "ardel", "aravail", "arnew", "arxdel", "armount",
                                       "armopen", "armopen0", "armhd", "armperm", "armex", "armread", "armsize",
                                       "armclose", "arsarc", "arsid", "arsfile", "arszs"};
    bool known = false;
    for (const char* k : kOps)
        known = known || op == k;
    if (!known)
        return false;
    heaps.push_back(root);
    if (op == "arsarc" || op == "arsid" || op == "arsfile" || op == "arszs") {
        answer = own(op, text, w);
        return true;
    }
    if (op.rfind("arm", 0) == 0) {
        answer = manager(op, text, w);
        return true;
    }
    if (op == "arread") {
        const uint32_t n = uint32_t(std::stoul(w[1], nullptr, 16));
        std::memset(gReadBuffer, 0xEE, sizeof gReadBuffer);
        uint32_t count = kUnwritten;
        const bool got = gOpened->doRead_(w[2] == "1" ? &count : nullptr, gHandle, gReadBuffer, n);
        answer = hex(got) + "," + hex(count) + "," +
                 hex8(crc32Of(gReadBuffer, n < kReadBufferSize ? n : kReadBufferSize)) + "," +
                 hex(ArchiveFileDevice::handleData(gHandle).position);
        return true;
    }
    if (op == "arsize") {
        uint32_t size = kUnwritten;
        const bool got = gOpened->doGetFileSize_(&size, w.size() > 1 && w[1] == "0" ? nullptr : gHandle);
        answer = hex(got) + "," + hex(size);
        return true;
    }
    if (op == "aravail") {
        answer = hex(device(w[1])->isAvailable());
        return true;
    }
    if (op == "arnew") {
        static sead::ArchiveResourceFactory* factory = new sead::ArchiveResourceFactory(0);
        sead::LoadedResource* made = factory->newResource_(root, 0x80);
        gNew = made ? static_cast<ArchiveRecord*>(made) : nullptr;
        if (gNew)
            gNew->index = int8_t(std::stoul(w[1], nullptr, 16));
        answer = hex(made != nullptr);
        return true;
    }
    if (op == "arxdel") {
        gNew->~ArchiveRecord();
        answer.clear();
        for (int k = 0; k < 7; ++k)
            answer += (k ? "," : "") + hex(ResourceRoot::sInstance->records[k] != nullptr);
        return true;
    }
    ArchiveRecord* r = record(std::stoi(w[1]));
    if (!r) {
        answer = "none";
        return true;
    }
    ArchiveFileDevice& dev = r->archiveDevice;
    const uint8_t* data = r->data;
    if (op == "arinfo") {
        const uint32_t n = w.size() > 2 ? uint32_t(std::stoul(w[2], nullptr, 16)) : r->dataSize;
        const uint32_t crc = data && r->dataSize <= 0x4000000 ? crc32Of(data, n < r->dataSize ? n : r->dataSize) : 0;
        answer = tables(*r, data) + ",d" + hex(r->dataSize) + ",r" + hex(r->roundupSize) + ",f" + hex(r->flags) +
                 ",s" + hex(r->slotIndex) + ",x" + hex(uint8_t(r->index)) + ",m" + r->name.cstr() + ",p" +
                 hex(dev.permission) + ",a" + hex(dev.archive == static_cast<ArchiveRes*>(r)) + ",g" +
                 dev.driveName.cstr() + ",crc" + hex8(crc);
    } else if (op == "arid") {
        answer = hex(uint32_t(r->convertPathToEntryID(SafeString(after(text, 2).c_str()))));
    } else if (op == "arfile") {
        ArchiveRes::FileInfo info = unwritten();
        const uint8_t* got =
            r->getFileFastImpl(int32_t(std::stoul(w[2], nullptr, 16)), w[3] == "1" ? &info : nullptr);
        answer = fileAnswer(got, data, info);
    } else if (op == "arget") {
        ArchiveRes::FileInfo info = unwritten();
        const uint8_t* got = r->getFileImpl(SafeString(w[2].c_str()), w[3] == "1" ? &info : nullptr);
        answer = fileAnswer(got, data, info);
    } else if (op == "arex") {
        int8_t exists = 0x55;
        const std::string path = w[2];
        const uint32_t got = dev.doIsExistFile_(&exists, pathOf(path));
        answer = hex(got) + "," + hex(uint8_t(exists));
    } else if (op == "aropen") {
        FileHandle& h = freshHandle();
        gOpened = &dev;
        const std::string path = w[2];
        FileDevice* got = dev.doOpen_(w.size() > 3 && w[3] == "0" ? nullptr : &h, pathOf(path), 0);
        const ArchiveFileDevice::Handle& d = ArchiveFileDevice::handleData(&h);
        answer = label(got) + "," + offset(d.data, data) + "," + hex(d.info.start) + "," + hex(d.info.length) + "," +
                 hex(d.position);
    } else if (op == "arload") {
        std::memset(gReadBuffer, 0xEE, sizeof gReadBuffer);
        FileDevice::LoadArg arg;
        arg.path = SafeString(w[2].c_str());
        if (w[3] == "1") {
            arg.buffer = gReadBuffer;
            arg.bufferSize = kReadBufferSize;
        }
        arg.heap = w[4] == "1" ? root : nullptr;
        arg.readSize = kUnwritten;
        arg.roundupSize = kUnwritten;
        arg.needUnload = 0x55;
        const uint8_t* got = dev.doLoad_(arg);
        std::string where;
        if (!got)
            where = "z";
        else if (got == gReadBuffer)
            where = "r";
        else if (data && got >= data && got < data + r->dataSize)
            where = "a" + hex(uint32_t(got - data));
        else
            where = "n";
        answer = where + "," + hex(arg.readSize) + "," + hex(arg.roundupSize) + "," + hex(uint8_t(arg.needUnload)) +
                 "," + hex8(got && arg.readSize <= 0x400000 ? crc32Of(got, arg.readSize) : 0);
    } else if (op == "arnull") {
        dev.archive = nullptr;
    } else if (op == "ardel") {
        r->~ArchiveRecord();
        answer.clear();
        for (int k = 0; k < 7; ++k)
            answer += (k ? "," : "") + hex(ResourceRoot::sInstance->records[k] != nullptr);
    }
    return true;
}

}  // namespace objtest
