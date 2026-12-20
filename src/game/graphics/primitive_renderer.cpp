// sead's primitive renderer (primitive_renderer.h), decompiled by hand.
#include "game/graphics/primitive_renderer.h"

#include <cstring>
#include <new>
#include <vector>

#include "game/common/not_ported.h"
#include "game/engine/camera_math.h"
#include "game/sead/file_device.h"
#include "game/sead/heap.h"

namespace sead {

using albw::originalFaults;

namespace {

void meshesNotPorted(PrimitiveRendererCTR*, Heap*) { albw::notPorted(0x00496C18); }

// The 3x4 identity the static initializer 0x005A8630 writes at 0x007A96F0, which 0x00494F60 copies.
constexpr float kIdentity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};

// The names the two passes bind, in the order of their symbols (the strings at 0x004974C4 to 0x00497514).
constexpr const char* kSymbolNames[10] = {"wvp",    "user",   "color0",    "color1",    "uv_src",
                                          "uv_size", "Vertex", "TexCoord0", "ColorRate", "dmp_Line.width"};

}  // namespace

void (*PrimitiveRendererCTR::sMakeMeshes)(PrimitiveRendererCTR*, Heap*) = meshesNotPorted;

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
    sMakeMeshes(this, heap);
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
