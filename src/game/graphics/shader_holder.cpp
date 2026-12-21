// The shader holder (shader_holder.h), decompiled by hand.
#include "game/graphics/shader_holder.h"

#include <cstring>
#include <new>
#include <vector>

#include "crt/arm_memcpy.h"
#include "game/app/resource_root.h"
#include "game/common/not_ported.h"
#include "game/graphics/gx_allocator.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/state_commands.h"
#include "game/graphics/viewport.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"

namespace albw {
namespace display {

namespace {

const char kWorld[] = "World";                                     // 0x002C2C4C
const char kShaderPath[] = "Shader/gr_default_shader.shbin";       // 0x002C2C54
const char* const kSymbols[3] = {"user", "proj", "view"};          // 0x002C2C78, 0x002C2C80, 0x002C2C88

// Where the original builds its command lists: 0x1000 bytes of its stack, outside the FCRAM, so the upload copies
// them first (as the render singleton's).
constexpr uint32_t kStackLists3ds = 0x0FFFF000;
constexpr uint32_t kStackListWords = 0x400;

// A list's ending, from `start`: padded so the two end words finish a 16-byte line (padList, which counts only the
// length's last four bytes' worth), and ended (0x003CC030).
void finishList(std::vector<uint32_t>& lists, std::size_t start) {
    uint32_t tail[8];
    uint32_t* const from = tail + ((lists.size() - start) & 3);
    uint32_t* end = padList(tail, from, 8);
    end = endCommands(end, true);
    lists.insert(lists.end(), from, end);
}

}  // namespace

// Inlined in 0x002C2610 (0x002C27B4 to 0x002C27DC)
ShaderDraw1::ShaderDraw1() {
    layer = 0xF1;
    keyHigh = packed();
}

// Inlined in 0x002C2610 (0x002C2884 to 0x002C28BC)
ShaderDraw2::ShaderDraw2() {
    layer = 0xF1;
    mesh07 = 1;
    m88 = 0;
    keyHigh = packed();
}

ShaderHolder* ShaderHolder::sInstance;
sead::SingletonDisposer<ShaderHolder>* ShaderHolder::sSingletonDisposer_;

// 0x002C2574
ShaderHolder* ShaderHolder::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(ShaderHolder));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        ShaderHolder* h = new (block) ShaderHolder(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &h->singletonDisposer;
        sInstance = h;
    }
    return sInstance;
}

// 0x002C25DC
void ShaderHolder::deleteSingleton_() { sInstance = nullptr; }

// 0x002C2610. The shader file is loaded as the render manager's defaults are (0x001E1EDC with no factory), its bytes
// copied to a block of the current heap (0x0010BA78) and each shader set up from the copy (0x003CC530).
ShaderHolder::ShaderHolder(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {
    for (FixedPtrArray4& a : arrays)
        a.array.ptrNum = 0;   // 0x002C29F8 to 0x002C2A04, again

    sead::ResourceLoadArg arg;
    arg.path = sead::SafeString(kShaderPath);
    arg.alignment = 0x20;
    arg.archiveName = sead::SafeString(kWorld);
    arg.b34 = 7;
    arg.b35 = 0;
    arg.b36 = 0xF;
    arg.b37 = 0;
    arg.b38 = 0;
    if (!ResourceRoot::sInstance)
        originalFaults(0x001E1F8C, "no resource root: its load reads its slot through null");
    const sead::LoadedResource* const file = ResourceRoot::sInstance->load(arg);
    if (!file)   // FIX (A): docs/fixes.md
        originalFaults(0x002C2948, "no default shader file: its size is read through null");
    binarySize = file->dataSize;
    void* const copy = sead::allocFromCurrentHeap(binarySize, binarySize ? binarySize : 1);   // 0x0010BA78
    if (!copy && binarySize)   // FIX (A): docs/fixes.md
        originalFaults(crt::memcpyFirstAccess(0, sead::Heap::address3dsOf(file->data), binarySize),
                       "no room for the shader file's copy: copied into null");
    binary = static_cast<uint8_t*>(copy);
    binary3ds = copy ? sead::Heap::address3ds(copy) : 0;
    if (binarySize)
        std::memcpy(binary, file->data, binarySize);   // 0x0010E3C4
    for (int i = 0; i < 3; ++i)
        shaders[i].setUp(binary, binarySize, i, -1);   // 0x003CC530
    nn::gr::BindSymbol* const symbols[3] = {&user, &proj, &view};
    for (int i = 0; i < 3; ++i)
        shaders[1].searchBindSymbol(*symbols[i], kSymbols[i]);   // 0x00562DFC
    for (uint8_t& b : m37C88)
        b = 0;

    // The fixed commands with the first shader's full load, then each shader's switch, built one after another on the
    // stack and uploaded to VRAM together.
    std::vector<uint32_t> lists;
    {
        uint32_t state[0x100];
        uint32_t* end = shaderStateCommands(state);   // 0x003CBF44
        lists.assign(state, end);
    }
    shaders[0].makeFullCommand(lists);   // 0x00562B24
    finishList(lists, 0);
    const uint32_t fixedWords = uint32_t(lists.size());
    uint32_t words[3];
    for (int i = 0; i < 3; ++i) {
        const std::size_t start = lists.size();
        shaders[i].makeShaderCommand(lists, true);   // 0x00562F64
        finishList(lists, start);
        words[i] = uint32_t(lists.size() - start);
    }
    // FIX (A): past its 0x1000 bytes the original's lists run over the rest of its stack (docs/fixes.md).
    if (lists.size() > kStackListWords)
        stopProgram(kExitNotPorted, "the shader holder's command lists past the original's 0x1000 bytes of stack");
    const uint32_t bytes = uint32_t(lists.size()) * 4;
    GxAllocator* const gx = GxAllocator::sInstance;   // 0x0070BB50
    if (!gx)
        originalFaults(0x001B7A10, "no graphics allocator: its VRAM is asked for through null");
    const uint32_t vram = gx->allocateVram(bytes, 0x10, 2);   // 0x001B79FC
    uint32_t next = vram;
    if (fixedWords) {
        fixedList.vram = (vram + 15) & ~15u;
        next = fixedList.vram + fixedWords * 4;
    } else {
        fixedList.vram = 0;
    }
    fixedList.words = fixedWords;
    for (int i = 0; i < 3; ++i) {
        if (words[i]) {
            shaderLists[i].vram = (next + 15) & ~15u;
            next = shaderLists[i].vram + words[i] * 4;
        } else {
            shaderLists[i].vram = 0;
        }
        shaderLists[i].words = words[i];
    }
    RenderMgr::uploadToVram(lists.data(), kStackLists3ds, vram, bytes);   // 0x00504ED0
}

}  // namespace display
}  // namespace albw
