// Our side of startup_prim.py's operations (the primitive renderer), run from startup_cli.cpp.
#include "prim_ops.h"

#include <cstdio>
#include <cstdlib>
#include <set>
#include <sstream>

#include "game/graphics/primitive_renderer.h"
#include "game/sead/exp_heap.h"
#include "game/sead/safe_string.h"
#include "game/sead/task_mgr.h"
#include "prim_image.h"

namespace objtest {

namespace {

using sead::PrimitiveRenderer;
using sead::PrimitiveRendererCTR;
using prim_image::addr;

std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}

std::string print(BlockImage& image) {
    std::ostringstream out;
    image.print(out);
    return out.str();
}

sead::Heap* gHeap = nullptr;          // the heap 'primheap' made
std::vector<std::string>* gCalls = nullptr;
std::vector<uint32_t> gMade;          // the 3DS addresses of the blocks the operations made ('primdel' lists them)

std::set<void*> blocksOf(const sead::Heap* h) {
    std::set<void*> out;
    if (h)
        h->forEachBlock([](void* b, void* c) { static_cast<std::set<void*>*>(c)->insert(b); }, &out);
    return out;
}

// The bytes the RomFS gave in the calls logged from `from` on ("Rr:<size>@<position>=<result>,<count>").
uint32_t bytesRead(size_t from) {
    uint32_t n = 0;
    for (size_t i = from; i < gCalls->size(); ++i) {
        const std::string& c = (*gCalls)[i];
        if (c.compare(0, 3, "Rr:") == 0)
            n += uint32_t(std::strtoul(c.substr(c.rfind(',') + 1).c_str(), nullptr, 16));
    }
    return n;
}

}  // namespace

bool primOp(const std::string& text, sead::GameFrameworkCtr* fw, std::vector<std::string>& calls, std::string& answer,
            std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    gCalls = &calls;
    std::stringstream in(text);
    std::string op;
    in >> op;
    if (op != "primheap" && op != "primfill" && op != "primsing" && op != "primprep" && op != "primdel")
        return false;
    std::vector<std::string> words;
    for (std::string w; in >> w;)
        words.push_back(w);
    auto x = [&](size_t i) { return i < words.size() ? uint32_t(std::stoul(words[i], nullptr, 16)) : 0u; };
    sead::TaskMgr* tm = fw ? fw->taskMgr : nullptr;
    answer = "-";

    if (op == "primheap") {
        gHeap = sead::ExpHeap::create(x(0), "TestHeap", tm->heaps[0], 1, false);
        answer = hex(gHeap ? gHeap->start : 0);
        heaps.push_back(tm->heaps[0]);
        return true;
    }
    if (op == "primfill") {
        const uint32_t room = gHeap->getMaxAllocatableSize(4);
        if (room > x(0))
            sead::allocFromHeap(room - x(0), gHeap, 4, room - x(0));
        answer = hex(gHeap->getMaxAllocatableSize(4));
        heaps.push_back(tm->heaps[0]);
        return true;
    }
    if (op == "primsing") {
        const bool had = PrimitiveRenderer::sInstance != nullptr;
        PrimitiveRenderer* r;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            r = PrimitiveRenderer::createInstance(x(0) ? gHeap : nullptr);
        }
        answer = hex(addr(r));
        BlockImage image;
        if (r && !had) {
            prim_image::renderer(image, *r);
            gMade.push_back(addr(r));
        }
        prim_image::instanceWords(image);
        blocks = print(image);
        heaps.push_back(tm->heaps[0]);
        return true;
    }
    if (op == "primprep") {
        PrimitiveRenderer* r = PrimitiveRenderer::sInstance;
        if (!r)
            return true;
        static const char* const kPaths[2] = {"World/Shader/primitive_renderer_ctr.bsm",
                                              "World/Shader/no_such_renderer.bsm"};
        const char* path = words.size() > 1 && words[1] == "m" ? kPaths[1] : kPaths[0];
        const std::set<void*> before = blocksOf(gHeap);
        const size_t logged = calls.size();
        const bool tablesBefore = sead::PrimitiveRendererUtil::sQuadGuard != 0;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            r->prepare(x(0) ? gHeap : nullptr, sead::SafeString(path));
        }
        answer = hex(addr(r->impl));
        BlockImage image;
        image.at(addr(r) + 0x20).u32(0, addr(r->impl));
        const PrimitiveRendererCTR& c = *r->impl;
        prim_image::implementation(image, c);
        prim_image::meshTables(image, !tablesBefore);
        // The file's bytes: the one new block that is none of the implementation's.
        std::set<const void*> own = {r->impl, c.shapes.commands, c.lines.commands};
        for (const sead::PrimitiveMesh* m = c.meshes; m != c.meshes + 7; ++m)
            own.insert({m->positions, m->texCoords, m->colorRates, m->index.indices});
        for (const sead::PrimitiveMesh* m = c.moreMeshes; m != c.moreMeshes + 2; ++m)
            own.insert({m->positions, m->texCoords, m->colorRates, m->index.indices});
        for (const sead::IndexStream& s : c.indexStreams)
            own.insert(s.indices);
        const std::set<void*> after = blocksOf(gHeap);
        for (void* b : after) {
            if (before.count(b))
                continue;
            gMade.push_back(addr(b));
            if (!own.count(b))
                image.block(b).bytes(0, b, bytesRead(logged));
        }
        blocks = print(image);
        heaps.push_back(tm->heaps[0]);
        return true;
    }
    if (op == "primdel") {
        PrimitiveRenderer* r = PrimitiveRenderer::sInstance;
        if (!PrimitiveRenderer::sSingletonDisposer_)
            return true;
        const uint32_t at = addr(r);
        PrimitiveRenderer::sSingletonDisposer_->~SingletonDisposer();   // 0x00495030
        BlockImage image;
        for (uint32_t b : gMade)
            image.at(b);
        if (at) {
            prim_image::destroyedDisposer(image.at(at));
            prim_image::destroyedDisposer(image.at(at).sub(0x10));
        }
        prim_image::instanceWords(image);
        blocks = print(image);
        heaps.push_back(tm->heaps[0]);
        return true;
    }
    return false;
}

}  // namespace objtest
