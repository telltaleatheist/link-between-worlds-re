// Our side of the sead::ExpHeap tests (tests/objects/heap_run.py has the protocol): one sequence of operations per line,
// answered with each operation's result, the failed-allocation callbacks it made and every heap's state, ' ; ' between
// operations.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "game/sead/exp_heap.h"

namespace {

struct Callback : sead::AllocFailedCallback {
    std::vector<sead::AllocFailedCallbackArg> calls;
    void invoke(sead::AllocFailedCallbackArg* arg) override { calls.push_back(*arg); }
};

struct Sequence {
    std::vector<sead::ExpHeap*> heaps;
    std::vector<std::vector<void*>> live;   // per heap, the live blocks oldest first
};

std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}

std::string listState(const sead::ListImpl& list) {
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

std::string state(const Sequence& s) {
    std::string out;
    for (size_t i = 0; i < s.heaps.size(); ++i) {
        const sead::ExpHeap* h = s.heaps[i];
        if (i)
            out += " | ";
        out += hex(h->start) + ":" + hex(h->size) + ":" + hex(uint32_t(h->freeList.count)) + ":" +
               hex(uint32_t(h->useList.count)) + ":F" + listState(h->freeList) + ":U" + listState(h->useList);
    }
    return out;
}

int heapIndex(const Sequence& s, const sead::Heap* h) {
    for (size_t i = 0; i < s.heaps.size(); ++i)
        if (s.heaps[i] == h)
            return int(i);
    return -1;
}

std::vector<long long> numbers(const std::string& text) {
    std::vector<long long> out;
    std::stringstream in(text);
    std::string part;
    while (std::getline(in, part, ':'))
        out.push_back(std::strtoll(part.c_str(), nullptr, 10));
    return out;
}

}  // namespace

int main() {
    sead::ThreadMgr threadMgr;
    sead::Thread thread;
    thread.currentHeap = nullptr;
    sead::ThreadMgr::setInstance(&threadMgr);
    threadMgr.setCurrentThread(&thread);
    sead::HeapMgr mgr;
    Callback callback;
    std::string text;
    while (std::getline(std::cin, text)) {
        std::stringstream words(text);
        std::string word;
        words >> word;
        const int cb = std::atoi(word.c_str() + 3);
        Sequence s;
        thread.currentHeap = nullptr;
        std::vector<std::string> answers;
        while (words >> word) {
            const char kind = word[0];
            const std::vector<long long> a = numbers(word.substr(1));
            sead::HeapMgr::sInstance = (cb && kind != 'R' && kind != 'C') ? &mgr : nullptr;
            mgr.allocFailedCallback = cb == 2 ? &callback : nullptr;
            std::string r;
            sead::ExpHeap* h = nullptr;
            if (kind != 'R' && kind != 'C' && kind != 'T') {
                if (a[0] >= 0 && size_t(a[0]) < s.heaps.size())
                    h = s.heaps[size_t(a[0])];
            }
            auto pick = [&](long long k) -> long long {
                std::vector<void*>& live = s.live[size_t(a[0])];
                return live.empty() ? -1 : k % (long long)live.size();
            };
            if (kind == 'R') {
                sead::ExpHeap* n = sead::ExpHeap::create(uint32_t(a[0]), uint32_t(a[1]), "TestHeap", a[2] != 0);
                if (n) {
                    s.heaps.push_back(n);
                    s.live.emplace_back();
                }
                r = n ? hex(n->start) : "0";
            } else if (kind == 'C') {
                if (a[1] >= (long long)s.heaps.size()) {
                    r = "-";
                } else {
                    sead::ExpHeap* parent = a[1] >= 0 ? s.heaps[size_t(a[1])] : nullptr;
                    sead::ExpHeap* n = sead::ExpHeap::create(uint32_t(a[0]), "TestHeap", parent, int32_t(a[2]),
                                                             a[3] != 0);
                    if (n) {
                        s.heaps.push_back(n);
                        s.live.emplace_back();
                    }
                    r = n ? hex(n->start) : "0";
                }
            } else if (kind == 'T') {
                thread.currentHeap = (a[0] >= 0 && size_t(a[0]) < s.heaps.size()) ? s.heaps[size_t(a[0])] : nullptr;
                r = ".";
            } else if (!h) {
                r = "-";
            } else if (kind == 'M') {
                h->allocMode = uint8_t(a[1]);
                r = ".";
            } else if (kind == 'F') {
                h->flag = uint32_t(a[1]);
                r = ".";
            } else if (kind == 'a') {
                void* p = h->tryAlloc(uint32_t(a[1]), int32_t(a[2]), 8);
                if (p)
                    s.live[size_t(a[0])].push_back(p);
                r = hex(p ? sead::Heap::address3ds(p) : 0);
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
                    const sead::ExpHeapMemBlock* m = nullptr;
                    for (const sead::ListNode* n = h->useList.front(); n != h->useList.end(); n = n->next)
                        if (static_cast<const sead::ExpHeapMemBlock*>(n)->dataAddress() == sead::Heap::address3ds(p))
                            m = static_cast<const sead::ExpHeapMemBlock*>(n);
                    long long newSize;
                    if (kind == 'b') {
                        newSize = m->size > a[2] ? m->size - a[2] : 0;
                    } else {
                        const long long have = (long long)m->offset + m->size;
                        if (a[2] == -1)
                            newSize = (have == 0 || have >= 0x10) ? 0 : -1;
                        else
                            newSize = a[2] <= have ? have - a[2] : -1;
                    }
                    if (newSize < 0) {
                        r = "-";
                    } else {
                        void* q = kind == 'b' ? h->resizeBack(p, uint32_t(newSize)) : h->resizeFront(p, uint32_t(newSize));
                        r = hex(q ? sead::Heap::address3ds(q) : 0);
                    }
                }
            } else if (kind == 'x') {
                h->freeAll();
                s.live[size_t(a[0])].clear();
                r = ".";
            } else if (kind == 'g') {
                r = hex(h->getFreeSize());
            } else if (kind == 'm') {
                r = hex(h->getMaxAllocatableSize(int32_t(a[1])));
            } else if (kind == 'i') {
                r = hex(h->isInclude(uint32_t(a[1])) ? 1 : 0);
            } else if (kind == 'j') {
                r = hex(h->adjust());
            } else {
                std::fprintf(stderr, "an operation the tests do not know: %s\n", word.c_str());
                return 2;
            }
            for (const sead::AllocFailedCallbackArg& c : callback.calls)
                r += " c" + std::to_string(heapIndex(s, c.heap)) + "," + hex(c.requestSize) + "," +
                     hex(uint32_t(c.requestAlignment)) + "," + hex(c.allocSize) + "," + hex(uint32_t(c.allocAlignment));
            callback.calls.clear();
            answers.push_back(r + " | " + state(s));
        }
        for (size_t i = 0; i < answers.size(); ++i)
            std::cout << (i ? " ; " : "") << answers[i];
        std::cout << "\n";
        // Heaps made in a parent go first, newest first (a child is always made after its parent), then the roots.
        sead::HeapMgr::sInstance = nullptr;
        for (size_t i = s.heaps.size(); i-- > 0;) {
            sead::ExpHeap* heap = s.heaps[i];
            sead::Heap* parent = heap->parent;
            if (parent) {
                heap->~ExpHeap();
                parent->free(heap);
            } else {
                delete heap;
            }
        }
    }
    return 0;
}
