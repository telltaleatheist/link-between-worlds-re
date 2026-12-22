// The singleton at 0x0070B898 (object_0070b898.h), decompiled by hand.
#include "game/common/object_0070b898.h"

#include <cstring>
#include <new>

#include "game/app/resource_root.h"
#include "game/common/not_ported.h"
#include "game/layout/layout_resource.h"
#include "game/sead/heap.h"
#include "game/sead/safe_string.h"

namespace albw {

Object70B898* Object70B898::sInstance;
sead::SingletonDisposer<Object70B898>* Object70B898::sSingletonDisposer_;
int32_t Object70B898::sWords8A0[2] = {-1, -1};
uint32_t Object70B898::sWords8A8[2] = {0, 0};
void (*Object70B898::sLoadArchive)(Object70B898&, int32_t, sead::Heap*) = [](Object70B898& o, int32_t i,
                                                                            sead::Heap* heap) {
    o.loadArchive(i, heap);
};

const char* const kLayoutArchives[17] = {"Lyt_Boot",   "Lyt_Collect", "Lyt_Common",  "Lyt_Dark",   "Lyt_Demo",
                                         "Lyt_Dungeon", "Lyt_Ending",  "Lyt_Field",   "Lyt_Game",   "Lyt_Light",
                                         "Lyt_Menu",    "Lyt_Versus",  "Lyt_Obaba",   "Lyt_PowerUp", "Lyt_Rental",
                                         "Lyt_Stadium", ""};

namespace {

constexpr const char* kArc = "arc";                                              // 0x00503B9C
constexpr const char* kShaderPath = "Shader/nwfont2_RectDrawerShader.shbin";   // 0x00503BB0
constexpr const char* kWorld = "World";                                          // 0x0069C62C
constexpr const char* kArchive = "/Archive";                                     // 0x00503E3C
constexpr const char* kArcFormat = "%s.arc";                                     // 0x00503E48

}  // namespace

// 0x00503BE4
Object70B898* Object70B898::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Object70B898));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        Object70B898* o = new (block) Object70B898(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &o->singletonDisposer;
        sInstance = o;
    }
    return sInstance;
}

void Object70B898::deleteSingleton_() { notPorted(0x00503C48); }

// 0x003FE194 (the base's vtable), then 0x00503E60 to 0x00503EC0. The ring's buffer is set only when its address is not
// 0 (sead's RingBuffer::setBuffer, inlined); it never is.
Ring0070B898::Ring0070B898() : ringBuffer(ring), ringSize(kEntries) {
    for (sead::NamedResource*& e : entries)
        e = nullptr;
}

// 0x006892D0: the block cleared (0x0010E1C0), then the resource made in it (layout_resource.h).
sead::LoadedResource* Factory0070B898::newResource_(sead::Heap* heap, int32_t alignment) {
    void* block = sead::allocFromHeap(LayoutArchiveResource::k3dsSize, heap, alignment, sizeof(LayoutArchiveResource));
    if (!block)
        return nullptr;
    std::memset(block, 0, sizeof(LayoutArchiveResource));
    return new (block) LayoutArchiveResource;
}

// 0x00503E54: the ring (+0x54), the pair (0x003FE044 at +0xF0), the factory at +0x120 (its node, then 0x0010CE7C: it
// joins the heap holding it; its extension empty) and the interface at +0x16C.
Object70B898::Object70B898(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds), factory(address3ds + 0x120) {}

// 0x00503A8C
void Object70B898::setUp() {
    if (!sead::ResourceMgr::sInstance)   // FIX (A)
        originalFaults(0x0048B8CC, "no resource manager: the factory registered with null");
    sead::ResourceMgr::sInstance->registerFactory(&factory, sead::SafeString(kArc));   // 0x0048B8B8
    font::setAllocators(&allocator, &allocator);                                       // 0x003FD6D8

    sead::ResourceLoadArg arg;
    arg.path = sead::SafeString(kShaderPath);
    arg.alignment = 0x20;
    arg.archiveName = sead::SafeString(kWorld);
    arg.b34 = 7;
    arg.b35 = 0;
    arg.b36 = 0xC;
    arg.b37 = 1;
    arg.b38 = 1;
    if (!ResourceRoot::sInstance)   // FIX (A)
        originalFaults(0x001E1F8C, "no resource root: its load reads its slot through null");
    const sead::NamedResource* const file = ResourceRoot::sInstance->load(arg);   // 0x001E1EDC
    if (!file)   // FIX (A)
        originalFaults(0x00503B48, "no font drawer shader: its bytes read through null");
    rectDrawer.setUp(file->data, file->dataSize);   // 0x003FDFF4

    for (sead::NamedResource*& a : archives)
        a = nullptr;
    sLoadArchive(*this, 2, nullptr);   // 0x00503CA4
}

// 0x00503CA4. FIX (A): an index past the 17 names reads past their table (the next words are 0: the original reads its
// name through null).
void Object70B898::loadArchive(int32_t index, sead::Heap* heap) {
    if (uint32_t(index) >= Ring0070B898::kEntries)
        originalFaults(0x00503CC4, "a layout archive past the 17 names: its name read through null");
    sead::NamedResource*& slot = archives[index];
    const char* const name = kLayoutArchives[index];
    if (name[0] == 0) {
        slot = archives[2];
        return;
    }
    sead::ResourceLoadArg arg;
    const sead::FormatFixedSafeString<128> path(kArcFormat, name);   // 0x00689578
    arg.path = sead::SafeString(path.cstr());
    arg.alignment = 0x80;
    arg.loadAlignment = 0x80;
    arg.factory = &factory;
    arg.archiveName = sead::SafeString(kArchive);
    arg.b34 = 7;
    arg.b35 = 0xFF;
    arg.b36 = 0xC;
    arg.b37 = 1;
    arg.b38 = 1;
    if (heap) {
        arg.heap = heap;
        arg.heap2 = heap;
    }
    if (!ResourceRoot::sInstance)   // FIX (A)
        originalFaults(0x001E1F8C, "no resource root: its load reads its slot through null");
    slot = ResourceRoot::sInstance->load(arg);   // 0x001E1EDC
    ring.entries[index] = slot;
    if (ring.ringCount < ring.ringSize) {
        int32_t at = ring.ringCount + ring.ringHead;
        ++ring.ringCount;
        if (at >= ring.ringSize)
            at -= ring.ringSize;
        ring.ringBuffer[at] = index;
    }
}

// 0x00503970
void Object70B898::dropArchive(Object70B898* self, uint32_t index) {
    if (index == 2)
        return;
    if (!self)
        originalFaults(0x00503984, "no object at 0x0070B898: its archives read through null");
    sead::NamedResource*& archive = self->archives[index < uint32_t(Ring0070B898::kEntries) ? index : 0];
    if (!archive)
        return;
    Ring0070B898& r = self->ring;
    if (index < uint32_t(Ring0070B898::kEntries))
        r.entries[index] = nullptr;
    const auto place = [&r](int32_t i) -> int32_t& {
        i += r.ringHead;
        return r.ringBuffer[r.ringSize <= i ? i - r.ringSize : i];
    };
    for (int32_t i = 0; i < r.ringCount; ++i)
        if (uint32_t(place(i)) == index) {
            for (; i < r.ringCount - 1; ++i)
                place(i) = place(i + 1);
            --r.ringCount;
            break;
        }
    archive = nullptr;
}

nw::lyt::ResourceAccessor* Ring0070B898::entryAccessor(int32_t i, uint32_t reader) const {
    int32_t at = ringHead + i;
    if (ringSize <= at)
        at -= ringSize;
    const int32_t index = ringBuffer[at];
    if (uint32_t(index) >= uint32_t(kEntries))
        originalFaults(reader, "a layout archive index past the ring's 17 entries");
    auto* const archive = dynamic_cast<LayoutArchiveResource*>(entries[index]);
    if (!archive)
        originalFaults(reader, "a layout archive asked of that was never loaded");
    return &archive->accessor;
}

// 0x00359344
nw::lyt::ResPtr Ring0070B898::getResourcePtr(uint32_t type, const char* name, uint32_t* size, uint32_t reader) {
    for (int32_t i = 0; ringCount > i; ++i) {
        const nw::lyt::ResPtr r = entryAccessor(i, 0x003593A4)->getResourcePtr(type, name, size, reader);   // +0x0C
        if (r)
            return r;
    }
    return {};
}

// 0x003593D4
const nw::font::Font* Ring0070B898::getFont(const char* name, const char* nameEnd) {
    for (int32_t i = 0; ringCount > i; ++i)
        if (const nw::font::Font* f = entryAccessor(i, 0x00359424)->getFont(name, nameEnd))   // slot +0x10
            return f;
    return nullptr;
}

// 0x003592C4
const nw::lyt::TexInfo* Ring0070B898::getTexture(const char* name, const char* nameEnd) {
    for (int32_t i = 0; ringCount > i; ++i)
        if (const nw::lyt::TexInfo* t = entryAccessor(i, 0x00359318)->getTexture(name, nameEnd))   // slot +0x14
            return t;
    return nullptr;
}

// 0x0058FAA0, falling into 0x0058FAAC
void* Allocator0070B898::alloc(uint32_t size, uint32_t alignment, std::size_t hostSize) {
    return sead::tryAllocFromCurrentHeap(size, int32_t(alignment), hostSize);
}

// 0x00503BDC
void Allocator0070B898::free(void* block) { sead::freeBlock(block); }   // 0x0058FA5C

}  // namespace albw
