// Our side of the sead::ExpHeap, sead::FrameHeap and heap tree tests (tests/objects/heap_run.py has the protocol): one sequence of
// operations per line, answered with each operation's result, the failed-allocation callbacks it made and the state
// of every heap, the heap manager and the tests' disposers, ' ; ' between operations.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../native/quiet_faults.h"
#include "game/sdk/os_memory.h"
#include "game/sead/exp_heap.h"
#include "game/sead/frame_heap.h"
#include "game/sead/unit_heap.h"

namespace {

using sead::ExpHeap;
using sead::FrameHeap;
using sead::UnitHeap;
using sead::Heap;
using sead::HeapMgr;
using sead::IDisposer;

struct Callback : sead::AllocFailedCallback {
    std::vector<sead::AllocFailedCallbackArg> calls;
    void invoke(sead::AllocFailedCallbackArg* arg) override { calls.push_back(*arg); }
};

// A disposer of the tests' own: it says when it is destroyed, in storage the tests keep.
struct TestDisposer : IDisposer {
    TestDisposer(uint32_t address, bool* destroyed_) : IDisposer(address), destroyed(destroyed_) {}
    TestDisposer(Heap* heap, HeapNullOption option, uint32_t address, bool* destroyed_)
        : IDisposer(heap, option, address), destroyed(destroyed_) {}
    ~TestDisposer() override { *destroyed = true; }
    bool* destroyed;
};

struct HeapEntry {
    Heap* heap;
    bool alive;
    int host;         // the heap whose memory it lives in, -1 for none
    char kind;        // R, C, Q, I, A; Z a frame heap, U a unit heap
    bool storageGone; // destroy() gave back a root's host memory
};

struct BareEntry {
    TestDisposer* d;
    bool alive;
    int host;
};

struct Sequence {
    std::vector<HeapEntry> heaps;
    std::vector<std::vector<void*>> live;   // per heap, the live blocks oldest first
    std::vector<BareEntry> bares;
    std::deque<bool> destroyed;             // per tests' disposer
    std::deque<sead::Arena> arenas;
    std::map<std::pair<int, void*>, uint32_t> frameSizes;   // a frame or unit heap's blocks: the size counted
    bool inited = false;
    bool device = false;
};

// The running thread's stand-in: only its current heap is used. Never destroyed: it has no OS thread and is in no
// manager's list, and sead::Thread's destructor (0x0049C008) is for threads that were made and started.
sead::Thread& gThread = *new sead::Thread;

std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}

uint32_t addressOf(const IDisposer* d) {
    return d ? d->objectAddress3ds : 0;
}

bool alive(const Sequence& s, long long h) {
    return h >= 0 && size_t(h) < s.heaps.size() && s.heaps[size_t(h)].alive;
}

std::string index(const Sequence& s, const Heap* h) {
    if (!h)
        return "-1";
    for (size_t i = 0; i < s.heaps.size(); ++i)
        if (s.heaps[i].alive && s.heaps[i].heap == h)
            return std::to_string(i);
    return "u";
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
std::vector<T*> elements(const sead::ListImpl& list) {
    std::vector<T*> out;
    for (const sead::ListNode* node = list.front(); node != list.end(); node = node->next)
        out.push_back(static_cast<const sead::TListNode<T>*>(node)->data);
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

std::string array(const sead::HeapArray& a) {
    std::string out = std::to_string(a.count) + ":";
    for (int32_t i = 0; i < a.count && i < 8; ++i)
        out += (i ? "," : "") + hex(addressOf(a.items[i]));
    return out;
}

std::string state(const Sequence& s) {
    std::string out;
    for (const HeapEntry& e : s.heaps) {
        if (!e.alive) {
            out += "x | ";
            continue;
        }
        if (e.kind == 'Z') {
            const FrameHeap* h = static_cast<const FrameHeap*>(e.heap);
            out += hex(h->start) + ":" + hex(h->size) + ":Z" + hex(h->head) + "," + hex(h->tail) + ":K" +
                   hex(uint32_t(h->children.count)) + "," + addressList<Heap>(h->children) + ":D" +
                   hex(uint32_t(h->disposers.count)) + "," + addressList<IDisposer>(h->disposers) + ":" +
                   hex(addressOf(h->disposerHeap)) + ":" + hex(addressOf(h->cs.disposerHeap)) + ":" + hex(h->flag) +
                   " | ";
            continue;
        }
        if (e.kind == 'U') {
            const UnitHeap* h = static_cast<const UnitHeap*>(e.heap);
            out += hex(h->start) + ":" + hex(h->size) + ":U" + hex(h->unitSize) + "," + hex(h->firstUnit) + "," + hex(h->unitBytes) +
                   "," + hex(h->freeBytes) + ":";
            for (size_t i = h->freeUnits.size(); i-- > 0;)
                out += hex(h->freeUnits[i]) + (i ? "/" : "");
            out += ":K" + hex(uint32_t(h->children.count)) + "," + addressList<Heap>(h->children) + ":D" +
                   hex(uint32_t(h->disposers.count)) + "," + addressList<IDisposer>(h->disposers) + ":" +
                   hex(addressOf(h->disposerHeap)) + ":" + hex(addressOf(h->cs.disposerHeap)) + ":" + hex(h->flag) + " | ";
            continue;
        }
        const ExpHeap* h = static_cast<const ExpHeap*>(e.heap);
        out += hex(h->start) + ":" + hex(h->size) + ":" + hex(uint32_t(h->freeList.count)) + ":" +
               hex(uint32_t(h->useList.count)) + ":F" + blockList(h->freeList) + ":U" + blockList(h->useList) +
               ":K" + hex(uint32_t(h->children.count)) + "," + addressList<Heap>(h->children) + ":D" +
               hex(uint32_t(h->disposers.count)) + "," + addressList<IDisposer>(h->disposers) + ":" +
               hex(addressOf(h->disposerHeap)) + ":" + hex(addressOf(h->cs.disposerHeap)) + ":" + hex(h->flag) + " | ";
    }
    const sead::Arena* arena = HeapMgr::sArena;
    out += "G" + std::to_string(HeapMgr::sInstance ? 1 : 0) + "," +
           (arena ? hex(arena->start) + "," + hex(arena->size) : std::string("-")) + "," +
           std::to_string(sead::Arena::sInitialized ? 1 : 0) + "," + array(HeapMgr::sRootHeaps) + "," +
           array(HeapMgr::sIndependentHeaps) + " | B";
    bool first = true;
    for (const BareEntry& b : s.bares) {
        if (!b.alive)
            continue;
        out += (first ? "" : "/") + hex(b.d->objectAddress3ds) + ":" + hex(addressOf(b.d->disposerHeap));
        first = false;
    }
    return out;
}

std::vector<long long> numbers(const std::string& text) {
    std::vector<long long> out;
    std::stringstream in(text);
    std::string part;
    while (std::getline(in, part, ':'))
        out.push_back(std::strtoll(part.c_str(), nullptr, 10));
    return out;
}

// A block's size and offset: its ExpHeap record's, or for a frame heap the size the tests recorded.
struct BlockSize {
    uint32_t size;
    uint32_t offset;
};

BlockSize blockSize(const Sequence& s, int h, void* p) {
    if (s.heaps[size_t(h)].kind == 'Z' || s.heaps[size_t(h)].kind == 'U')
        return {s.frameSizes.at({h, p}), 0};
    const ExpHeap* e = static_cast<const ExpHeap*>(s.heaps[size_t(h)].heap);
    for (const sead::ListNode* n = e->useList.front(); n != e->useList.end(); n = n->next) {
        const auto* b = static_cast<const sead::ExpHeapMemBlock*>(n);
        if (b->dataAddress() == Heap::address3ds(p))
            return {b->size, b->offset};
    }
    return {0, 0};
}

// What an operation destroys (heap_run.py's rule), from the heaps as they are before it.
void doomed(const Sequence& s, std::vector<int> heaps, const std::vector<int>& bares, bool killSelf,
            std::set<int>& deadH, std::set<int>& deadB) {
    if (killSelf)
        deadH.insert(heaps.begin(), heaps.end());
    deadB.insert(bares.begin(), bares.end());
    while (!heaps.empty()) {
        const int k = heaps.back();
        heaps.pop_back();
        const Heap* kh = s.heaps[size_t(k)].heap;
        for (size_t i = 0; i < s.heaps.size(); ++i) {
            const HeapEntry& e = s.heaps[i];
            if (!e.alive || deadH.count(int(i)) || int(i) == k)
                continue;
            if (e.heap->disposerHeap == kh || e.host == k) {
                deadH.insert(int(i));
                heaps.push_back(int(i));
            }
        }
        for (size_t i = 0; i < s.bares.size(); ++i) {
            const BareEntry& b = s.bares[i];
            if (b.alive && !deadB.count(int(i)) && (b.d->disposerHeap == kh || b.host == k))
                deadB.insert(int(i));
        }
    }
}

void bury(Sequence& s, const std::set<int>& deadH, const std::set<int>& deadB) {
    for (int i : deadH) {
        s.heaps[size_t(i)].alive = false;
        s.live[size_t(i)].clear();
        if (gThread.currentHeap == s.heaps[size_t(i)].heap)
            gThread.currentHeap = nullptr;
    }
    for (int i : deadB)
        s.bares[size_t(i)].alive = false;
}

uint32_t address(const Sequence& s, long long g, long long o) {
    return alive(s, g) ? s.heaps[size_t(g)].heap->start + uint32_t(o) : uint32_t(o);
}

bool inArrays(const Heap* h) {
    for (const sead::HeapArray* a : {&HeapMgr::sRootHeaps, &HeapMgr::sIndependentHeaps})
        for (int32_t i = 0; i < a->count; ++i)
            if (a->items[i] == h)
                return true;
    return false;
}

std::string addRoot(Sequence& s, int32_t before, char kind) {
    const int32_t n = HeapMgr::sRootHeaps.count;
    if (n == before)
        return ".";
    ExpHeap* root = static_cast<ExpHeap*>(HeapMgr::sRootHeaps.items[n - 1]);
    if (!root)
        return "0";
    s.heaps.push_back({root, true, -1, kind, false});
    s.live.emplace_back();
    return hex(root->start);
}

void resetGlobals() {
    HeapMgr::sInstance = nullptr;
    HeapMgr::sHeapMgr.allocFailedCallback = nullptr;
    HeapMgr::sArena = nullptr;
    HeapMgr::sDefaultArena = sead::Arena();
    HeapMgr::sRootHeaps = sead::HeapArray();
    HeapMgr::sIndependentHeaps = sead::HeapArray();
    sead::Arena::sInitialized = false;
    gThread.currentHeap = nullptr;
}

// Heaps go newest first (whatever lives in a heap was made after it); a root destroyed with the heap it lived in
// leaves its host memory to here. Then the tests' disposers no heap destroyed.
void cleanUp(Sequence& s) {
    HeapMgr::sInstance = nullptr;
    for (size_t i = s.heaps.size(); i-- > 0;) {
        HeapEntry& e = s.heaps[i];
        if (e.alive)
            e.heap->destroy();
        else if (e.kind != 'C' && e.kind != 'Z' && e.kind != 'U' && !e.storageGone)
            ::operator delete(static_cast<void*>(e.heap));
    }
    for (size_t i = 0; i < s.bares.size(); ++i) {
        if (!s.destroyed[i])
            s.bares[i].d->~TestDisposer();
        ::operator delete(static_cast<void*>(s.bares[i].d));
    }
}

}  // namespace

int main() {
    albw_test::installQuietFaults();
    sead::ThreadMgr threadMgr;
    sead::ThreadMgr::setInstance(&threadMgr);
    threadMgr.setCurrentThread(&gThread);
    Callback callback;
    std::string text;
    while (std::getline(std::cin, text)) {
        std::stringstream words(text);
        std::string word;
        words >> word;
        const int cb = std::atoi(word.c_str() + 3);
        Sequence s;
        resetGlobals();
        std::vector<std::string> answers;
        while (words >> word) {
            const char kind = word[0];
            const std::vector<long long> a = numbers(word.substr(1));
            HeapMgr::sInstance = (cb || s.inited) ? &HeapMgr::sHeapMgr : nullptr;
            HeapMgr::sHeapMgr.allocFailedCallback = cb == 2 ? &callback : nullptr;
            std::string r;
            Heap* h = alive(s, a.empty() ? -1 : a[0]) ? s.heaps[size_t(a[0])].heap : nullptr;
            auto pick = [&](long long k) -> long long {
                std::vector<void*>& live = s.live[size_t(a[0])];
                return live.empty() ? -1 : k % (long long)live.size();
            };
            if (kind == 'R') {
                ExpHeap* n = ExpHeap::create(uint32_t(a[0]), uint32_t(a[1]), "TestHeap", a[2] != 0);
                if (n) {
                    s.heaps.push_back({n, true, -1, 'R', false});
                    s.live.emplace_back();
                }
                r = n ? hex(n->start) : "0";
            } else if (kind == 'C' || kind == 'Z' || kind == 'U') {
                if (a[1] >= (long long)s.heaps.size() || (a[1] >= 0 && !alive(s, a[1]))) {
                    r = "-";
                } else {
                    Heap* parent = a[1] >= 0 ? s.heaps[size_t(a[1])].heap : nullptr;
                    const std::string current = index(s, gThread.currentHeap);
                    Heap* n = kind == 'C'
                                  ? static_cast<Heap*>(ExpHeap::create(uint32_t(a[0]), "TestHeap", parent,
                                                                       int32_t(a[2]), a[3] != 0))
                              : kind == 'U'
                                  ? static_cast<Heap*>(UnitHeap::create(uint32_t(a[0]), uint32_t(a[2]), "TestHeap",
                                                                        int32_t(a[3]), parent, a[4] != 0))
                                  : FrameHeap::create(uint32_t(a[0]), "TestHeap", parent, int32_t(a[2]), a[3] != 0);
                    if (n) {
                        s.heaps.push_back({n, true, a[1] >= 0 ? int(a[1]) : std::atoi(current.c_str()), kind, false});
                        s.live.emplace_back();
                    }
                    r = n ? hex(n->start) : "0";
                }
            } else if (kind == 'T') {
                if (a[0] >= 0 && size_t(a[0]) < s.heaps.size() && !alive(s, a[0])) {
                    r = "-";
                } else {
                    gThread.currentHeap = alive(s, a[0]) ? s.heaps[size_t(a[0])].heap : nullptr;
                    r = ".";
                }
            } else if (kind == 'Q' || kind == 'N') {
                const long long i = h ? pick(a[1]) : -1;
                if (i < 0 || (kind == 'Q' && !HeapMgr::sInstance)) {
                    r = "-";
                } else {
                    void* p = s.live[size_t(a[0])][size_t(i)];
                    const uint32_t data = Heap::address3ds(p);
                    const BlockSize m = blockSize(s, int(a[0]), p);
                    const char hk = s.heaps[size_t(a[0])].kind;
                    if (m.size < (kind == 'Q' ? uint64_t(a[2]) : 0x10) ||
                        (kind == 'N' && a[2] == 2 &&
                         !(a[3] == 3 || !HeapMgr::sInstance || hk == 'R' || hk == 'I' || hk == 'A'))) {
                        r = "-";
                    } else {
                        Heap* saved = gThread.currentHeap;
                        gThread.currentHeap = (kind == 'N' && a[2] == 2) ? nullptr : h;
                        if (kind == 'Q') {
                            ExpHeap* n = ExpHeap::create(data, uint32_t(a[2]), "TestHeap", a[3] != 0);
                            gThread.currentHeap = saved;
                            if (n) {
                                s.heaps.push_back({n, true, int(a[0]), 'Q', false});
                                s.live.emplace_back();
                                s.live[size_t(a[0])].erase(s.live[size_t(a[0])].begin() + i);
                            }
                            r = n ? hex(n->start) : "0";
                        } else {
                            s.destroyed.push_back(false);
                            bool* flag = &s.destroyed.back();
                            void* storage = ::operator new(sizeof(TestDisposer));
                            TestDisposer* d =
                                a[3] < 0 ? new (storage) TestDisposer(data, flag)
                                         : new (storage) TestDisposer(a[2] == 1 ? h : nullptr,
                                                                      static_cast<IDisposer::HeapNullOption>(a[3]),
                                                                      data, flag);
                            gThread.currentHeap = saved;
                            s.bares.push_back({d, true, int(a[0])});
                            s.live[size_t(a[0])].erase(s.live[size_t(a[0])].begin() + i);
                            r = hex(addressOf(d->disposerHeap));
                        }
                    }
                }
            } else if (kind == 'n') {
                if (!(a[0] >= 0 && size_t(a[0]) < s.bares.size() && s.bares[size_t(a[0])].alive)) {
                    r = "-";
                } else {
                    s.bares[size_t(a[0])].d->~TestDisposer();
                    bury(s, {}, {int(a[0])});
                    r = ".";
                }
            } else if (kind == 'e') {   // a list node with or without neighbors taken out, or another put before it
                sead::ListNode n[4];   // the one before, the node, the one after, the one put in
                if (a[1] & 1) {
                    n[1].prev = &n[0];
                    n[0].next = &n[1];
                }
                if (a[1] & 2) {
                    n[1].next = &n[2];
                    n[2].prev = &n[1];
                }
                if (a[0])
                    n[1].insertFront_(&n[3]);
                else
                    n[1].erase_();
                auto at = [&](const sead::ListNode* p) { return p ? std::to_string(p - n) : std::string("-"); };
                for (const sead::ListNode& x : n)
                    r += at(x.prev) + at(x.next) + ".";
            } else if (kind == 'h') {
                sead::Thread* savedThread = threadMgr.getCurrentThread();
                if (a[2] == 1)
                    sead::ThreadMgr::setInstance(nullptr);
                else if (a[2] == 2)
                    threadMgr.setCurrentThread(nullptr);
                r = index(s, HeapMgr::findContainHeap(address(s, a[0], a[1])));
                sead::ThreadMgr::setInstance(&threadMgr);
                threadMgr.setCurrentThread(savedThread);
            } else if (kind == 'I') {
                if (s.device) {
                    r = "-";
                } else {
                    s.device = true;
                    nn::os::SetDeviceMemorySize(0x40000);
                    const int32_t before = HeapMgr::sRootHeaps.count;
                    HeapMgr::initialize(uint32_t(a[0]));
                    s.inited = true;
                    r = addRoot(s, before, 'I');
                }
            } else if (kind == 'A') {
                s.arenas.emplace_back();
                s.arenas.back().start = uint32_t(a[0]);
                s.arenas.back().size = uint32_t(a[1]);
                const int32_t before = HeapMgr::sRootHeaps.count;
                HeapMgr::initialize(&s.arenas.back());
                s.inited = true;
                r = addRoot(s, before, 'A');
            } else if (!h) {
                r = "-";
            } else if (kind == 'P') {
                const char k = s.heaps[size_t(a[0])].kind;
                if (k != 'R' && k != 'I' && k != 'A') {
                    r = "-";
                } else {
                    HeapMgr::sIndependentHeaps.pushBack(h);
                    r = ".";
                }
            } else if (kind == 'D') {
                if (inArrays(h)) {
                    r = "-";
                } else {
                    std::set<int> deadH, deadB;
                    doomed(s, {int(a[0])}, {}, true, deadH, deadB);
                    if (!h->parent)
                        s.heaps[size_t(a[0])].storageGone = true;
                    h->destroy();
                    bury(s, deadH, deadB);
                    r = ".";
                }
            } else if (kind == 'X') {
                std::vector<uint32_t> sel;
                for (IDisposer* d : elements<IDisposer>(h->disposers)) {
                    bool lock = false;
                    for (const HeapEntry& e : s.heaps)
                        if (e.alive && d == &e.heap->cs)
                            lock = true;
                    if (!lock)
                        sel.push_back(d->objectAddress3ds);
                }
                if ((a[1] >= 0 || a[2] >= 0) && sel.empty()) {
                    r = "-";
                } else {
                    const uint32_t lo = a[1] >= 0 ? sel[size_t(a[1]) % sel.size()] : 0;
                    const uint32_t hi = a[2] >= 0 ? sel[size_t(a[2]) % sel.size()] : (a[1] < 0 ? 0 : 0xFFFFFFFFu);
                    auto inRange = [&](uint32_t x) { return (lo | hi) == 0 || (lo <= x && x < hi); };
                    std::vector<int> seedsH, seedsB;
                    for (size_t i = 0; i < s.heaps.size(); ++i)
                        if (s.heaps[i].alive && s.heaps[i].heap->disposerHeap == h &&
                            inRange(s.heaps[i].heap->objectAddress3ds))
                            seedsH.push_back(int(i));
                    for (size_t i = 0; i < s.bares.size(); ++i)
                        if (s.bares[i].alive && s.bares[i].d->disposerHeap == h && inRange(s.bares[i].d->objectAddress3ds))
                            seedsB.push_back(int(i));
                    std::set<int> deadH, deadB;
                    doomed(s, seedsH, seedsB, true, deadH, deadB);
                    h->dispose_(lo, hi);
                    bury(s, deadH, deadB);
                    r = hex(lo) + "," + hex(hi);
                }
            } else if (kind == 'H') {
                r = index(s, h->findContainHeap_(address(s, a[1], a[2])));
            } else if (kind == 'M') {
                if (s.heaps[size_t(a[0])].kind == 'Z' || s.heaps[size_t(a[0])].kind == 'U') {
                    r = "-";
                } else {
                    static_cast<ExpHeap*>(h)->allocMode = uint8_t(a[1]);
                    r = ".";
                }
            } else if (kind == 'l') {
                r = "-";
                if (s.heaps[size_t(a[0])].kind == 'U' && a[1] != a[0] && alive(s, a[1]) && !s.live[size_t(a[1])].empty()) {
                    const std::vector<void*>& other = s.live[size_t(a[1])];
                    h->free(other[size_t(a[2]) % other.size()]);
                    r = ".";
                }
            } else if (kind == 'L') {
                UnitHeap* u = s.heaps[size_t(a[0])].kind == 'U' ? static_cast<UnitHeap*>(h) : nullptr;
                r = "-";
                if (u && s.live[size_t(a[0])].empty() && u->unitBytes == u->freeBytes) {
                    u->layOut(uint32_t(a[1]), a[2] != 0);
                    r = ".";
                }
            } else if (kind == 'F') {
                h->flag = uint32_t(a[1]);
                r = ".";
            } else if (kind == 'a') {
                void* p = h->tryAlloc(uint32_t(a[1]), int32_t(a[2]), 8);
                if (p) {
                    s.live[size_t(a[0])].push_back(p);
                    if (s.heaps[size_t(a[0])].kind == 'Z')
                        s.frameSizes[{int(a[0]), p}] = ((a[1] < 4 ? 4u : uint32_t(a[1])) + 3) & ~3u;
                    else if (s.heaps[size_t(a[0])].kind == 'U')
                        s.frameSizes[{int(a[0]), p}] = static_cast<UnitHeap*>(h)->unitSize;
                }
                r = hex(p ? Heap::address3ds(p) : 0);
            } else if (kind == 'f') {
                if (a[1] < 0) {
                    h->free(nullptr);
                    r = ".";
                } else {
                    const long long i = pick(a[1]);
                    if (i < 0) {
                        r = "-";
                    } else {
                        std::vector<void*>& live = s.live[size_t(a[0])];
                        h->free(live[size_t(i)]);
                        live.erase(live.begin() + i);
                        r = ".";
                    }
                }
            } else if (kind == 'b' || kind == 'r') {
                const long long i = pick(a[1]);
                if (i < 0) {
                    r = "-";
                } else {
                    void* p = s.live[size_t(a[0])][size_t(i)];
                    const BlockSize m = blockSize(s, int(a[0]), p);
                    long long newSize;
                    if (kind == 'b') {
                        newSize = m.size > a[2] ? m.size - a[2] : 0;
                    } else {
                        const long long have = (long long)m.offset + m.size;
                        if (a[2] == -1)
                            newSize = (have == 0 || have >= 0x10) ? 0 : -1;
                        else
                            newSize = a[2] <= have ? have - a[2] : -1;
                    }
                    if (newSize < 0) {
                        r = "-";
                    } else {
                        void* q = kind == 'b' ? h->resizeBack(p, uint32_t(newSize)) : h->resizeFront(p, uint32_t(newSize));
                        r = hex(q ? Heap::address3ds(q) : 0);
                    }
                }
            } else if (kind == 'x' && s.heaps[size_t(a[0])].kind != 'Z' && s.heaps[size_t(a[0])].kind != 'U' && h->size < 0xA8) {
                r = "-";
            } else if (kind == 'x') {
                std::set<int> deadH, deadB;
                doomed(s, {int(a[0])}, {}, false, deadH, deadB);
                h->freeAll();
                s.live[size_t(a[0])].clear();
                bury(s, deadH, deadB);
                r = ".";
            } else if (kind == 'g') {
                r = hex(h->getFreeSize());
            } else if (kind == 'm') {
                r = hex(h->getMaxAllocatableSize(int32_t(a[1])));
            } else if (kind == 'i') {
                r = hex(h->isInclude(uint32_t(a[1])) ? 1 : 0);
            } else if (kind == 'j') {
                // heap_run.py's adjust_overwrites
                const HeapEntry& e = s.heaps[size_t(a[0])];
                bool overwrites = false;
                if (e.kind == 'Z' && h->direction != 1 && h->start == static_cast<FrameHeap*>(h)->head &&
                    s.heaps[size_t(e.host)].kind != 'Z' && s.heaps[size_t(e.host)].kind != 'U') {
                    const uint32_t front = static_cast<FrameHeap*>(h)->tail - h->start;
                    overwrites = blockSize(s, e.host, h).size != h->size || (0 < front && front < 0x10);
                }
                r = overwrites ? "-" : hex(h->adjust());
            } else if (kind == 'k') {   // adjust with a list's own ends null (heap_run.py)
                ExpHeap* e = s.heaps[size_t(a[0])].kind == 'Z' || s.heaps[size_t(a[0])].kind == 'U' ? nullptr : static_cast<ExpHeap*>(h);
                if (!e || ((a[1] & 2) && e->useList.count > 1)) {
                    r = "-";
                } else {
                    sead::ListImpl* const lists[2] = {&e->freeList, &e->useList};
                    sead::ListNode kept[2];
                    for (int i = 0; i < 2; ++i) {
                        kept[i] = lists[i]->startEnd;
                        if (a[1] >> i & 1)
                            lists[i]->startEnd = sead::ListNode();
                    }
                    r = hex(h->adjust());
                    for (int i = 0; i < 2; ++i)
                        if (a[1] >> i & 1)
                            lists[i]->startEnd = kept[i];
                }
            } else {
                std::fprintf(stderr, "an operation the tests do not know: %s\n", word.c_str());
                return 2;
            }
            for (const sead::AllocFailedCallbackArg& c : callback.calls)
                r += " c" + index(s, c.heap) + "," + hex(c.requestSize) + "," + hex(uint32_t(c.requestAlignment)) + "," +
                     hex(c.allocSize) + "," + hex(uint32_t(c.allocAlignment));
            callback.calls.clear();
            answers.push_back(r + " | " + state(s));
        }
        for (size_t i = 0; i < answers.size(); ++i)
            std::cout << (i ? " ; " : "") << answers[i];
        std::cout << "\n";
        cleanUp(s);
    }
    return 0;
}
