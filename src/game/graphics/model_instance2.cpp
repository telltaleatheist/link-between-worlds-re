// The model instance of type 2 (model_instance2.h), and type 1's setStateNumber, decompiled by hand.
#include "game/graphics/model_instance2.h"

#include <cstring>
#include <new>

#include "game/app/resource_root.h"
#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/engine/camera_math.h"
#include "game/graphics/bch_model.h"
#include "game/graphics/drawer_told.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/mesh_draw.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/viewport.h"
#include "game/sdk/command_iterator.h"
#include "game/sdk/gx.h"
#include "game/sead/heap.h"
#include "platform/ctr/le_bytes.h"
#include "platform/gfx/record/draw_record.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::le16;
using albw_ctr::le32;
BchRef plus(BchRef r, uint32_t off) { return {r.section, r.offset + off}; }

const float kIdentity34[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};   // 0x007A96F0

constexpr int32_t kElements = 0x5A;              // each pass's arrays'
constexpr int32_t kIndices = 0x10E;               // 0 to 0x10D
constexpr uint32_t kStackWords = 0x814 / 4;    // the constructor's buffer, the rest of its frame

// The physical address of a block (0 for none).
uint32_t physical(const void* block) {
    return nn::gx::virtualToPhysical(block ? sead::Heap::address3ds(block) : 0);   // 0x001139F8
}

// Material `i`'s parameters' `n` bytes at `off`, read as the original reads them through the model's record.
// `listAt` is the original's read through the materials' list, `faultAt` its read through the parameters.
uint8_t* parameters(const BchModel& m, uint32_t i, uint32_t off, uint32_t n, uint32_t listAt, uint32_t faultAt) {
    const H3dResource& h = *m.h3d;
    const BchRef mat = h3dMaterialAt(h, m.model, i, listAt);
    if (!bchIsSet(h, mat, faultAt))
        originalFaults(faultAt, "a material with no parameters: read through null");
    const BchTarget pt = bchTarget(h, mat, faultAt);
    if (uint64_t(off) + n > pt.room)
        originalFaults(faultAt, "a material's parameters past the end of their part");
    return pt.host + off;
}

// A command list of a .bch file walked as 0x003FAFD8 walks it: `list` the word that points to it, `count` its words.
// FIX (A): a list past the end of its part is read by the original into whatever follows (docs/fixes.md).
struct FileCommands {
    BchTarget list;
    CommandIterator it;
    FileCommands(const H3dResource& h, BchRef listAt, uint32_t count, uint32_t faultAt) {
        if (!bchIsSet(h, listAt, faultAt)) {   // no list: an empty one, or one read at address 0 (0x003FB010)
            if (count)
                originalFaults(0x003FB010, "a command list with no address: read through null");
            it.count = 0;
            return;
        }
        list = bchTarget(h, listAt, faultAt);
        it.base = reinterpret_cast<const uint32_t*>(list.host);
        it.count = count;
        it.cur = it.base;
    }
    void next(uint32_t faultAt) {
        const uint32_t* const end = it.base + it.count;
        if (it.cur != end && uint64_t(it.cur - it.base) * 4 + 8 > list.room)
            originalFaults(faultAt, "a command list past the end of its part");
        it.next();
    }
    // Where the command's parameter is.
    BchWordAt param() const {
        return {list.file, {list.place, list.ref.offset + uint32_t(it.param - it.base) * 4}};
    }
};

const float kBlend[8] = {1, 1, 0, 0, 1, 0, 0, 0};   // 0x0074F648, behind its guard 0x0070B9D0 (0x00100174)

// What a pass's commands come to for our renderer: its three arrays, the shader's rows 6 to 8, its switches, and what is drawn.
void tellPass(const InstancePass& pass, uint32_t indices) {
    namespace record = albw_gfx::record;
    if (!record::told || !pass.commands)
        return;
    record::tell_list_begins();
    record::Inputs inputs{std::vector<record::Input>(12)};
    inputs.input[0] = {record::Input::Array, record::Input::Float, 3, physical(pass.attr0), 12};
    inputs.input[1] = {record::Input::Array, record::Input::Float, 3, physical(pass.attr1), 12};
    inputs.input[4] = {record::Input::Array, record::Input::Float, 2, physical(pass.attr4), 8};
    record::tell(std::move(inputs));
    static const float kNone[4] = {0, 0, 0, 0};
    drawer_told::tellRows(6, kNone, 1);
    drawer_told::tellRows(7, kBlend, 2);
    record::tell(record::Switches{record::Stage::Vertex, uint16_t(*pass.boolWord)});
    record::told->draw({record::Draw::Halves, indices, *pass.drawCount, {record::Piece{{}, 0, *pass.drawCount}}});
    record::tell(record::Inputs());
    record::tell_list_ends(sead::Heap::address3dsOf(pass.commands));
}

}  // namespace

// 0x002C1490 (the MeshDraw's constructor 0x001712B4 first). The instance is checked against type 2's type
// (0x00543D14, its slot +0x08, sead's RTTI): C++'s dynamic_cast, the class hierarchy being the original's.
MeshDraw2::MeshDraw2(ModelInstance2* inst, const H3dResource& file, BchRef mesh) : MeshDraw(inst, file, mesh) {
    instance2 = dynamic_cast<ModelInstance2*>(instance);
}

MeshDraw* ModelInstance2::makeMesh(const H3dResource& file, BchRef meshRef) {
    void* const p = sead::allocFromCurrentHeap(MeshDraw::k3dsSize, sizeof(MeshDraw2));   // 0x0010BAB4
    return p ? new (p) MeshDraw2(this, file, meshRef) : nullptr;
}

// 0x002C1754. FIX (A): where the original writes through null (no room for the indices, a pass's commands or the
// three arrays' object; no resource root) ours stops (docs/fixes.md).
ModelInstance2::ModelInstance2(uint32_t address3ds) : ModelInstance(address3ds) {
    void* const a = sead::allocFromCurrentHeap(0x24, sizeof(ThreeArrays<uint8_t*>));   // 0x0010BAB4, nine words 0
    arrays = a ? new (a) ThreeArrays<uint8_t*>() : nullptr;
    mtx34_copy(matrix1F0, kIdentity34);   // 0x001119F4
    flags |= 0x90000;
    if (!ResourceRoot::sInstance)
        originalFaults(0x002C1810, "no resource root: its heap read through null");
    sead::Heap* const heap = ResourceRoot::sInstance->currentHeap;
    sead::Heap* prev = nullptr;
    if (heap)
        prev = sead::HeapMgr::setCurrentHeap_(heap);   // 0x0010983C
    if (void* const p = sead::allocFromHeap(kIndices * 2, heap, 0x10, kIndices * 2)) {   // 0x0010CEE0
        indices = static_cast<uint16_t*>(p);
        indexCount = kIndices;
    }
    for (int32_t i = 0; i < kIndices; ++i) {
        if (!indices)
            originalFaults(0x002C1878, "no room for a type 2 instance's indices: written at address 0");
        indices[indexCount > i ? i : 0] = uint16_t(i);
    }
    draw.count = 0;
    draw.bytes = 0;
    draw.address = physical(indices);
    albw_gfx::record::tell_changed(indices, draw.address, kIndices * 2);
    for (InstancePass& p : passes) {
        // the arrays' elements are made by 0x00100118 with constructors that do nothing (0x006881E0, 0x006881DC)
        if (void* const b = sead::allocFromHeap(0xCA8, heap, 0x10, 0xCA8)) {
            p.attr0 = static_cast<uint8_t*>(b);
            p.count0 = kElements;
        }
        if (void* const b = sead::allocFromHeap(0xCA8, heap, 0x10, 0xCA8)) {
            p.attr1 = static_cast<uint8_t*>(b);
            p.count1 = kElements;
        }
        if (void* const b = sead::allocFromHeap(0x870, heap, 0x10, 0x870)) {
            p.attr4 = static_cast<uint8_t*>(b);
            p.count4 = kElements;
        }
        const std::pair<const uint8_t*, uint32_t> blocks[] = {{p.attr0, 0xCA8}, {p.attr1, 0xCA8}, {p.attr4, 0x870}};
        for (const auto& [bytes, size] : blocks)   // where they are; what goes in them is another's to say
            if (bytes)
                albw_gfx::record::tell_changed(bytes, physical(bytes), size);
        albw_gfx::record::tell_list_begins();
        nn::gr::Vertex v;   // 0x003CD328's values, as the constructor writes them in place
        nn::gr::AttributeSymbol symbol;
        symbol.reg = symbol.m3 = 0;
        v.enableArray(symbol, physical(p.attr0), 0xB);   // 0x00112D70
        symbol.reg = symbol.m3 = 4;
        v.enableArray(symbol, physical(p.attr4), 7);
        symbol.reg = symbol.m3 = 1;
        v.enableArray(symbol, physical(p.attr1), 0xB);
        uint32_t words[0x150 / 4];
        std::memcpy(words, v.commands, sizeof words);
        if (v.m000 == 0) {
            const uint32_t* const e = v.makeEnableCommands(words);   // 0x00113388, into the object's +0x04
            v.m000 = uint32_t(e - words);
            std::memcpy(v.commands, words, sizeof words);
        }
        uint32_t buf[kStackWords];
        mem_copy(buf, words, v.m000 * 4);   // 0x00110D44
        uint32_t* w = buf + v.m000;
        auto bits = [](float f) {
            uint32_t b;
            std::memcpy(&b, &f, 4);
            return b;
        };
        const uint32_t head[20] = {0x80000006,   0x804F02C0,   0,            0,            0,            0,
                                   0x80000007,   0x000F02C0,   bits(kBlend[3]), 0x007F02C1, bits(kBlend[2]),
                                   bits(kBlend[1]), bits(kBlend[0]), bits(kBlend[7]), bits(kBlend[6]),
                                   bits(kBlend[5]), bits(kBlend[4]), 0, 0x7FFF0000, 0x000F02B0};
        for (uint32_t x : head)
            *w++ = x;
        w = nn::gr::makeDrawCommands(w, draw);   // 0x001132E8
        for (uint32_t i = 0; i < 12; ++i) {
            if (v.arrays[i].address) {
                *w++ = 0;
                *w++ = (3 * i + 0x203) | 0x80000000u | 0x2F0000;
                *w++ = 0;
                *w++ = 0;
            } else {
                *w++ = 0;
                *w++ = (3 * i + 0x205) | 0xF0000;
            }
            if (v.consts[i].set) {
                const uint32_t c[6] = {i, 0x803F0232, 0, 0, 0, 0};
                for (uint32_t x : c)
                    *w++ = x;
            }
        }
        w = endCommands(padCommands(w, buf), true);   // 0x003CC030
        p.words = int32_t(w - buf);
        p.commands = buf;
        void* const copy = sead::allocFromHeap(uint32_t(p.words) * 4, heap, 0x10, uint32_t(p.words) * 4);
        if (!copy)
            originalFaults(0x0010E4D8, "no room for a type 2 instance's commands: copied to address 0");
        mem_cpy(copy, buf, uint32_t(p.words) * 4);   // 0x0010E3C4
        p.commands = static_cast<uint32_t*>(copy);
        albw_gfx::record::tell_list_dropped(sead::Heap::address3dsOf(p.commands));   // told whole before every call, which it is changed for (0x00171510)
        CommandIterator it;
        it.base = p.commands;
        it.count = uint32_t(p.words);
        it.cur = it.base;
        for (it.next(); it.valid; it.next()) {   // 0x003FAFD8
            if (it.reg == 0x2B0)
                p.boolWord = const_cast<uint32_t*>(it.param);
            if (it.reg == 0x228) {
                p.drawCount = const_cast<uint32_t*>(it.param);
                break;
            }
        }
    }
    if (heap)
        sead::HeapMgr::setCurrentHeap_(prev);
    if (!arrays) {   // the first write (an array with a block), else the first count read, at address 0
        const uint32_t at = passes[0].attr0 ? 0x00432EDC : passes[0].attr1 ? 0x00432EF8 : passes[0].attr4 ? 0x00432F14
                                                                                                    : 0x00432F1C;
        originalFaults(at, "no room for a type 2 instance's three arrays: written at address 0");
    }
    const InstancePass& p0 = passes[0];
    setUpThreeArrays<uint8_t*>(*arrays, p0.attr0, p0.attr1, p0.attr4, kElements, 0);   // 0x00432EC0
}

// 0x002C1294. FIX (A): where the original reads through null (no object at 0x0070BB18, a material with no
// parameters, no shapes or no first texture) or past a part, ours stops (docs/fixes.md).
void ModelInstance2::init(BchModel* m, BchStateSet* st, BchSkeleton* sk, const ModelInstanceArg& arg) {
    ModelInstance::init(m, st, sk, arg);   // 0x004CE0BC
    if (!Object70BB18::sInstance)
        originalFaults(0x00522DDC, "no object at 0x0070BB18: its +0xF74 read through null");
    setStateNumber(uint16_t(Object70BB18::sInstance->stateNumber()), 0, 0);   // 0x00522DDC, 0x004CE804
    const H3dResource& h = *m->h3d;
    const uint32_t bitOf[3] = {0x1000, 0x2000, 0x4000};
    for (uint32_t i = 0; i < le16(bchBytes(h, m->model, 0x3A, 0x002C12DC) + 0x38); ++i) {
        uint8_t* const c4 = parameters(*m, i, 0xC4, 4, 0x002C1300, 0x002C1304);
        float f;
        std::memcpy(&f, c4, 4);
        if (f == 0.0f) {
            const float minus3 = -3.0f;   // 0x002C148C
            std::memcpy(c4, &minus3, 4);
        }
        // FIX (A): a model with more materials than states has the original read past the states' block
        if (!states || i >= states->count)
            originalFaults(0x002C1320, "a material with no state: read past the states");
        BchMaterialState& s = states->states[i];
        for (int k = 0; k < 3; ++k) {   // +0x140, +0x148, +0x150
            const BchWordFrom& t = s.textureWords[2 * k + 1];
            if (t.file && bchIsSet(*t.file, t.at, 0x002C1328 + 0x18 * uint32_t(k)))
                s.flags = uint16_t(s.flags | bitOf[k]);
        }
    }
    // the first shape's +0x10 object's commands (+0x2C, +0x30 words)
    const BchTarget shapes = bchTarget(h, plus(m->model, 0x40), 0x002C1390);
    const BchTarget part = bchTarget(*shapes.file, plus(shapes.ref, 0x10), 0x002C1394);
    {
        const uint32_t count = le32(bchBytes(*part.file, plus(part.ref, 0x2C), 8, 0x002C1394) + 4);
        FileCommands c(*part.file, plus(part.ref, 0x2C), count, 0x002C13A4);
        for (c.next(0x003FB010); c.it.valid; c.next(0x003FB010)) {   // 0x003FAFD8
            if (c.it.reg == 0x2B0) {
                boolWord = c.param();
                boolWordSet = true;
                break;
            }
        }
    }
    texSize = BchWordAt();
    texAddress = BchWordAt();
    // the first material's first texture (its entry's +0x04): its commands (+0x00, +0x04 words)
    const BchRef mat = h3dMaterialAt(h, m->model, 0, 0x002C13F0);
    const BchTarget tex = bchTarget(h, plus(mat, 4), 0x002C13F4);
    const uint32_t count = le32(bchBytes(*tex.file, tex.ref, 8, 0x002C13F4) + 4);
    FileCommands c(*tex.file, tex.ref, count, 0x002C1404);
    for (c.next(0x003FB010); c.it.valid; c.next(0x003FB010)) {
        if (c.it.reg == 0x85)
            texAddress = c.param();
        if (c.it.reg == 0x82)
            texSize = c.param();
        if (texAddress.file && texSize.file)
            break;
    }
}

void ModelInstance2::giveTextureSize(uint32_t size, uint32_t faultAt) {
    if (!texSize.file)
        originalFaults(faultAt, "a texture whose commands give no size: written through null");
    albw_ctr::putLe32(const_cast<uint8_t*>(bchBytes(*texSize.file, texSize.at, 4, faultAt)), size);
}

void ModelInstance2::giveTextureAddress(uint32_t address, uint32_t faultAt) {
    if (!texAddress.file)
        originalFaults(faultAt, "a texture whose commands give no address: written through null");
    bchGive(const_cast<H3dResource&>(*texAddress.file), texAddress.at, address);
}

// 0x004CE804. FIX (A): a material with no parameters is read by the original through null (docs/fixes.md).
void ModelInstance::setStateNumber(uint32_t number, int32_t zero, int32_t force) {
    if (uint32_t(m15C) == number && force == 0)
        return;
    auto offset = [&](uint32_t i, uint32_t faultAt) -> uint32_t {
        return zero ? 0 : le16(parameters(*model, i, 0x54, 2, faultAt - 4, faultAt));
    };
    if (argFlags & 0x40000000) {
        BchModel& m = *model;
        int found = -1;
        BchStateSet* free = nullptr;
        for (int k = 0; k < 2; ++k) {
            if (uint32_t(m.units[k].m08) == number) {
                found = k;
                break;
            }
            if (m.units[k].m08 < 0) {
                m.m100 = uint8_t(k);
                free = &m.units[k];
            }
        }
        if (found < 0) {
            if (!free) {
                m.m100 = uint8_t(1 - m.m100);
                free = &m.units[m.m100];
            }
            free->m08 = int32_t(number);
            free->m08Written = true;
            for (uint32_t j = 0; j < free->count; ++j)
                free->states[j].m20 = uint16_t(offset(j, 0x004CE8D4) + number);
        }
        for (int k = 0; k < 2; ++k) {
            if (uint32_t(m.units[k].m08) == number) {
                m.unit = &m.units[k];
                break;
            }
        }
        states = m.unit;
    } else {
        if (!states)
            originalFaults(0x004CE944, "an instance with no states: read through null");
        for (uint32_t j = 0; j < states->count; ++j) {
            BchMaterialState& s = states->states[j];
            s.m20 = uint16_t(offset(j, 0x004CE98C) + number);
            s.flags = uint16_t(s.flags | 0x100);
        }
    }
    m15C = int32_t(number);
}

// 0x00171510. As many triangles as the instance's arrays have, by the commands of the pass in use, the shader's switches those of the
// file's first shape.
bool MeshDraw2::draw(uint32_t kind, gpu::CommandCursor& cursor) {
    if (!drawnIn(int32_t(kind)))
        return false;
    if (instance2->arrays->a[0].num * 3 == 0)
        return false;
    giveMaterial(*this, cursor, true);
    giveMatrix(cursor, uniformRecord->slots[2], instance2->matrix1F0, 0x00171574);
    drawer_told::tellWhose(albw_gfx::record::Source::Model, instance, uint32_t(index), uniformRecord->slots[2].first, 3);
    InstancePass& pass = instance2->passes[instance2->m1CC < 2 ? instance2->m1CC : 0];
    *pass.drawCount = uint32_t(instance2->arrays->a[0].num) * 3;
    // FIX (A): a shape that sets no switches leaves the place unwritten, and the original reads what the heap held there.
    if (!instance2->boolWordSet)
        originalFaults(0x001715C0, "a type 2 instance whose shape sets no switches: their place was never written");
    *pass.boolWord = le32(bchBytes(*instance2->boolWord.file, instance2->boolWord.at, 4, 0x001715C0));
    tellPass(pass, instance2->draw.address);
    if (pass.commands)
        cursor.call(sead::Heap::address3dsOf(pass.commands), 4 * uint32_t(pass.words));
    return true;
}

}  // namespace display
}  // namespace albw
