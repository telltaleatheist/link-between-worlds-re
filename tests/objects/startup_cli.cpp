// Our side of the start-up's differential test (tests/objects/startup_run.py): one case on stdin, its first line the
// answers the host table gives ("prio P id I rom R": the main thread's 3DS priority, its id, the RomFS work size), then
// one operation per line. Each operation is answered on its own line, "answer | state", in the format startup_run.py
// reads from the original. A case whose operation stops the program (a fault of the original's, guarded) ends there,
// with the message on stderr.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "game/app/app_framework.h"
#include "game/sdk/ctr_host.h"
#include "game/sdk/os_memory.h"
#include "game/sead/exp_heap.h"
#include "game/sead/file_device.h"
#include "game/sead/heap.h"
#include "game/sead/random.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/thread.h"

using sead::ExpHeap;
using sead::Heap;
using sead::HeapMgr;
using sead::IDisposer;

namespace {

constexpr uint32_t kDeviceSize = 0x3850000;     // startup_run.py's DEVICE_SIZE
constexpr uint32_t kArenaStart = 0x14100000;    // startup_run.py's ARENA_START
int32_t gPriority = 0x30;
uint32_t gThreadId = 0x20;
uint32_t gRomSize = 0x1000;
uint64_t gTick = 0;
std::vector<std::string> gCalls;

std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}

uint32_t addr(const void* block) { return block ? Heap::address3ds(block) : 0; }
uint32_t addrOf(const IDisposer* d) { return d ? d->objectAddress3ds : 0; }
// The heap a disposer belongs to, as the original reads it: 1 once the disposer is destroyed.
uint32_t heapOf(const IDisposer& d) { return d.destructed() ? 1 : addrOf(d.disposerHeap); }

// The host's answers, logged in the order the game asks.
uint64_t tick() {
    gTick += albw::sdk::kStandInTickStep;
    gCalls.push_back("tick" + hex(gTick));
    return gTick;
}
uint32_t threadId() {
    gCalls.push_back("id");
    return gThreadId;
}
int32_t priority() {
    gCalls.push_back("prio");
    return gPriority;
}
void fsInit() { gCalls.push_back("fsinit"); }
uint32_t romSize(int32_t f, int32_t d, bool cache) {
    gCalls.push_back("romsize" + hex(uint32_t(f)) + "," + hex(uint32_t(d)) + "," + hex(cache ? 1 : 0));
    return gRomSize;
}
int32_t mountRom(int32_t f, int32_t d, void* work, uint32_t size, bool cache) {
    gCalls.push_back("mount" + hex(uint32_t(f)) + "," + hex(uint32_t(d)) + "," + hex(addr(work)) + "," + hex(size) +
                     "," + hex(cache ? 1 : 0));
    return 0;
}

std::string blockList(const sead::ListImpl& list) {
    std::string out;
    const sead::ListNode* prev = list.end();
    for (const sead::ListNode* node = list.front(); node != list.end(); node = node->next) {
        if (node->prev != prev)
            out += (out.empty() ? "" : "/") + std::string("badprev");
        const auto* b = static_cast<const sead::ExpHeapMemBlock*>(node);
        out += (out.empty() ? "" : "/") + hex(b->address) + "," + hex(b->size) + "," + hex(b->offset);
        prev = node;
    }
    return out;
}

template <class T>
std::string addressList(const sead::ListImpl& list) {
    std::string out;
    const sead::ListNode* prev = list.end();
    for (const sead::ListNode* node = list.front(); node != list.end(); node = node->next) {
        if (node->prev != prev)
            out += (out.empty() ? "" : "/") + std::string("badprev");
        out += (out.empty() ? "" : "/") + hex(static_cast<const sead::TListNode<T>*>(node)->data->objectAddress3ds);
        prev = node;
    }
    return out;
}

std::string heapLine(const Heap* h) {
    const auto* e = static_cast<const ExpHeap*>(h);
    return std::string(h->name) + "@" + hex(h->objectAddress3ds) + ":" + hex(h->start) + ":" + hex(h->size) + ":" +
           hex(uint32_t(e->freeList.count)) + ":" + hex(uint32_t(e->useList.count)) + ":F" + blockList(e->freeList) +
           ":U" + blockList(e->useList) + ":K" + hex(uint32_t(h->children.count)) + "," +
           addressList<Heap>(h->children) + ":D" + hex(uint32_t(h->disposers.count)) + "," +
           addressList<IDisposer>(h->disposers) + ":" + hex(addrOf(h->disposerHeap)) + ":" +
           hex(addrOf(h->cs.disposerHeap)) + ":" + hex(h->flag);
}

void tree(const Heap* h, std::vector<std::string>& out) {
    out.push_back(heapLine(h));
    for (const sead::ListNode* n = h->children.front(); n != h->children.end(); n = n->next)
        tree(static_cast<const sead::TListNode<Heap>*>(n)->data, out);
}

std::string array(const sead::HeapArray& a) {
    std::string out = std::to_string(a.count) + ":";
    for (int32_t i = 0; i < a.count && i < 8; ++i)
        out += (i ? "," : "") + hex(addrOf(a.items[i]));
    return out;
}

std::string str(const char* s) { return s; }

std::string threads() {
    const sead::ThreadMgr* m = sead::ThreadMgr::sInstance;
    if (!m)
        return "T-";
    std::string out = "T" + hex(addr(m)) + "," + hex(addrOf(sead::ThreadMgr::sSingletonDisposer_)) + "," +
                      hex(addrOf(m->singletonDisposer.disposerHeap)) + "," + hex(uint32_t(m->threads.count)) + "," +
                      hex(addrOf(m->mainThread)) + "," + hex(addrOf(m->getCurrentThread()));
    const sead::MainThread* t = m->mainThread;
    if (t)
        out += " M" + hex(t->objectAddress3ds) + "," + hex(addrOf(t->disposerHeap)) + "," + str(t->name.cstr()) +
               "," + hex(addr(t->messageQueue.buffer)) + "," + hex(uint32_t(t->messageQueue.capacity)) + "," +
               hex(t->m54) + "," + hex(t->m58) + "," + hex(t->m5C) + "," + hex(addrOf(t->m60)) + "," + hex(t->m64) +
               "," + hex(addrOf(t->currentHeap)) + "," + hex(t->m6C) + "," + hex(uint32_t(t->m70)) + "," +
               hex(t->threadId) + "," + hex(t->m78) + "," + hex(t->osThread) + "," + hex(t->m80) + "," +
               hex(uint32_t(t->priority)) + "," + hex(uint32_t(t->m88));
    return out;
}

std::string random() {
    const sead::GlobalRandom* r = sead::GlobalRandom::sInstance;
    std::string out = "R" + hex(addr(r)) + "," + hex(addrOf(sead::GlobalRandom::sSingletonDisposer_));
    if (r)
        out += "," + hex(heapOf(r->singletonDisposer)) + "," + hex(r->state[0]) + "," +
               hex(r->state[1]) + "," + hex(r->state[2]) + "," + hex(r->state[3]);
    return out;
}

std::string resources() {
    const sead::ResourceMgr* m = sead::ResourceMgr::sInstance;
    std::string out = "S" + hex(addr(m)) + "," + hex(addrOf(sead::ResourceMgr::sSingletonDisposer_));
    if (!m)
        return out;
    out += "," + hex(addrOf(m->singletonDisposer.disposerHeap)) + "," + hex(uint32_t(m->factories.count)) + "," +
           addressList<sead::ResourceFactory>(m->factories) + "," + hex(uint32_t(m->list1C.count)) + "," +
           hex(uint32_t(m->list28.count)) + "," + hex(addrOf(m->defaultFactory));
    for (const sead::ListNode* n = m->factories.front(); n != m->factories.end(); n = n->next) {
        const auto* node = static_cast<const sead::TListMember<sead::ResourceFactory>*>(n);
        const sead::ResourceFactory* f = node->data;
        out += " f" + hex(f->objectAddress3ds) + "," + hex(addrOf(f->disposerHeap)) + ",'" + f->ext.cstr() + "'," +
               hex(node->list == &m->factories ? addr(m) + 0x10 : 1);
    }
    return out;
}

std::string device(const sead::FileDevice* d, const sead::FileDeviceMgr* m, uint32_t m50, uint32_t m54) {
    return " d" + hex(d->objectAddress3ds) + "," + hex(addrOf(d->disposerHeap)) + ",'" + d->driveName.cstr() + "'," +
           hex(d->permission) + "," +
           hex(d->listNode.list ? (d->listNode.list == &m->devices ? addr(m) + 0x10 : 1) : 0) + "," + hex(m50) + "," +
           hex(m54);
}

std::string devices() {
    const sead::FileDeviceMgr* m = sead::FileDeviceMgr::sInstance;
    std::string out = "D" + hex(addr(m)) + "," + hex(addrOf(sead::FileDeviceMgr::sSingletonDisposer_));
    if (!m)
        return out;
    out += "," + hex(addrOf(m->singletonDisposer.disposerHeap)) + "," + hex(uint32_t(m->devices.count)) + "," +
           addressList<sead::FileDevice>(m->devices) + "," + hex(addrOf(m->defaultDevice)) + "," +
           hex(addrOf(m->mainDevice)) + "," + hex(addr(m->romWorkMemory));
    if (const sead::MainFileDevice* d = m->mainDevice) {
        out += device(d, m, addrOf(d->fileDevice), 0);
        if (const sead::CtrFileDevice* c = d->fileDevice)
            out += device(c, m, c->m50, c->m54);
    }
    return out;
}

std::string screens(const sead::ScreenSetup& s, uint32_t at) {
    auto self = [&](const sead::ScreenSetup* p) { return hex(p == &s ? at : 1); };
    auto f = [](float v) {
        uint32_t b;
        std::memcpy(&b, &v, 4);
        return hex(b);
    };
    return hex(s.m00) + "," + hex(s.m04) + "," + hex(s.m05) + "," + hex(uint32_t(s.m08)) + "," + hex(uint32_t(s.m0C)) +
           "," + f(s.m10) + "," + f(s.m14) + "," + f(s.m18) + "," + f(s.m1C) + "," + self(s.m20) + "," + hex(s.m24) +
           "," + hex(s.m28) + "," + hex(uint32_t(s.m2C)) + "," + hex(uint32_t(s.m30)) + "," + f(s.m34) + "," +
           hex(s.m38) + "," + self(s.m3C) + "," + hex(uint32_t(s.m40)) + "," + hex(uint32_t(s.m44));
}

std::string framework(const albw::AppFramework* fw) {
    if (!fw)
        return "W-";
    const uint32_t at = addr(fw);
    auto safe = [](const sead::SafeString& s) { return hex(s.cstr() == sead::SafeString::cNullChar ? 0x006A8AFC : 1); };
    std::string out = "W" + hex(at) + ":" + hex(fw->m04) + "," + hex(fw->m08) + "," + hex(fw->m0C) + "," +
                      hex(fw->list10.front() == fw->list10.end() && fw->list10.back() == fw->list10.end() ? at + 0x10
                                                                                                          : 1) +
                      "," + hex(uint32_t(fw->list10.count)) + "," + hex(fw->m1C) + "," + hex(fw->m20) + "," +
                      hex(fw->m24) + "," + hex(fw->m28) + "," + safe(fw->s2C) + "," + safe(fw->s34) + "," +
                      safe(fw->s3C) + "," + hex(fw->m44) + "," +
                      hex(fw->m48 == &sead::GameFramework::callback10D3D0 ? 0x0010D3D0 : 1) + "," + hex(fw->m4C) + ":";
    uint32_t words[20];
    std::memcpy(words, &fw->createArg, sizeof words);
    for (int i = 0; i < 20; ++i)
        out += (i ? "," : "") + hex(words[i]);
    out += ":" + hex(fw->mA0) + "," + hex(fw->mA8) + "," + hex(fw->mAC) + "," + hex(fw->tickB0) + "," +
           hex(fw->tickB8) + "," + hex(fw->mC0) + ":" + screens(fw->screens, at + 0xD4) + ":" + hex(fw->m11C) + "," +
           hex(fw->m120) + "," + hex(fw->m124) + "," + hex(fw->m148) + "," + hex(fw->m14C) + "," + hex(fw->tick150) +
           "," + hex(fw->m158) + "," + hex(addr(sead::Framework1097FC::instance())) + "," + hex(uint32_t(fw->m168));
    for (const auto& p : fw->m16C)
        out += "," + hex(p.words[0]) + "," + hex(p.words[1]) + "," + hex(p.words[2]);
    out += "," + hex(fw->m188) + "," + hex(fw->m189) + "," + hex(fw->m18A) + "," + hex(fw->m18B) + "," +
           hex(fw->m18C) + "," + hex(fw->m190);
    return out;
}

std::string state(const std::vector<const Heap*>& heaps, const albw::AppFramework* fw) {
    std::vector<std::string> lines;
    for (const Heap* h : heaps)
        tree(h, lines);
    std::string out;
    for (const std::string& l : lines)
        out += l + " | ";
    const sead::Arena* arena = HeapMgr::sArena;
    out += "G" + std::to_string(HeapMgr::sInstance ? 1 : 0) + "," +
           (arena ? hex(arena->start) + "," + hex(arena->size) : std::string("-")) + "," +
           std::to_string(sead::Arena::sInitialized ? 1 : 0) + "," + array(HeapMgr::sRootHeaps) + "," +
           array(HeapMgr::sIndependentHeaps) + "," + hex(nn::os::GetDeviceMemoryAddress()) + "," +
           hex(nn::os::GetDeviceMemorySize());
    out += " | " + threads() + " | " + random() + " | " + resources() + " | " + devices() + " | " + framework(fw);
    out += " | C";
    for (size_t i = 0; i < gCalls.size(); ++i)
        out += (i ? ";" : "") + gCalls[i];
    gCalls.clear();
    return out;
}

Heap* root() { return HeapMgr::sRootHeaps.count > 0 ? HeapMgr::sRootHeaps.items[0] : nullptr; }

}  // namespace

int main() {
    std::string text;
    std::getline(std::cin, text);
    {
        std::stringstream words(text);
        std::string w;
        long long v;
        while (words >> w >> std::hex >> v) {
            if (w == "prio")
                gPriority = int32_t(v);
            else if (w == "id")
                gThreadId = uint32_t(v);
            else if (w == "rom")
                gRomSize = uint32_t(v);
        }
    }
    albw::sdk::Host host = {tick, threadId, priority, fsInit, romSize, mountRom};
    albw::sdk::installHost(host);
    albw::AppFramework* fw = nullptr;
    while (std::getline(std::cin, text)) {
        std::stringstream words(text);
        std::string op, word;
        long long n = 0, m = 0;
        words >> op >> word;
        n = std::strtoll(word.c_str(), nullptr, 16);
        words >> std::hex >> m;
        std::string answer = "-";
        std::vector<const Heap*> heaps;
        if (op == "S") {   // sead's start-up alone: n bytes of device memory for the root heap, or an arena of m bytes
            static sead::Arena arena;
            nn::os::SetDeviceMemorySize(kDeviceSize);
            sead::Framework::InitializeArg arg;
            arg.heapSize = uint32_t(n);
            if (m) {
                arena.start = kArenaStart;
                arena.size = uint32_t(m);
                arg.arena = &arena;
            }
            sead::GameFramework::initialize(arg);
            for (int32_t i = 0; i < HeapMgr::sRootHeaps.count; ++i)
                heaps.push_back(HeapMgr::sRootHeaps.items[i]);
        } else if (op == "n") {   // operator new and new[] with no heap given: with no current heap, then the root
            answer = hex(addr(sead::allocFromHeap(uint32_t(n), nullptr, 4, size_t(n)))) + "," +
                     hex(addr(sead::allocFromHeap(uint32_t(n), nullptr, 4, size_t(n))));
            Heap* prev = HeapMgr::setCurrentHeap_(root());
            answer += "," + hex(addr(sead::allocFromHeap(uint32_t(n), nullptr, 4, size_t(n)))) + "," +
                      hex(addr(sead::allocFromHeap(uint32_t(n), nullptr, 4, size_t(n))));
            HeapMgr::setCurrentHeap_(prev);
            heaps.push_back(root());
        } else if (op == "N") {   // the main device mounted again under a name
            static std::string name;
            name = word == "empty" ? std::string() : word == "huge" ? std::string(0x40001, 'a') : word;
            sead::FileDeviceMgr* mgr = sead::FileDeviceMgr::sInstance;
            mgr->mount(mgr->mainDevice, sead::SafeString(name.c_str()));
        } else if (op == "g") {   // the random generator's disposer destroyed when it is not the singleton's
            sead::GlobalRandom* r = sead::GlobalRandom::sInstance;
            sead::GlobalRandom::sSingletonDisposer_ = nullptr;
            r->singletonDisposer.~SingletonDisposer<sead::GlobalRandom>();
            heaps.push_back(root());
        } else if (op == "main") {
            const albw::StartUp made = albw::runStartUp();
            fw = made.framework;
            answer = hex(addr(fw));
            for (int32_t i = 0; i < HeapMgr::sRootHeaps.count; ++i)
                heaps.push_back(HeapMgr::sRootHeaps.items[i]);
        } else if (op == "again") {
            answer = hex(addr(sead::ThreadMgr::createInstance(root()))) + "," +
                     hex(addr(sead::GlobalRandom::createInstance(root()))) + "," +
                     hex(addr(sead::ResourceMgr::createInstance(root()))) + "," +
                     hex(addr(sead::FileDeviceMgr::createInstance(root())));
        } else if (op == "G") {
            sead::GlobalRandom::sSingletonDisposer_->~SingletonDisposer<sead::GlobalRandom>();
            heaps.push_back(root());
        } else {   // R, F, M, T: a heap of n bytes in the first root heap, then the managers made in it
            Heap* heap = ExpHeap::create(uint32_t(n), "TestHeap", root(), 1, false);
            answer = hex(heap ? heap->start : 0);
            const bool resources = op == "R" || op == "M";
            const bool files = op == "F" || op == "M";
            if (heap && op == "M")
                HeapMgr::sInstance = nullptr;
            if (heap && resources) {
                sead::ResourceMgr::sInstance = nullptr;
                sead::ResourceMgr::sSingletonDisposer_ = nullptr;
                answer += "," + hex(addr(sead::ResourceMgr::createInstance(heap)));
            }
            if (heap && files) {
                sead::FileDeviceMgr::sInstance = nullptr;
                sead::FileDeviceMgr::sSingletonDisposer_ = nullptr;
                answer += "," + hex(addr(sead::FileDeviceMgr::createInstance(heap)));
            }
            if (heap && op == "M")
                HeapMgr::sInstance = &HeapMgr::sHeapMgr;
            if (heap && op == "T") {
                sead::ThreadMgr::sInstance->initMainThread(heap);
                answer += "," + hex(addrOf(sead::ThreadMgr::sInstance->mainThread));
            }
            heaps.push_back(root());
        }
        std::cout << answer << " | " << state(heaps, op == "main" ? fw : nullptr) << "\n" << std::flush;
    }
    return 0;
}
