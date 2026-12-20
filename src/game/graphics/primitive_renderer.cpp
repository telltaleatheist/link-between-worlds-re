// sead's primitive renderer (primitive_renderer.h), decompiled by hand.
#include "game/graphics/primitive_renderer.h"

#include <cstring>
#include <new>
#include <vector>

#include "game/common/not_ported.h"
#include "game/engine/camera_math.h"
#include "game/graphics/gpu_memory.h"
#include "game/sdk/gx.h"
#include "game/sead/file_device.h"
#include "game/sead/heap.h"

namespace sead {

using albw::originalFaults;

namespace {

using PrimitiveRendererUtil::Vertex;

uint32_t addressOf(const void* p) { return p ? Heap::address3ds(p) : 0; }

uint32_t physical(const void* p) { return nn::gx::virtualToPhysical(addressOf(p)); }   // 0x001139F8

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
    stream.physical = physical(indices);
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
        s.physical = physical(indices);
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
    mesh.vertex.enableArray(attribute(shapeSymbols[6]), physical(mesh.positions), 0xB);   // 0x00112D70
    mesh.vertex.enableArray(attribute(shapeSymbols[7]), physical(mesh.texCoords), 7);
    mesh.vertex.enableArray(attribute(shapeSymbols[8]), physical(mesh.colorRates), 3);
    mesh.index.physical = physical(mesh.index.indices);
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
    mesh.vertex.enableArray(attribute(lineSymbols[6]), physical(mesh.positions), 0xB);
    mesh.vertex.enableArray(attribute(lineSymbols[7]), physical(mesh.texCoords), 7);
    mesh.vertex.enableArray(attribute(lineSymbols[8]), physical(mesh.colorRates), 3);
    mesh.index.physical = physical(mesh.index.indices);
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
    s.physical = physical(indices);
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

}  // namespace sead
