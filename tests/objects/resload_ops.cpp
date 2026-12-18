// Our side of startup_resload.py's operations (the resource root's load), run from startup_cli.cpp. The test's
// factory, resources and devices stand in for what is not ported, as the original's side's hooked stubs do.
#include "resload_ops.h"

#include <cstdio>
#include <memory>
#include <new>
#include <sstream>
#include <vector>

#include "game/app/resource_root.h"
#include "game/sead/file_device.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"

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
    char mode = 'a';
};

TestDevice gRecordDevices[7];
TestDevice gZ;
alignas(albw::ArchiveRecord) unsigned char gRecordStore[7][sizeof(albw::ArchiveRecord)];
char gRecordNames[7][0x80];
albw::ArchiveRecord* gRecords[7];

std::string resLabel(const void* p) {
    if (!p)
        return "0";
    for (int i = 0; i < 8; ++i)
        if (gRes[i] && (p == gRes[i].get() || p == dynamic_cast<sead::NamedResource*>(gRes[i].get())))
            return "q" + std::to_string(i);
    return "?";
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

class TestFactory : public sead::ResourceFactory {
public:
    TestFactory() : ResourceFactory(0) {}
    sead::LoadedResource* create_(const sead::ResourceLoadArg& a) override {
        char bytes[16];
        std::snprintf(bytes, sizeof bytes, "%02x%02x%02x%02x%02x", a.b34, a.b35, a.b36, a.b37, a.b38);
        const std::string factory = this == a.factory ? "s" : (a.factory ? "l" : "?");
        gLog.push_back("F:" + std::string(a.path.cstr()) + "|" + heapLabel(a.heap) + "|" + heapLabel(a.heap2) + "|" +
                       hex(uint32_t(a.alignment)) + "|" + hex(a.m14) + "|" + hex(a.m18) + "|" + hex(a.m1C) + "|" +
                       factory + "|" + deviceLabel(a.device) + "|" + hex(a.m28) + "|" + a.archiveName.cstr() + "|" +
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

std::string answerLine(const std::string& label, const sead::NamedResource* named) {
    std::string line = label;
    for (const std::string& l : gLog)
        line += " " + l;
    gLog.clear();
    if (named && dynamic_cast<const TestResource*>(named)) {
        char b[16];
        std::snprintf(b, sizeof b, "|%02x|%02x", named->slotIndex, uint8_t(named->recordIndex));
        line += std::string(" N:") + named->name.cstr() + b;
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

bool resloadOp(const std::string& text, std::string& answer) {
    std::stringstream in(text);
    std::string op;
    in >> op;
    static const char* const kOps[] = {"lres", "lslot", "lcnt", "lmax", "lsh", "lcur", "lrec", "lzdev", "lany",
                                       "lload", "lfind", "ldev"};
    bool known = false;
    for (const char* k : kOps)
        known = known || op == k;
    if (!known)
        return false;
    std::vector<std::string> words;
    for (std::string w; in >> w;)
        words.push_back(w);
    auto x = [&](size_t i) { return i < words.size() ? uint32_t(std::stoul(words[i], nullptr, 16)) : 0u; };
    auto word = [&](size_t i) { return i < words.size() ? words[i] : std::string(); };
    ResourceRoot* root = ResourceRoot::sInstance;
    answer = "-";
    static std::string texts[3];   // the path, the archive name and a looked-for name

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
                    words[j] == "n" ? nullptr : static_cast<void*>(dynamic_cast<sead::NamedResource*>(gRes[std::stoi(words[j])].get()));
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
                gRecords[r] = new (gRecordStore[r]) albw::ArchiveRecord(0, gRecordNames[r], 0x80);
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
        arg.m14 = 0x80;
        arg.m18 = 0x55;
        arg.m1C = 0x66;
        arg.factory = fac == "s" ? &gFactory : nullptr;
        if (dev == "0")
            arg.device = nullptr;
        else if (dev == "any")
            arg.device = root->anyDevice;
        else if (dev == "z")
            arg.device = &gZ;
        else
            arg.device = &gRecordDevices[std::stoi(dev.substr(1))];
        arg.m28 = 0x77;
        arg.b34 = uint8_t(x(5));
        arg.b35 = uint8_t(x(6));
        arg.b36 = 0xF;
        arg.b37 = uint8_t(x(7));
        arg.b38 = uint8_t(x(8));
        gLog.clear();
        sead::NamedResource* got = root->load(arg);
        answer = answerLine(resLabel(got), got);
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
