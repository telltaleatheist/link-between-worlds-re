// The render task's manager (render_mgr.h), decompiled by hand.
#include "game/graphics/render_mgr.h"

#include "game/graphics/bch_animation.h"
#include "game/graphics/bch_model.h"

#include <cstring>
#include <new>

#include "game/app/resource_root.h"
#include "game/common/not_ported.h"
#include "game/common/world_objects.h"
#include "game/graphics/display.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/gx_allocator.h"
#include "game/graphics/holder_2330f8.h"
#include "game/sdk/gr_render_parts.h"
#include "game/sdk/gr_texture.h"
#include "game/sdk/gx.h"
#include "game/sead/heap.h"
#include "platform/ctr/le_bytes.h"
#include "platform/gfx/record/draw_record.h"

namespace albw {
namespace display {

RenderMgr* RenderMgr::sInstance;
sead::SingletonDisposer<RenderMgr>* RenderMgr::sSingletonDisposer_;

uint8_t gLoadFlag = 1;   // 0x0070BC20
uint8_t gLoadByte37 = 0;   // 0x0070BC21
BchResource* gModelFallback = nullptr;   // 0x0070BC24
const char* gLoadingName = "";

namespace {

constexpr uint32_t kRecordBytes = 28;
const char kShaderPath[] = "Shader/nwh3d_DefaultShader.bch";   // 0x00505218
const char kLutPath[] = "LUT/common_lut.bch";                  // 0x00505248
const char kNoPath[] = "";                                      // 0x006C57E0
const char kWorld[] = "World";                                  // 0x0069C720

}  // namespace

BchResourceFactory::~BchResourceFactory() { notPorted(0x0068941C); }
CtpkResourceFactory::~CtpkResourceFactory() { notPorted(0x006894CC); }

// 0x00234700
BchResource::BchResource(uint32_t address3ds)
    : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds + kDisposerAt) {}

// 0x002347C8, its own part (sead::LoadedResource::destroy has the rest): the prepared file let go of when the last
// load's +0x37 was set (its answer not used).
BchResource::~BchResource() {
    if (m11D)
        releaseBch(h3d);   // 0x003FD0C8
}

void BchResource::letGo() { releaseBch(h3d); }

namespace {

using albw_ctr::le32;
using albw_ctr::le16;

BchPlace hostPlace(uint8_t* p) {
    BchPlace place;
    place.host = p;
    place.address3ds = p ? sead::Heap::address3dsOf(p) : 0;
    return place;
}

BchPlace vramPlace(uint32_t address) {
    BchPlace place;
    place.address3ds = address;
    return place;
}

// A block of `size` bytes from the heap's slot +0x18 (sead::Heap::tryAlloc), unset when there is none.
BchPlace heapBlock(sead::Heap* heap, uint32_t size, int32_t alignment) {
    return hostPlace(static_cast<uint8_t*>(heap->tryAlloc(size, alignment, size)));
}

}  // namespace

// 0x00233F4C. The original reads the header's words with the file's offsets (+0x08 to +0x1C) and sizes (+0x20 to
// +0x3C) at once; a file shorter than that is read past (FIX (A), docs/fixes.md).
void BchResource::create_(uint8_t* bytes, uint32_t size, sead::Heap* heap) {
    place_(bytes, size, heap);
    setUpBch(h3d, bytes, size, sections);
    tellData_();
    bindModels();   // it stops unless the file was prepared, so h3d, its header and its contents are there after it
    sendParts_();
    const uint8_t* const header = h3d->header;
    // 0x002344F8: an array for the models' objects and one for the animations' (the contents' +0x64, +0x70 and +0x7C
    // added up), then each one's object. FIX (A): contents too short for the counts are read past (docs/fixes.md).
    const uint8_t* const contents = h3d->contents.host;
    if (le32(header + 0x20) < 0x7E)
        originalFaults(0x00234500, "contents ending before their animations' counts: read past them");
    const uint32_t modelCount = le16(contents + 4);
    const uint32_t skeletal = le16(contents + 0x64), material = le16(contents + 0x70);
    const uint32_t animationCount = skeletal + material + uint32_t(le16(contents + 0x7C));
    if (modelCount)
        models.allocBuffer(int32_t(modelCount), heap, 4);   // 0x0010B380
    if (animationCount)
        animations.allocBuffer(int32_t(animationCount), heap, 4);
    BchModel* first = nullptr;   // the first model's object, which each animation is bound to
    for (uint32_t i = 0; i < modelCount; ++i) {
        // FIX (A): no room for the object: the original reads the model into address 0 (docs/fixes.md).
        BchModel* const model = game_new_in<BchModel>(heap, 4);   // 0x0010CF28, 0x0016E460
        const BchRef record = bchTarget(*h3d, bchEntryAt(*h3d, 0, i, 0x00234598), 0x0023459C).ref;
        if (!model)
            originalFaults(0x0016DAEC, "no room for a model's object: the model read into address 0");
        model->load(heap, this, h3d, record);   // 0x0016DAD0
        if (models.ptrNum < models.ptrNumMax)
            models.ptrs[models.ptrNum++] = model;
        if (!first)
            first = model;
    }
    // 0x002345E8: each animation, from the skeletal ones' list (+0x60), then the material ones' (+0x6C), then the
    // visibility ones' (+0x78).
    for (uint32_t i = 0; i < animationCount; ++i) {
        const BchRef entry = i < skeletal ? bchEntryAt(*h3d, 0x60, i, 0x00234604)
                             : i < skeletal + material ? bchEntryAt(*h3d, 0x6C, i - skeletal, 0x00234640)
                                                       : bchEntryAt(*h3d, 0x78, i - skeletal - material, 0x00234664);
        BchAnimation* const animation = game_new_in<BchAnimation>(heap, 4);   // 0x0010CF28, 0x00133984
        // FIX (A): no room for the object: the original binds the animation at address 0 (docs/fixes.md).
        if (!animation)
            originalFaults(0x00133628, "no room for an animation's object: its record stored at address 0");
        animation->bind(heap, first, h3d, bchTarget(*h3d, entry, 0x0013362C).ref);   // 0x00133600
        if (animations.ptrNum < animations.ptrNumMax)
            animations.ptrs[animations.ptrNum++] = animation;
    }
}

const BchResource::Faults BchResource::kCreateFaults = {0x00233FBC, 0x0023400C, 0x00234438, 0x0023443C,
                                                        0x0023439C, 0x002343C0, 0x002343C4, 0x002343EC};
const BchResource::Faults BchResource::kLeaveFaults = {0x00233924, 0x00233978, 0x00233DB8, 0x00233DBC,
                                                       0x00233D1C, 0x00233D40, 0x00233D44, 0x00233D6C};

void BchResource::tellData_() const {
    if (!h3d->header)
        return;
    const auto part = [](const BchPlace& read, const BchPlace& placed, uint32_t size) {
        const uint8_t* const bytes = (read.isSet() ? read : placed).host;
        if (bytes && placed.address3ds)
            albw_gfx::record::tell_changed(bytes, nn::gx::virtualToPhysical(placed.address3ds), size);
    };
    part(dataRead, sections[kBchData], le32(h3d->header + 0x2C));
    part(dataExtRead, sections[kBchDataExt], le32(h3d->header + 0x30));
}

// Each part that has a size and both places: the commands, the data, its extension and block B (from its heap block), under
// the display state's lock.
void BchResource::sendParts_() {
    if (!moved)
        return;
    const uint8_t* const header = h3d->header;
    DisplayState* state = DisplayState::sInstance;
    if (!state)
        originalFaults(0x0010E0E8, "no display state: its lock is taken through null");
    state->acquire();   // 0x0010E0E0
    const struct {
        uint32_t size;
        const BchPlace& from;
        const BchPlace& to;
    } parts[] = {{le32(header + 0x28), sections[kBchCommandsRead], sections[kBchCommands]},
                 {le32(header + 0x2C), dataRead, sections[kBchData]},
                 {le32(header + 0x30), dataExtRead, sections[kBchDataExt]},
                 {le32(header + 0x3C), sections[kBchBlockBHeap], sections[kBchBlockB]}};
    for (const auto& part : parts)
        if (part.size && part.from.address3ds && part.to.address3ds)
            gpu::appendCopy(part.from.address3ds, part.to.address3ds, part.size);   // 0x005FF314
    state->release();   // 0x0010E15C
}

// 0x0023437C. FIX (A): no render manager, or none of its files, is read through null (docs/fixes.md).
void BchResource::bindModels_(const Faults& at) {
    for (uint32_t i = 0;; ++i) {
        // the count read again each time (0x00234434, 0x00233DB4)
        if (!h3d)
            originalFaults(at.h3d, "no prepared file: its contents are read through null");
        const uint8_t* const contents = h3d->contents.host;
        if (!contents)
            originalFaults(at.contents, "a file whose prepare failed: its model count is read through null contents");
        if (le32(h3d->header + 0x20) < 6)   // FIX (A): contents too short to hold the count (docs/fixes.md)
            originalFaults(at.contents, "a file whose contents end before their model count: read past them");
        if (i >= uint32_t(le16(contents + 4)))
            return;
        const BchRef model = bchEntryAt(*h3d, 0, i, at.entry);
        const BchPlace& read = sections[kBchCommandsRead];
        const BchPlace& commands = sections[kBchCommands];
        if (int32_t(bindMaterials(*h3d, model, h3d, read, commands)) >= 0)
            continue;
        RenderMgr* const mgr = RenderMgr::sInstance;
        if (!mgr)
            originalFaults(at.mgr, "no render manager: its default shader is read through null");
        BchResource* const shader = dynamic_cast<BchResource*>(mgr->shader);
        if (!shader)
            originalFaults(at.shader, "no default shader: its prepared file is read through null");
        if (int32_t(bindMaterials(*h3d, model, shader->h3d, read, commands)) >= 0)
            continue;
        BchResource* const lut = dynamic_cast<BchResource*>(mgr->lut);
        if (!lut)
            originalFaults(at.lut, "no LUT file: its prepared file is read through null");
        if (int32_t(bindMaterials(*h3d, model, lut->h3d, read, commands)) >= 0)
            continue;
        BchResource* last = gModelFallback;
        if (!last) {
            const Object0070C8E0* const map = Object0070C8E0::sInstance;
            if (!map)
                continue;
            last = map->bch7728;
        }
        if (!last)
            continue;
        fallback = last;
        bindMaterials(*h3d, model, last->h3d, read, commands);
    }
}

void BchResource::place_(uint8_t* bytes, uint32_t size, sead::Heap* heap) {
    m11D = gLoadByte37;
    void* block = sead::allocFromHeap(H3dResource::k3dsSize, heap, 4, sizeof(H3dResource));
    h3d = block ? new (block) H3dResource() : nullptr;
    fallback = nullptr;
    placeParts_(bytes, size, heap, kCreateFaults);
}

void BchResource::placeParts_(uint8_t* bytes, uint32_t size, sead::Heap* heap, const Faults& faults) {
    if (size < 0x40)
        originalFaults(faults.header, "a .bch file shorter than its header's offsets and sizes: read past its end");
    const uint32_t bytes3ds = sead::Heap::address3dsOf(bytes);
    for (uint32_t i = 0; i < 6; ++i) {
        sections[i] = BchPlace();
        if (le32(bytes + 0x20 + 4 * i)) {
            const uint32_t offset = le32(bytes + 8 + 4 * i);
            sections[i].host = bytes + offset;
            sections[i].address3ds = bytes3ds + offset;
        }
    }
    sections[kBchBlockA] = BchPlace();
    sections[kBchBlockB] = BchPlace();
    sectionsSet = true;
    GxAllocator* const gx = GxAllocator::sInstance;   // 0x0070BB50
    dataRead = dataExtRead = commandsRead = BchPlace();
    moved = 0;
    if (!heap)
        originalFaults(faults.heap, "no heap for the load: its vtable is read through null");
    auto roomInEither = [gx](uint32_t n, int32_t alignment) {
        if (!gx)
            originalFaults(0x00529754, "no graphics allocator: its regions are read through null");
        return gx->hasVramRoom(n, alignment);
    };
    sections[kBchBlockA] = heapBlock(heap, le32(bytes + 0x38), 4);
    const uint32_t blockBSize = le32(bytes + 0x3C);
    sections[kBchBlockBHeap] = heapBlock(heap, blockBSize, 0x10);
    if (gLoadFlag && blockBSize && roomInEither(blockBSize, 0x10)) {
        sections[kBchBlockB] = vramPlace(gx->allocateVram(blockBSize, 0x10, 2));
        if (sections[kBchBlockBHeap].isSet() && sections[kBchBlockB].isSet())
            moved = 1;
    } else {
        sections[kBchBlockB] = sections[kBchBlockBHeap];
        sections[kBchBlockBHeap] = BchPlace();
    }
    if (gLoadFlag) {
        const uint32_t commandsSize = le32(bytes + 0x28);
        if (commandsSize && roomInEither(commandsSize, 0x10)) {
            sections[kBchCommandsRead] = sections[kBchCommands];
            commandsRead = sections[kBchCommands];
            sections[kBchCommands] = vramPlace(gx->allocateVram(commandsSize, 0x10, 2));
            if (sections[kBchCommandsRead].isSet() && sections[kBchCommands].isSet())
                moved = 1;
        }
    }
    if (gLoadFlag) {
        // The data goes to VRAM when there is room; its extension then to the other bank if it can, else the same.
        const uint32_t dataSize = le32(bytes + 0x2C);
        bool dataMoved = false;
        bool dataInA = false;
        if (dataSize && sections[kBchData].isSet() && roomInEither(dataSize, 0x80)) {
            dataRead = sections[kBchData];
            sections[kBchData] = vramPlace(gx->allocateVram(dataSize, 0x80, 2));
            if (sections[kBchData].isSet()) {
                dataMoved = true;
                static const uint32_t bankAStart = bankStart(0x20000);              // 0x00725F10
                static const uint32_t bankAEnd = nn::gx::vramAreaEnd(0x20000);       // 0x00725F08
                const uint32_t at = sections[kBchData].address3ds;
                dataInA = bankAStart <= at && at <= bankAEnd;
                moved = 1;
            }
        }
        const uint32_t extSize = le32(bytes + 0x30);
        if (extSize) {
            bool room = false;
            bool toA = false;
            bool either = false;
            if (dataMoved) {
                if (dataInA) {
                    room = gx->hasVramRoomB(extSize, 0x80);
                    if (!room && gx->hasVramRoomA(extSize, 0x80))
                        room = toA = true;
                } else if (gx->hasVramRoomA(extSize, 0x80)) {
                    room = toA = true;
                } else {
                    room = gx->hasVramRoomB(extSize, 0x80);
                }
            } else {
                room = roomInEither(extSize, 0x80);
                either = true;
            }
            if (sections[kBchDataExt].isSet() && room) {
                dataExtRead = sections[kBchDataExt];
                const uint32_t at = either ? gx->allocateVram(extSize, 0x80, 2)
                                           : gx->allocate(toA ? 0x20000 : 0x30000, 0x101, 0, extSize);
                sections[kBchDataExt] = vramPlace(at);
                if (at)
                    moved = 1;
            }
        }
    }
}

// 0x0023387C. With the last load's flag 0 no part goes to VRAM, so nothing is sent there. FIX (A): a file that can't be
// prepared again has the original bind its models through words that are numbers again (docs/fixes.md).
void BchResource::leaveVram(sead::Heap* heap) {
    if (!moved)
        return;
    Holder2330F8* const holder = Holder2330F8::sInstance;
    if (!holder)
        originalFaults(0x0010C0CC, "no render holder: its lock (+0xB8CC) is taken through null");
    holder->lockA.lock();
    letGo();   // slot +0x20
    {
        sead::ScopedCurrentHeapSetter current(heap);
        gLoadFlag = 0;
        gModelFallback = fallback;
        gLoadingName = name.cstr();
        placeParts_(data, dataSize, heap, kLeaveFaults);
        setUpBch(h3d, data, dataSize, sections);
        tellData_();
        if (h3d->header)
            bindModels_(kLeaveFaults);
        else if (le16(h3d->contents.host + 4))
            originalFaults(kLeaveFaults.entry, "a file let go of and not prepared again: its models' list is an offset");
        sendParts_();
        gLoadingName = "";
        for (int32_t i = 0; i < models.ptrNum; ++i)
            static_cast<BchModel*>(models.ptrs[i])->takeTextures(heap);
        gModelFallback = nullptr;
    }
    holder->lockA.unlock();
}

namespace {

// A .ctpk file's bytes from `at`, `n` of them. FIX (A): the original reads them wherever they are; past the file the
// PC has nothing of them (docs/fixes.md).
const uint8_t* ctpkBytes(const uint8_t* ctpk, uint32_t size, uint32_t at, uint32_t n, uint32_t faultAt) {
    if (uint64_t(at) + n > size)
        originalFaults(faultAt, "bytes of a .ctpk file past its end");
    return ctpk + at;
}

// 0x0011E668: the file's textures (its +0x06), 0 for no file.
int32_t ctpkCount(const uint8_t* ctpk, uint32_t size) {
    return ctpk ? albw_ctr::le16(ctpkBytes(ctpk, size, 6, 2, 0x0011E66C)) : 0;
}

// What 0x0011E5E0 copies of a texture's 0x20-byte entry (at +0x20 + 0x20 * index) that 0x0023480C reads: its format
// (+0x0C), width (+0x10) and height (+0x12).
struct CtpkInfo {
    uint32_t format = 0;
    uint16_t width = 0;
    uint16_t height = 0;
};

// 0x0011E5E0: entry `index` copied, false (nothing copied) for no file or an index outside its count.
bool ctpkInfo(CtpkInfo& out, const uint8_t* ctpk, uint32_t size, int32_t index) {
    if (!ctpk || index < 0 || int32_t(albw_ctr::le16(ctpkBytes(ctpk, size, 6, 2, 0x0011E5F0))) <= index)
        return false;
    const uint8_t* const e = ctpkBytes(ctpk, size, 0x20 + 0x20 * uint32_t(index), 0x20, 0x0011E608);
    out.format = albw_ctr::le32(e + 0x0C);
    out.width = albw_ctr::le16(e + 0x10);
    out.height = albw_ctr::le16(e + 0x12);
    return true;
}

// sead's Buffer::operator[] as 0x0023480C inlines it: the first element when the index is past the count.
template <class T>
T* at(T* data, int32_t count, uint32_t i) {
    return uint32_t(count) > i ? data + i : data;
}

}  // namespace

// 0x0011E4B4
uint32_t ctpkTextureImage(int32_t* levels, uint32_t* sizes, const uint8_t* ctpk, uint32_t size, uint32_t ctpk3ds,
                          int32_t index) {
    if (!levels || !sizes || !ctpk || index < 0)
        return 0;
    if (int32_t(albw_ctr::le16(ctpkBytes(ctpk, size, 6, 2, 0x0011E4CC))) <= index)
        return 0;
    const uint32_t entry = 0x20 + 0x20 * uint32_t(index);
    const uint8_t* const e = ctpkBytes(ctpk, size, entry, 0x20, 0x0011E4E4);
    const uint32_t from = albw_ctr::le32(e + 0x18);
    const int32_t n = e[0x14];
    *levels = n;
    if (n > 0) {
        // FIX (A): past 20 levels the original's copy runs on over its caller's frame (docs/fixes.md).
        if (n > kCtpkLevelRoom)
            originalFaults(0x0011E52C, "a .ctpk texture of more than 20 levels: their sizes copied over the stack");
        const uint8_t* const w = ctpkBytes(ctpk, size, 4 * from, 4 * uint32_t(n), 0x0011E50C);
        for (int32_t k = 0; k < n; ++k)
            sizes[k] = albw_ctr::le32(w + 4 * k);
    }
    return ctpk3ds + albw_ctr::le32(ctpkBytes(ctpk, size, 8, 4, 0x0011E538)) + albw_ctr::le32(e + 8);
}

// 0x0023480C
void CtpkResource::create_(uint8_t* bytes, uint32_t size, sead::Heap* heap) {
    const int32_t count = ctpkCount(bytes, size);
    // The two arrays: operator new[] from the load's heap (0x0010CEE0), each made by the array constructor
    // (0x00100118) with 0x00103D1C and 0x003CD3DC.
    if (count > 0) {
        void* const block = sead::allocFromHeap(uint32_t(count) * CtpkCommands::k3dsSize, heap, 4,
                                                std::size_t(count) * sizeof(CtpkCommands));
        if (block) {
            CtpkCommands* const c = static_cast<CtpkCommands*>(block);
            for (int32_t i = 0; i < count; ++i)
                new (c + i) CtpkCommands();
            commands = c;
            commandCount = count;
        }
    }
    if (count > 0) {
        void* const block = sead::allocFromHeap(uint32_t(count) * 0xA8, heap, 4,
                                                std::size_t(count) * sizeof(nn::gr::UnitSet));
        if (block) {
            nn::gr::UnitSet* const t = static_cast<nn::gr::UnitSet*>(block);
            for (int32_t i = 0; i < count; ++i)
                new (t + i) nn::gr::UnitSet();
            textures = t;
            textureCount = count;
        }
    }
    const uint32_t file3ds = bytes ? sead::Heap::address3dsOf(bytes) : 0;
    for (int32_t i = 0; i < count; ++i) {
        nn::gr::UnitSet* const set = at(textures, textureCount, uint32_t(i));
        // The index goes to both readers as a halfword made signed; past 0x7FFF they answer nothing, and the
        // original goes on with its frame's leftovers. FIX (A): ours stops there (docs/fixes.md).
        if (i > 0x7FFF)
            originalFaults(0x002348E0, "a .ctpk file of more than 0x7FFF textures: the stack's leftovers read");
        CtpkInfo info;
        ctpkInfo(info, bytes, size, i);
        int32_t levels = 0;
        uint32_t sizes[kCtpkLevelRoom];
        const uint32_t image = ctpkTextureImage(&levels, sizes, bytes, size, file3ds, i);
        CtpkCommands* const c = at(commands, commandCount, uint32_t(i));
        void* const words = sead::allocFromHeap(0x100, heap, 4, 0x100);
        if (words) {
            // FIX (A): with no commands array the original writes through null (docs/fixes.md).
            if (!c)
                originalFaults(0x0023494C, "no room for a .ctpk resource's commands: written through null");
            c->words = static_cast<uint32_t*>(words);
            c->max = 0x40;
            c->num = 0;
        }
        // FIX (A): with no texture units the original writes through null.
        if (!set)
            originalFaults(0x00234958, "no room for a .ctpk resource's texture units: written through null");
        nn::gr::Unit& u = set->first.unit;
        set->first.kind = 0;
        u.m00 = nn::gx::virtualToPhysical(image);   // 0x001139F8
        u.m04 = info.width;
        u.m06 = info.height;
        u.m0A = 0;
        u.m09 = 0;
        u.m08 = uint8_t(info.format);
        if (levels > 1) {
            u.m0C = 3;
            u.m0B = 1;
            u.m14[0] = 0;
            u.m14[1] = uint8_t(levels);
        }
        // FIX (A): with no commands array the original reads the words' place through null.
        if (!c)
            originalFaults(0x002349C8, "no room for a .ctpk resource's commands: read through null");
        // FIX (A): with no room for the words the original's command writer writes through null.
        if (!c->words)
            originalFaults(0x00563230, "no room for a .ctpk texture's commands: written through null");
        albw_gfx::record::tell_list_begins();
        const uint32_t* const end = nn::gr::writeTextureCommands(*set, c->words, true);   // 0x00563710
        albw_gfx::record::tell_list_ends(sead::Heap::address3dsOf(c->words));
        const uint32_t written = uint32_t(end - c->words);
        if (uint32_t(c->max) >= written)
            c->num = int32_t(written);
    }
}

// 0x006893EC
sead::LoadedResource* BchResourceFactory::newResource_(sead::Heap* heap, int32_t alignment) {
    void* block = sead::allocFromHeap(BchResource::k3dsSize, heap, alignment, sizeof(BchResource));
    return block ? new (block) BchResource(sead::Heap::address3ds(block)) : nullptr;
}

// 0x00689420: the block cleared (0x00110490), then the resource built in it. The clear is kept: the name's buffer
// is not value-initialized by its constructor (only its first and last bytes are set), so the rest of it is 0 as on
// the 3DS only through the clear.
sead::LoadedResource* CtpkResourceFactory::newResource_(sead::Heap* heap, int32_t alignment) {
    void* block = sead::allocFromHeap(CtpkResource::k3dsSize, heap, alignment, sizeof(CtpkResource));
    if (!block)
        return nullptr;
    std::memset(block, 0, sizeof(CtpkResource));
    return new (block) CtpkResource;
}

// 0x005FF938
void CommandList::init(uint32_t size_, void* commands_, uint32_t capacity, void* records_) {
    *this = CommandList();   // 0x00110490, the 0x44 bytes cleared
    mode = 0x300;
    used = 0;
    size = size_;
    commands = commands_;
    recordCount = 0;
    m10 = 0;
    recordIndex = 0;
    m24 = 0;
    m34 = 0;
    records = records_;
    recordCapacity = capacity;
    m30 = 0;
    if (capacity) {
        if (!records_)
            originalFaults(0x001104A8, "no memory for a command list's records: they are cleared through null");
        std::memset(records_, 0, capacity * kRecordBytes);   // 0x00110490
    }
}

// 0x005FF7F0
void CommandList::clear() {
    if (!commands && !records)
        return;
    if (recordCount) {
        if (!records)
            originalFaults(0x001104A8, "a command list's records cleared through null");
        std::memset(records, 0, recordCount * kRecordBytes);   // 0x00110490
    }
    used = 0;
    m10 = 0;
    recordCount = 0;
    recordIndex = 0;
    m14 = 0;
    m24 = 0;
    m34 = 0;
    m30 = 0;
}

// 0x00504C5C
RenderMgr* RenderMgr::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(RenderMgr));
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        RenderMgr* mgr = new (block) RenderMgr(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &mgr->singletonDisposer;
        sInstance = mgr;
    }
    return sInstance;
}

void RenderMgr::deleteSingleton_() { notPorted(0x00505420); }

// 0x0050547C
RenderMgr::RenderMgr(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds),
      bchFactory(address3ds + 0x18),
      ctpkFactory(address3ds + 0x64),
      lock(address3ds + 0xFC) {
    sead::ResourceMgr* resources = sead::ResourceMgr::sInstance;
    if (!resources)
        originalFaults(0x0048B94C, "no resource manager: a factory is put in its list through null");
    resources->registerFactory(&bchFactory, sead::SafeString("bch"));    // 0x0048B8B8
    resources->registerFactory(&ctpkFactory, sead::SafeString("ctpk"));
    const uint32_t recordBytes = 0x20 * kRecordBytes;                     // 0x006005B0
    void* buffer = sead::allocFromHeap(0x400, nullptr, 0x10, 0x400);      // 0x0058FAAC
    void* records = sead::allocFromHeap(recordBytes, nullptr, 4, recordBytes);
    commands.init(0x400, buffer, 0x20, records);
    commands.clear();
}

// 0x00505094
void RenderMgr::loadDefaults(RenderMgr* mgr) {
    LoadArg a;
    a.arg.path = sead::SafeString(kNoPath);
    a.arg.alignment = 0x20;
    a.arg.archiveName = sead::SafeString(kWorld);
    a.arg.b34 = 7;
    a.arg.b35 = 0;
    a.arg.b36 = 0xF;
    a.arg.b37 = 0;
    a.arg.b38 = 0;
    a.name = sead::SafeString(kShaderPath);
    BchResource* const shader = dynamic_cast<BchResource*>(load(mgr, a));
    mgr->shader = shader;
    if (!shader)   // FIX (A): docs/fixes.md
        originalFaults(0x00505130, "no default shader: its +0xC4 is read through null");
    // A uniform record for each of the shader file's shader records (the contents' +0x18 list, +0x1C its count), in
    // a table from the current heap (kept only when there was room).
    const H3dResource* const h3d = shader->h3d;
    if (!h3d || !h3d->contents.host)   // FIX (A): docs/fixes.md
        originalFaults(h3d ? 0x00505140 : 0x0050513C, "no prepared default shader: its contents are read through null");
    const uint8_t* const count16 = bchBytes(*h3d, BchRef{kBchContents, 0x1C}, 2, 0x00505140);
    const uint32_t count = uint32_t(count16[0]) | uint32_t(count16[1]) << 8;
    if (count > 0) {
        void* const table = sead::allocFromHeap(count * 4, nullptr, 4, count * sizeof(UniformRecord*));   // 0x0010CEE0
        if (table) {
            mgr->uniforms = static_cast<UniformRecord**>(table);
            mgr->uniformCount = count;
        }
    }
    for (uint32_t i = 0; i < count; ++i) {
        const BchRef word = bchEntryAt(*h3d, 0x18, i, 0x00505180);
        const BchRef record = bchTarget(*h3d, word, 0x00505180).ref;
        const BchShaderSetUp* uniform = nullptr;
        for (const BchShaderSetUp& su : h3d->shaders)
            if (su.record.section == record.section && su.record.offset == record.offset)
                uniform = &su;
        // FIX (A): a record 0x003FC8DC didn't set up has no object, read by the original through its +0x24, which
        // the PC keeps beside the file (docs/fixes.md).
        if (!uniform)
            originalFaults(0x005616B4, "a shader record with no object: its shader's number is read through null");
        mgr->makeUniformRecord(i, uniform, nullptr);
    }
    a.name = sead::SafeString(kLutPath);
    mgr->lut = load(mgr, a);
}

// 0x00504BC4
RenderMgr::LoadArg RenderMgr::loadArg(const sead::SafeString& name) {
    LoadArg a;
    a.arg.path = sead::SafeString(kNoPath);
    a.arg.alignment = 0x20;
    a.arg.archiveName = sead::SafeString("World");   // 0x00504C54
    a.arg.b34 = 7;
    a.arg.b35 = 4;
    a.arg.b36 = 0;
    a.arg.b37 = 0;
    a.arg.b38 = 0;
    a.name = sead::SafeString(name.cstr());
    a.heap = nullptr;
    a.device = nullptr;
    a.m4C = 1;
    return a;
}

// 0x00504D48: the resource root's load with the .bch factory (the factory at 0x18 with no manager), kept when it is
// a .bch resource (the original's type check through slot 0 against 0x007261F8).
sead::LoadedResource* RenderMgr::load(RenderMgr* mgr, const LoadArg& a) {
    gLoadFlag = a.m4C;
    gLoadByte37 = a.arg.b37;
    sead::ResourceLoadArg arg = a.arg;
    arg.path = a.name;
    arg.heap = a.heap;
    arg.heap2 = a.heap;
    arg.loadAlignment = 0x80;
    // With no manager the original passes 0x18 here, a factory at that address, whose vtable it reads in 0x0048BA30
    // unless the slots already hold the resource. The port stops here (FIX (A)): no caller has no manager.
    if (!mgr)
        originalFaults(0x0048BA9C, "no render manager: the factory at 0x18 is read");
    arg.factory = &mgr->bchFactory;
    arg.device = a.device;
    gLoadingName = a.name.cstr();
    if (!albw::ResourceRoot::sInstance)
        originalFaults(0x00504E38, "no resource root: its load reads through null");
    sead::LoadedResource* loaded = albw::ResourceRoot::sInstance->load(arg);
    gLoadingName = "";
    return loaded ? dynamic_cast<BchResource*>(loaded) : nullptr;
}

// 0x0050525C
UniformRecord* RenderMgr::makeUniformRecord(uint32_t index, const BchShaderSetUp* uniform, sead::Heap* heap) {
    static const char* const kNames[8] = {"WrldMtx", "NormMtx", "UnivReg", "HslGCol",
                                          "HslSCol", "HslSDir", "MatAmbi", "MatDiff"};   // 0x005053E0 ...
    void* block = sead::allocFromHeap(UniformRecord::k3dsSize, heap, 4, sizeof(UniformRecord));
    if (!block)
        originalFaults(0x00505338, "no room for a uniform record: its number is written through null");
    UniformRecord* r = new (block) UniformRecord;   // 0x00110490, then each slot's four bytes and word
    r->index = uint8_t(index);
    r->uniform = uniform;
    if (!uniform)
        originalFaults(0x00505340, "a uniform record for no uniform: its symbols are read through null");
    if (!uniform->object)
        originalFaults(0x005616B4, "a shader record with no object: its shader's number is read through null");
    for (int i = 0; i < 8; ++i)
        findUniform(uniform->object->shader, r->slots[i], kNames[i]);
    UniformRecord** at = uniformCount > index ? uniforms + index : uniforms;
    if (!at)
        originalFaults(0x005053D4, "no uniform table: a record is stored through null");
    // FIX (A): a table of no entries has no entry 0; the original stores the record past it, into whatever its heap
    // holds there (docs/fixes.md).
    if (uniformCount == 0)
        originalFaults(0x005053D4, "a uniform record stored in a table of no entries: past its end");
    *at = r;
    return r;
}


// 0x005616A0
bool findUniform(const nn::gr::Shader& shader, UniformSlot& slot, const char* name) {
    const int32_t which = slot.table == 1 ? shader.geometryIndex : shader.vertexIndex;
    // FIX (A): a shader the binary doesn't have is read from the object's slots past its shaders (never written; null
    // in a fresh block, read through at 0x005616C0) or its other fields, which ours keeps elsewhere (docs/fixes.md).
    if (which < 0 || which >= shader.count)
        originalFaults(0x005616C0, "a uniform looked for in a shader the binary doesn't have");
    return nn::gr::searchSymbol(shader.dvle[which], shader.binaryEnd, slot, name, 0x005616A0);
}

// 0x00504ED0
void RenderMgr::uploadToVram(const void* src, uint32_t src3ds, uint32_t dst, uint32_t size) {
    if (dst - 0x1F000000u >= 0x600000u || size == 0)
        return;
    RenderMgr* mgr = sInstance;
    if (!mgr)
        originalFaults(0x0010C0CC, "no render manager: its lock (+0xFC) is taken through null");
    mgr->lock.lock();   // 0x0010C0B8
    void* copy = nullptr;
    if (src3ds - 0x14000000u > 0x07FFFFFFu) {
        copy = sead::allocFromHeap(size, nullptr, 0x10, size);   // 0x0058FAAC
        if (!copy)
            originalFaults(0x0010E4D8, "no room for the copy of the bytes for VRAM: they are copied to null");
        std::memcpy(copy, src, size);   // 0x0010E3C4
        src = copy;
    }
    // FIX (A): the GPU's DMA (0x003E35DC on, the command list at +0xB8 run and waited for) is the renderer's.
    DisplayState* state = DisplayState::sInstance;
    if (!state)
        originalFaults(0x0010E0E8, "no display state: its lock is taken through null");
    state->acquire();   // 0x0010E0E0
    if (gpu::GpuDriver* d = gpu::State::instance().driver)
        d->uploadToVram(src, dst, size);
    state->release();   // 0x0010E15C
    sead::freeBlock(copy);   // 0x0058FA5C
    mgr->lock.unlock();   // 0x0010EEE0
}

}  // namespace display
}  // namespace albw
