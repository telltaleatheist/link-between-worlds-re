// sead's primitive renderer (primitive_renderer.h), decompiled by hand.
#include "game/graphics/primitive_renderer.h"

#include <cstring>
#include <new>
#include <utility>
#include <vector>

#include "crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/engine/camera_math.h"
#include "game/engine/mtx_math.h"
#include "game/graphics/display.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/state_commands.h"
#include "game/graphics/viewport.h"
#include "game/sdk/gr_texture.h"
#include "game/sdk/gx.h"
#include "game/sead/file_device.h"
#include "game/sead/heap.h"
#include "platform/gfx/record/draw_record.h"

namespace sead {

using albw::originalFaults;

namespace {

using PrimitiveRendererUtil::Vertex;

uint32_t addressOf(const void* p) { return p ? Heap::address3ds(p) : 0; }

// Where the GPU finds `size` bytes at `p`, which our renderer is told.
uint32_t physical(const void* p, uint32_t size) {
    const uint32_t at = nn::gx::virtualToPhysical(addressOf(p));   // 0x001139F8
    if (p)
        albw_gfx::record::tell_changed(p, at, size);
    return at;
}

// 0x003E35DC: `size` bytes at `data` flushed from the cache for the GPU (the GSP's call is the renderer's, FIX (A)).
// A block the heap had no room for is flushed at 0, as the original does.
void flushDataCache(const void* data, uint32_t size) {
    if (albw::gpu::GpuDriver* d = albw::gpu::State::instance().driver)
        d->flushDataCache(data, addressOf(data), size);
}

// An attribute's symbol as the attribute object reads a bound one: its register is the bind symbol's first.
nn::gr::AttributeSymbol attribute(const nn::gr::BindSymbol& s) {
    nn::gr::AttributeSymbol a;
    a.m0 = s.table;
    a.m1 = s.kind;
    a.reg = s.first;
    a.m3 = s.last;
    return a;
}

// The C library's array constructor (0x00100118) on the first `count` of the vertices on the stack.
void construct(Vertex* vertices, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i)
        new (vertices + i) Vertex;   // 0x00499094
}

// An index list of 0, 1, ..., count - 1 and 0, made in `heap` (0x00497700 to 0x004977E0, for 16 and 32); with no room
// the original writes through null at `faultAt`.
void outline(Heap* heap, IndexStream& stream, uint32_t count, uint32_t faultAt) {
    uint16_t* indices = static_cast<uint16_t*>(allocFromHeap(2 * (count + 1), heap, 4, 2 * (count + 1)));
    stream.indices = indices;
    if (!indices)
        originalFaults(faultAt, "no room for a circle's outline: its indices are written through null");
    for (uint32_t i = 0; i < count; ++i)
        indices[i] = uint16_t(i);
    indices[count] = 0;
    stream.physical = physical(indices, 2 * (count + 1));
    stream.count = count + 1;
    stream.m0C = 0;
}

// The 3x4 identity the static initializer 0x005A8630 writes at 0x007A96F0, which 0x00494F60 copies.
constexpr float kIdentity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};

// The names the two passes bind, in the order of their symbols (the strings at 0x004974C4 to 0x00497514).
constexpr const char* kSymbolNames[10] = {"wvp",    "user",   "color0",    "color1",    "uv_src",
                                          "uv_size", "Vertex", "TexCoord0", "ColorRate", "dmp_Line.width"};

}  // namespace

PrimitiveRenderer* PrimitiveRenderer::sInstance = nullptr;
SingletonDisposer<PrimitiveRenderer>* PrimitiveRenderer::sSingletonDisposer_ = nullptr;

// 0x00497E80. The symbols' kinds: the last three of each pass are inputs (1); the line pass's last is looked up in the
// geometry shader's table (1).
PrimitiveRendererCTR::PrimitiveRendererCTR() {
    for (uint32_t i = 6; i < 9; ++i) {
        shapeSymbols[i].kind = 1;
        lineSymbols[i].kind = 1;
    }
    lineSymbols[9].table = 1;
}

// 0x004970E8
void PrimitiveRendererCTR::prepareFromBinaryImpl(Heap* heap, const uint8_t* binary, uint32_t size) {
    void* block = allocFromHeap(nn::gr::FullShader::k3dsSize, heap, -0x20, sizeof(nn::gr::FullShader));
    if (!block)
        originalFaults(binary ? 0x003CC54C : 0x003CC53C, "no room for the shader object: the binary is read into null");
    nn::gr::FullShader* shader = new (block) nn::gr::FullShader;   // 0x003CD294
    shader->setUp(binary, size, 0, -1);
    for (uint32_t i = 0; i < 9; ++i)
        shader->searchBindSymbol(shapeSymbols[i], kSymbolNames[i]);
    makeCommands(heap, *shader, shapes);
    shader->setUp(binary, size, 0, 1);
    for (uint32_t i = 0; i < 10; ++i)
        shader->searchBindSymbol(lineSymbols[i], kSymbolNames[i]);
    makeCommands(heap, *shader, lines);
    makeMeshes(heap);
    units[0].first.kind = 5;
    units[1].first.unit.m0C = 3;
    units[1].first.unit.m0B = 1;
    units[1].first.kind = 0;
    combiners[0].stages[0].clearSettings();     // 0x003CD45C
    combiners[1].stages[0].defaultSettings();   // 0x003CD4B4
    freeBlock(shader);   // 0x0058FA5C
}

// 0x004971B4 to 0x0049723C (and 0x004972F0 to 0x00497374)
void PrimitiveRendererCTR::makeCommands(Heap* heap, const nn::gr::FullShader& shader, Pass& pass) {
    Heap* h = heap ? heap : HeapMgr::getCurrentHeap();
    if (!h)
        originalFaults(0x004971D0, "no heap for a command list: its vtable is read through null");
    const uint32_t room = h->getMaxAllocatableSize(4);   // slot +0x3C
    std::vector<uint32_t> words;
    albw_gfx::record::tell_list_begins();
    shader.makeFullCommand(words);   // 0x00562B24
    const uint32_t bytes = uint32_t(4 * words.size());
    void* block = h->tryAlloc(room, 4, bytes ? bytes : 4);   // slot +0x18
    pass.commands = static_cast<uint32_t*>(block);
    if (!block)
        originalFaults(0x003CD010, "no room for a command list: it is written through null");
    // FIX (A): the original writes the list without a limit; past the block it writes over the heap's next block.
    if (bytes > room)
        originalFaults(0x00562B24, "a command list longer than the heap's largest block");
    std::memcpy(block, words.data(), bytes);
    pass.words = uint32_t(words.size());
    pass.commands = static_cast<uint32_t*>(h->resizeBack(block, bytes));   // slot +0x24
    albw_gfx::record::tell_list_ends(pass.commands);
}

// 0x00497378 to 0x004978B8. The vertices are made on the stack (as many as the constructor's count says) and copied
// into the mesh's arrays.
void PrimitiveRendererCTR::makeMeshes(Heap* heap) {
    using namespace PrimitiveRendererUtil;
    Vertex table[0x82];
    allocMesh(heap, meshes[0], 4, 6);
    construct(table, 4);
    setQuadVertex(table, meshes[0].index.indices);   // 0x004989EC
    setMeshVertex(meshes[0], table, 4, 6);
    makeLineMesh(heap);
    {
        // The quad's outline (0x004973DC): 0, 1, 3, 2, 0.
        IndexStream& s = indexStreams[0];
        uint16_t* indices = static_cast<uint16_t*>(allocFromHeap(10, heap, 4, 10));
        s.indices = indices;
        if (!indices)
            originalFaults(0x00497400, "no room for the quad's outline: its indices are written through null");
        const uint16_t order[5] = {0, 1, 3, 2, 0};
        for (int i = 0; i < 5; ++i)
            indices[i] = order[i];
        s.physical = physical(indices, sizeof order);
        s.count = 5;
        s.m0C = 0;
    }
    makeCubeOutline(heap);
    allocMesh(heap, meshes[2], 8, 0x24);
    construct(table, 8);
    setCubeVertex(table, meshes[2].index.indices);   // 0x00498700
    setMeshVertex(meshes[2], table, 8, 0x24);
    allocMesh(heap, meshes[3], 0x22, 0xC0);
    construct(table, 0x82);
    setSphereVertex(table, meshes[3].index.indices, 8, 4);   // 0x00498B18
    setMeshVertex(meshes[3], table, 0x22, 0xC0);
    allocMesh(heap, meshes[4], 0x82, 0x300);
    construct(table, 0x82);
    setSphereVertex(table, meshes[4].index.indices, 0x10, 8);
    setMeshVertex(meshes[4], table, 0x82, 0x300);
    allocMesh(heap, meshes[5], 0x11, 0x30);
    construct(table, 0x21);
    setCircleVertex(table, meshes[5].index.indices, 0x10);   // 0x004988D4
    setMeshVertex(meshes[5], table, 0x11, 0x30);
    allocMesh(heap, meshes[6], 0x21, 0x60);
    construct(table, 0x21);
    setCircleVertex(table, meshes[6].index.indices, 0x20);
    setMeshVertex(meshes[6], table, 0x21, 0x60);
    outline(heap, indexStreams[2], 0x10, 0x00497738);
    outline(heap, indexStreams[3], 0x20, 0x004977AC);
    allocMesh(heap, moreMeshes[0], 0x22, 0xC0);
    construct(table, 0x42);
    setCylinderVertex(table, moreMeshes[0].index.indices, 0x10);   // 0x00498E5C
    setMeshVertex(moreMeshes[0], table, 0x22, 0xC0);
    allocMesh(heap, moreMeshes[1], 0x42, 0x180);
    construct(table, 0x42);
    setCylinderVertex(table, moreMeshes[1].index.indices, 0x20);
    setMeshVertex(moreMeshes[1], table, 0x42, 0x180);
}

// 0x00496C18. The positions' and texture coordinates' elements are made by the array constructor (0x00100118 with
// 0x0068A5A0 and 0x0068A3E8), whose constructors write nothing.
void PrimitiveRendererCTR::allocMesh(Heap* heap, PrimitiveMesh& mesh, int32_t vertices, int32_t indices) {
    const uint32_t n = uint32_t(vertices);
    mesh.positions = static_cast<float*>(allocFromHeap(12 * n, heap, 4, 12 * size_t(n)));   // 0x0010CEE0
    mesh.texCoords = static_cast<float*>(allocFromHeap(8 * n, heap, 4, 8 * size_t(n)));
    mesh.colorRates = static_cast<float*>(allocFromHeap(4 * n, heap, 4, 4 * size_t(n)));
    mesh.index.indices = static_cast<uint16_t*>(allocFromHeap(2 * uint32_t(indices), heap, 4, 2 * size_t(uint32_t(indices))));
}

// 0x00496DE4
void PrimitiveRendererCTR::setMeshVertex(PrimitiveMesh& mesh, const Vertex* table, int32_t vertices, int32_t indices) {
    if (vertices > 0) {
        if (!mesh.positions)
            originalFaults(0x00496E2C, "no room for a mesh's positions: they are written through null");
        if (!mesh.texCoords)
            originalFaults(0x00496E48, "no room for a mesh's texture coordinates: they are written through null");
        if (!mesh.colorRates)
            originalFaults(0x00496E68, "no room for a mesh's color rates: they are written through null");
    }
    for (int32_t i = 0; i < vertices; ++i) {
        const Vertex& v = table[i];
        mesh.positions[3 * i] = v.pos[0];
        mesh.positions[3 * i + 1] = v.pos[1];
        mesh.positions[3 * i + 2] = v.pos[2];
        mesh.texCoords[2 * i] = v.uv[0];
        mesh.texCoords[2 * i + 1] = v.uv[1];
        mesh.colorRates[i] = v.color[0];
    }
    const uint32_t n = uint32_t(vertices);
    flushDataCache(mesh.positions, 12 * n);
    flushDataCache(mesh.texCoords, 8 * n);
    flushDataCache(mesh.colorRates, 16 * n);   // four times the array: the blocks after it in the heap too
    flushDataCache(mesh.index.indices, 2 * uint32_t(indices));
    mesh.vertex.enableArray(attribute(shapeSymbols[6]), physical(mesh.positions, 12 * n), 0xB);   // 0x00112D70
    mesh.vertex.enableArray(attribute(shapeSymbols[7]), physical(mesh.texCoords, 8 * n), 7);
    mesh.vertex.enableArray(attribute(shapeSymbols[8]), physical(mesh.colorRates, 4 * n), 3);
    mesh.index.physical = physical(mesh.index.indices, 2 * uint32_t(indices));
    mesh.index.count = uint32_t(indices);
    mesh.index.m0C = 0;
}

// 0x00496CCC: from (-0.5, 0, 0) to (0.5, 0, 0), its texture coordinates (0, 0.5) and (1, 0.5), its color rates 0 and 1.
void PrimitiveRendererCTR::makeLineMesh(Heap* heap) {
    PrimitiveMesh& mesh = meshes[1];
    allocMesh(heap, mesh, 2, 2);
    if (!mesh.positions)
        originalFaults(0x00496D08, "no room for the line's positions: they are written through null");
    const float positions[6] = {-0.5f, 0.0f, 0.0f, 0.5f, 0.0f, 0.0f};
    for (int i = 0; i < 6; ++i)
        mesh.positions[i] = positions[i];
    if (!mesh.texCoords)
        originalFaults(0x00496D30, "no room for the line's texture coordinates: they are written through null");
    const float uvs[4] = {0.0f, 0.5f, 1.0f, 0.5f};
    for (int i = 0; i < 4; ++i)
        mesh.texCoords[i] = uvs[i];
    if (!mesh.colorRates)
        originalFaults(0x00496D4C, "no room for the line's color rates: they are written through null");
    mesh.colorRates[0] = 0.0f;
    mesh.colorRates[1] = 1.0f;
    if (!mesh.index.indices)
        originalFaults(0x00496D5C, "no room for the line's indices: they are written through null");
    mesh.index.indices[0] = 0;
    mesh.index.indices[1] = 1;
    mesh.vertex.enableArray(attribute(lineSymbols[6]), physical(mesh.positions, sizeof positions), 0xB);
    mesh.vertex.enableArray(attribute(lineSymbols[7]), physical(mesh.texCoords, sizeof uvs), 7);
    mesh.vertex.enableArray(attribute(lineSymbols[8]), physical(mesh.colorRates, 2 * sizeof(float)), 3);
    mesh.index.physical = physical(mesh.index.indices, 2 * sizeof(uint16_t));
    mesh.index.count = 2;
    mesh.index.m0C = 0;
}

// 0x00496FEC: the cube's twelve edges as one strip, 17 indices.
void PrimitiveRendererCTR::makeCubeOutline(Heap* heap) {
    IndexStream& s = indexStreams[1];
    uint16_t* indices = static_cast<uint16_t*>(allocFromHeap(0x22, heap, 4, 0x22));
    s.indices = indices;
    if (!indices)
        originalFaults(0x00497014, "no room for the cube's outline: its indices are written through null");
    const uint16_t order[17] = {0, 1, 2, 3, 0, 7, 6, 1, 2, 5, 6, 7, 4, 5, 4, 3, 0};
    for (int i = 0; i < 17; ++i)
        indices[i] = order[i];
    s.physical = physical(indices, sizeof order);
    s.count = 0x11;
    s.m0C = 0;
}

// 0x00496958
void PrimitiveRendererCTR::prepareImpl(Heap* heap, const SafeString& path) {
    ScopedCurrentHeapSetter current(heap);
    FileDevice::LoadArg arg;
    arg.path = SafeString(path.cstr());
    arg.alignment = 0x20;
    uint8_t* bytes = FileDeviceMgr::tryLoad(FileDeviceMgr::sInstance, arg);   // 0x0048E4B4
    prepareFromBinaryImpl(heap, bytes, arg.readSize);
}

// 0x00494F60
PrimitiveRenderer* PrimitiveRenderer::createInstance(Heap* heap) {
    if (!sInstance) {
        void* block = allocFromHeap(k3dsSize, heap, 4, sizeof(PrimitiveRenderer));   // 0x0010CEE0
        if (!block)
            originalFaults(0x0010DA88, "no room for the primitive renderer: its disposer is made at 0x10");
        PrimitiveRenderer* r = new (block) PrimitiveRenderer(heap, Heap::address3ds(block));
        sSingletonDisposer_ = &r->singletonDisposer;
        sInstance = r;
    }
    return sInstance;
}

PrimitiveRenderer::PrimitiveRenderer(Heap* heap, uint32_t address3ds)
    : singletonDisposer(heap, address3ds + 0x10), disposer(this, address3ds) {
    albw::mtx34_copy(modelMtx, kIdentity);
}

// 0x00495030
void PrimitiveRenderer::deleteSingleton_() {
    if (!sInstance)
        originalFaults(0x0049505C, "no primitive renderer: its vtable is read through null");
    sInstance->disposer.~Disposer();   // its slot 0
    sInstance = nullptr;
}

// 0x004952D0
PrimitiveRenderer::Disposer::~Disposer() { freeBlock(owner_->impl); }

// 0x004950E8
void PrimitiveRenderer::prepare(Heap* heap, const SafeString& path) {
    void* block = allocFromHeap(PrimitiveRendererCTR::k3dsSize, heap, 4, sizeof(PrimitiveRendererCTR));   // 0x0010CF28
    impl = block ? new (block) PrimitiveRendererCTR : nullptr;
    if (!impl)
        originalFaults(0x00495114, "no room for the primitive renderer's implementation: its vtable is read through null");
    impl->prepareImpl(heap, path);
}

namespace {

// Our renderer told of `count` of a shader's rows, four floats each.
void tellRows(uint8_t first, const float* v, uint32_t count, albw_gfx::record::Stage stage = albw_gfx::record::Stage::Vertex) {
    if (!albw_gfx::record::told)
        return;
    albw_gfx::record::Rows rows{stage, first, std::vector<albw_gfx::record::Row>(count)};
    std::memcpy(rows.rows.data(), v, count * sizeof(albw_gfx::record::Row));
    albw_gfx::record::tell(std::move(rows));
}

// Four floats given to a shader's uniform as they are, the last first (six words).
uint32_t* writeUniform(uint32_t* out, uint8_t reg, const float v[4]) {
    tellRows(reg, v, 1);
    *out++ = reg | 0x80000000;
    *out++ = 0x804F02C0;
    for (int i = 3; i >= 0; --i)
        std::memcpy(out++, &v[i], 4);
    return out;
}

// A whole matrix given to a shader's uniform. The word after it is left as the block had it, as the original does.
uint32_t* writeMatrix(uint32_t* out, uint8_t reg, const float m[16]) {
    out[0] = reg | 0x80000000;
    out[1] = 0x000F02C0;
    albw::mtx44_to_shader_constants(out + 2, m, 0x00FF02C1);   // 0x00115108
    tellRows(reg, m, 4);
    return out + 20;
}

}  // namespace

uint32_t* PrimitiveRendererCTR::space(uint32_t words, uint32_t pc) const {
    return albw::gpu::commandSpace(commands, words, pc);
}

// 0x00496CBC
void PrimitiveRendererCTR::setCamera(const albw::display::Camera& camera) {
    std::memcpy(view, camera.view, sizeof view);   // 0x001151EC
}

// 0x00496F2C
void PrimitiveRendererCTR::setProjection(albw::display::OrthoProjection& p) { setProjection(p.finishedMatrix()); }   // 0x0057D5C4

void PrimitiveRendererCTR::setProjection(const float finished[16]) { std::memcpy(projection, finished, sizeof projection); }   // 0x00115224

// 0x00497DBC
void PrimitiveRendererCTR::begin() {
    m324 = kNone;
    lastMesh = nullptr;
    texture = nullptr;
    commands = start = albw::gpu::State::instance().cursor;   // 0x006003D8 with 0x208
    uint32_t* out = space(4 + 0x26 + 12 * 6, 0x00497E08);
    *out++ = 0;
    *out++ = 0x000F0201;
    *out++ = 0;
    *out++ = 0x000F0202;
    std::memset(out, 0, 4 * 0x26);   // 0x00110490
    out[1] = 0x823F0203;
    out += 0x26;
    for (uint32_t i = 0; i < 12; ++i) {
        *out++ = i;
        *out++ = 0x803F0232;
        for (int k = 0; k < 4; ++k)
            *out++ = 0;
    }
    wrote(4 + 0x26 + 12 * 6);
    albw_gfx::record::tell(albw_gfx::record::Inputs{std::vector<albw_gfx::record::Input>(12)});   // no arrays, and every constant 0
    for (uint8_t i = 0; i < 12; ++i)
        albw_gfx::record::tell(albw_gfx::record::InputValue{i, {}});
}

// 0x00601354
void PrimitiveRendererCTR::end() { albw::gpu::advanceCursor((commands - start) & ~3u); }

void PrimitiveRendererCTR::forgetMesh(uint32_t pc) {
    uint32_t words[12 * 10];
    const uint32_t count = uint32_t(lastMesh->vertex.makeDisableCommands(words) - words);   // 0x005630C8
    std::memcpy(space(count, pc), words, 4 * count);
    wrote(count);
}

// A shader's list, then its first two uniforms: the view and projection in one, and the identity.
void PrimitiveRendererCTR::writeShader(const Pass& pass, const nn::gr::BindSymbol* symbols, uint32_t pc) {
    static const float kRow[4] = {0.0f, 0.0f, 0.0f, 1.0f};   // 0x007A93A8
    static const float kIdentity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};   // 0x007A9860
    if (lastMesh) {
        forgetMesh(0x00563108);
        lastMesh = nullptr;
    }
    std::memcpy(space(pass.words, pc), pass.commands, 4 * pass.words);   // 0x0010E3C4
    albw_gfx::record::tell_call(pass.commands);
    wrote(pass.words);
    float view44[16], both[16];
    albw::mtx44_from_mtx34_row(view44, view, kRow);      // 0x00115234
    albw::mtx44_multiply(both, projection, view44);      // 0x00115960
    uint32_t* const out = space(40, pc);
    writeMatrix(writeMatrix(out, symbols[0].first, both), symbols[1].first, kIdentity);
    wrote(40);
}

// 0x004979CC
void PrimitiveRendererCTR::setKind(uint32_t kind, const PrimitiveTexture* picture) {
    static const float kZero[4] = {0.0f, 0.0f, 0.0f, 0.0f};   // 0x007A93F8
    static const float kOne[4] = {1.0f, 1.0f, 1.0f, 1.0f};    // 0x007A93E8
    if (kind == kPlain || kind == kTextured) {
        if (m324 != kPlain && m324 != kTextured)
            writeShader(shapes, shapeSymbols, 0x00497A58);
    } else if (kind == kLines) {
        if (m324 != kLines) {
            writeShader(lines, lineSymbols, 0x00497B1C);
            const albw::display::DisplayState* const d = albw::display::DisplayState::sInstance;   // 0x00715160
            if (!d)
                originalFaults(0x00497BB4, "no display state: its viewport's size read through null");
            uint32_t* const out = space(6, 0x00497BB8);
            const float v[4] = {float(d->mDC), float(d->mE0), float(d->mDC * d->mE0), 2.0f};
            out[0] = lineSymbols[9].first | 0x80000000;
            out[1] = 0x804F0290;
            for (int i = 0; i < 4; ++i)
                std::memcpy(out + 2 + i, &v[3 - i], 4);
            wrote(6);
            tellRows(lineSymbols[9].first, v, 1, albw_gfx::record::Stage::Geometry);
        } else {
            uint32_t* const out = space(2, 0x00497C08);
            out[0] = 0;
            out[1] = 0x00030280;
            wrote(2);
            albw_gfx::record::tell(albw_gfx::record::Switches{albw_gfx::record::Stage::Geometry, 0});
        }
    }

    uint32_t words[128];
    uint32_t* out = words;
    if (kind == kPlain || kind == kLines) {
        if (m324 != kPlain && m324 != kLines) {
            out = nn::gr::writeTextureCommands(units[0], out, true);      // 0x00563710
            out = albw::display::combinerCommands(combiners[0], out);    // 0x00563918
            out = writeUniform(out, lineSymbols[4].first, kZero);
            out = writeUniform(out, lineSymbols[5].first, kOne);
        }
    } else if (kind == kTextured) {
        if (texture != picture) {
            if (!picture)
                originalFaults(0x00497CEC, "no picture for a textured shape: its vtable read through null");
            nn::gr::Unit& u = units[1].first.unit;
            u.m00 = picture->address();
            u.m04 = picture->width();
            u.m06 = picture->height();
            u.m08 = picture->format();
            u.m14[1] = picture->lastLevel();
            out = nn::gr::writeTextureCommands(units[1], out, true);
        }
        if (m324 != kTextured)
            out = albw::display::combinerCommands(combiners[1], out);
    }
    const uint32_t count = uint32_t(out - words);
    std::memcpy(space(count, 0x00563230), words, 4 * count);
    wrote(count);
    m324 = uint8_t(kind);
    texture = picture;
}

// 0x004968B4
void PrimitiveRendererCTR::drawMesh(PrimitiveMesh& mesh, const IndexStream& index) {
    if (lastMesh != &mesh) {
        if (lastMesh)
            forgetMesh(0x00563108);
        nn::gr::Vertex& v = mesh.vertex;
        if (v.m000 == 0) {
            albw_gfx::record::tell_list_begins();
            v.m000 = uint32_t(v.makeEnableCommands(v.commands) - v.commands);   // 0x00113388
            albw_gfx::record::tell_list_ends(v.commands);
        }
        albw_gfx::record::tell_call(v.commands);
        std::memcpy(space(v.m000, 0x0049692C), v.commands, 4 * v.m000);          // 0x00110D44
        wrote(v.m000);
    }
    nn::gr::IndexStream s;
    s.address = index.physical;
    s.count = index.count;
    s.bytes = index.m0C;
    uint32_t* const out = space(18, 0x00113314);
    albw_gfx::record::Piece piece;
    piece.source.kind = albw_gfx::record::Source::Primitive;
    piece.source.part = uint32_t(&mesh >= moreMeshes && &mesh < moreMeshes + 2 ? 7 + (&mesh - moreMeshes) : &mesh - meshes);
    piece.moving_first = shapeSymbols[1].first;   // its matrix
    piece.moving_count = 3;
    wrote(uint32_t(nn::gr::makeDrawCommands(out, s, piece) - out));   // 0x001132E8
    lastMesh = &mesh;
}

void PrimitiveRendererCTR::writeShape(const float model[12], const float color0[4], const float color1[4], uint32_t pc) {
    uint32_t* const out = space(28, pc);
    out[0] = shapeSymbols[1].first | 0x80000000;
    out[1] = 0x000F02C0;
    albw::mtx34_to_shader_constants(out + 2, model, 0x00BF02C1);   // 0x001150CC; the word after it left as it was
    tellRows(shapeSymbols[1].first, model, 3);
    writeUniform(writeUniform(out + 16, shapeSymbols[2].first, color0), shapeSymbols[3].first, color1);   // 0x004A1828
    wrote(28);
}

// 0x00496A28
void PrimitiveRendererCTR::drawQuad(const float model[12], const float color0[4], const float color1[4]) {
    setKind(kPlain, nullptr);
    writeShape(model, color0, color1, 0x00496A64);
    drawMesh(meshes[0], meshes[0].index);
}

// 0x00496ABC
void PrimitiveRendererCTR::drawTexturedQuad(const float model[12], const PrimitiveTextureBase& picture, const float color0[4],
                                            const float color1[4], const float from[2], const float size[2]) {
    setKind(kTextured, dynamic_cast<const PrimitiveTexture*>(&picture));   // its slot 0, asked for 0x007275A4
    writeShape(model, color0, color1, 0x00496B54);
    const float first[4] = {from[0], from[1], 0.0f, 0.0f}, part[4] = {size[0], size[1], 0.0f, 0.0f};
    writeUniform(writeUniform(space(12, 0x00496BA0), shapeSymbols[4].first, first), shapeSymbols[5].first, part);
    wrote(12);
    drawMesh(meshes[0], meshes[0].index);
}

// 0x00496F50
void PrimitiveRendererCTR::drawBall(const float model[12], const float color0[4], const float color1[4]) {
    setKind(kPlain, nullptr);
    writeShape(model, color0, color1, 0x00496F8C);
    drawMesh(meshes[4], meshes[4].index);
}

// 0x004950C4
PrimitiveRenderer::Quad& PrimitiveRenderer::Quad::setColor(const float c0[4], const float c1[4]) {
    turned = 0;
    std::memcpy(color0, c0, sizeof color0);
    std::memcpy(color1, c1, sizeof color1);
    return *this;
}

PrimitiveRenderer::Quad PrimitiveRenderer::quadOver(const albw::display::Viewport& v, const float color[4]) {
    Quad q;
    q.size[0] = v.max[0] - v.min[0];
    q.size[1] = v.max[1] - v.min[1];
    q.setColor(color, color);
    return q;
}

namespace {

PrimitiveRendererCTR& implOf(PrimitiveRenderer* r, uint32_t pc, uint32_t implPc) {
    if (!r)
        originalFaults(pc, "no primitive renderer: its implementation read through null");
    if (!r->impl)
        originalFaults(implPc, "no implementation of the primitive renderer: its vtable read through null");
    return *r->impl;
}

}  // namespace

// 0x00494F50
void PrimitiveRenderer::setProjection(PrimitiveRenderer* r, albw::display::OrthoProjection& projection) {
    implOf(r, 0x00494F50, 0x00494F54).setProjection(projection);
}

void PrimitiveRenderer::setProjection(PrimitiveRenderer* r, const float finished[16]) {
    implOf(r, 0x00494F50, 0x00494F54).setProjection(finished);
}

// 0x004952C0
void PrimitiveRenderer::setCamera(PrimitiveRenderer* r, const albw::display::Camera& camera) {
    implOf(r, 0x004952C0, 0x004952C4).setCamera(camera);
}

// 0x00495090
void PrimitiveRenderer::begin(PrimitiveRenderer* r) { implOf(r, 0x00495090, 0x00495094).begin(); }

// 0x00495080
void PrimitiveRenderer::end(PrimitiveRenderer* r) { implOf(r, 0x00495080, 0x00495084).end(); }

// 0x00495028
void PrimitiveRenderer::setModel(const float m[12]) { std::memcpy(modelMtx, m, sizeof modelMtx); }   // 0x001151EC

void PrimitiveRenderer::placeOf(const Quad& q, float model[12]) const {
    float place[12];
    if (q.turned) {
        const float scale[3] = {q.size[1], q.size[0], 1.0f};
        const float turn[3] = {0.0f, 0.0f, albw_f32_from_bits(0x3FC90FDB)};   // a quarter turn
        albw::mtx34_from_srt(place, scale, turn, q.position);   // 0x00491D78
    } else {
        const float scale[3] = {q.size[0], q.size[1], 1.0f};
        albw::mtx34_from_scale(place, scale, q.position);       // 0x0068B134
    }
    albw::mtx34_multiply(model, modelMtx, place);               // 0x001157FC
}

// 0x00495130
void PrimitiveRenderer::drawQuad(const Quad& q) {
    float model[12];
    placeOf(q, model);
    implOf(this, 0x004951C0, 0x004951CC).drawQuad(model, q.color0, q.color1);
}

// 0x004951F0
void PrimitiveRenderer::drawTexturedQuad(const PrimitiveTextureBase& picture, const Quad& q, const PictureRect& rect) {
    float model[12];
    placeOf(q, model);
    implOf(this, 0x00495290, 0x0049529C).drawTexturedQuad(model, picture, q.color0, q.color1, rect.from, rect.size);
}

// 0x00494FFC
void PrimitiveRenderer::drawBall(const float color0[4], const float color1[4]) {
    implOf(this, 0x00495000, 0x00495008).drawBall(modelMtx, color0, color1);
}

}  // namespace sead
