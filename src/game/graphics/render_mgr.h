// The render task's manager (0x00504C5C, 0x118 bytes at 0x0070BC28): its two resource factories, the default shader's
// uniform records, a command list of its own and its lock (docs/render-task.md). The binary has no type names; these
// names are ours.
#ifndef ALBW_GAME_GRAPHICS_RENDER_MGR_H
#define ALBW_GAME_GRAPHICS_RENDER_MGR_H

#include <cstdint>

#include "game/graphics/bch_file.h"
#include "game/sead/critical_section.h"
#include "game/sead/ptr_array.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/singleton.h"

namespace nn {
namespace gr {
struct UnitSet;
}
}

namespace sead {
class Heap;
}

namespace albw {
namespace display {

// A .bch resource (vtable 0x006D3BC8, 0x120 bytes): a named resource, then a disposer at +0xB4 (vtable 0x006D3BF4)
// that joins the current heap, then the file as its loader prepared it (docs/bch.md). What 0x00504D48 casts to.
class BchResource : public sead::NamedResource, public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x120;
    static constexpr uint32_t kDisposerAt = 0xB4;
    explicit BchResource(uint32_t address3ds);   // 0x00234700
    ~BchResource() override;
    // 0x00233F4C: the file's parts placed (the commands, data and block B moved to VRAM when the last load allowed it
    // and there is room), the file prepared (0x003FCCF8), each model's materials given their shaders, LUTs and
    // textures (0x003FC460, looking in the file, then the default shader, the LUT file and one more: bindModels),
    // the moved parts' bytes sent to VRAM, then an object for each model (0x0016E460, 0x0016DAD0) and animation
    // (0x00133984, bound to the first model by 0x00133600).
    void create_(uint8_t* bytes, uint32_t size, sead::Heap* heap) override;
    void letGo() override;   // 0x003FD0C0, which runs on into 0x003FD0C8: the prepared file let go of
    // 0x0023387C, nothing for a file with nothing in VRAM: its prepared file let go of, then set up again as create_ does
    // with every part in main memory (its blocks A and B in `heap`), its models given their materials' files and textures
    // again. The render holder's first lock is held throughout.
    void leaveVram(sead::Heap* heap) override;
    // 0x0023437C to 0x00234444, create_'s walk of the models: each model's materials bound (0x003FC460) in the file
    // itself, then, while a name is still not found, the default shader's file (the render manager's +0xB0), the LUT
    // file (+0xB4) and the resource at 0x0070BC24 (else the one at 0x0070C8E0's +0x7728), kept at +0xE0.
    void bindModels() { bindModels_(kCreateFaults); }
    // 0x00233F4C up to its call of 0x003FCCF8: the parts placed.
    void place_(uint8_t* bytes, uint32_t size, sead::Heap* heap);

    H3dResource* h3d = nullptr;            // +0xC4: made by create_ in the load's heap
    sead::PtrArrayImpl models = {0, 0, nullptr};       // +0xC8: an object for each model (0x0016E460)
    sead::PtrArrayImpl animations = {0, 0, nullptr};   // +0xD4: an object for each animation (0x00133984, 0x00133600)
    BchResource* fallback = nullptr;       // +0xE0: the last resource bindModels looked in after the LUT file
    bool sectionsSet = false;              // ours: whether create_ set +0xE4 to +0x100
    BchPlace sections[kBchSectionCount];   // +0xE4 to +0x108 (+0x104 and +0x108 cleared by the constructor)
    uint32_t m10C = 0;                     // +0x10C
    BchPlace dataRead;                     // +0x110: the data as read, when it moved to VRAM
    BchPlace dataExtRead;                  // +0x114: the data's extension as read, when it moved
    BchPlace commandsRead;                 // +0x118: the commands as read, when they moved
    uint8_t moved = 0;                     // +0x11C: 1 once a part moved to VRAM
    uint8_t m11D = 0;                      // +0x11D: the last load's +0x37 (0x0070BC21)

private:
    // Where create_ and leaveVram, whose code for these parts is the same, read what may not be there.
    struct Faults {
        uint32_t header, heap, h3d, contents, entry, mgr, shader, lut;
    };
    static const Faults kCreateFaults, kLeaveFaults;
    void placeParts_(uint8_t* bytes, uint32_t size, sead::Heap* heap, const Faults& at);
    void bindModels_(const Faults& at);
    void tellData_() const;   // ours: our renderer told where the vertices, corners and pictures are, by the GPU's address of them
    void sendParts_();   // 0x00234448, 0x00233DC8: the moved parts' bytes sent to VRAM
};

// A texture's GPU commands in a .ctpk resource (12 bytes, cleared by 0x00103D1C): the words written, the room for
// them and the words.
struct CtpkCommands {
    static constexpr uint32_t k3dsSize = 0xC;
    int32_t num = 0;             // +0x00
    int32_t max = 0;             // +0x04
    uint32_t* words = nullptr;   // +0x08: 0x100 bytes from the load's heap
};

// A .ctpk resource (vtable 0x006D3C04, 0xC4 bytes): a named resource, then each texture's commands and its texture
// units (docs/texture-files.md, "How the game reads a CTPK").
class CtpkResource : public sead::NamedResource {
public:
    static constexpr uint32_t k3dsSize = 0xC4;
    // 0x0023480C: for each texture of the file, a set of texture units (0x003CD3DC) given the image's address, size,
    // format and levels, and its GPU commands (0x00563710) in 0x100 bytes; both arrays and the commands from `heap`.
    void create_(uint8_t* bytes, uint32_t size, sead::Heap* heap) override;

    int32_t commandCount = 0;              // +0xB4
    CtpkCommands* commands = nullptr;      // +0xB8
    int32_t textureCount = 0;              // +0xBC
    nn::gr::UnitSet* textures = nullptr;   // +0xC0
};

// The most levels 0x0011E4B4 copies the sizes of into 0x0023480C's frame (0x50 bytes at sp+0x20).
constexpr int32_t kCtpkLevelRoom = 20;

// 0x0011E4B4: texture `index` of the .ctpk file at `ctpk` (`size` bytes, at `ctpk3ds` on the 3DS): its levels' count
// (its +0x14) in *levels and that many words from the file's word at its +0x18 in `sizes`; it answers the image's
// address, the file's start plus the file's +0x08 plus the texture's +0x08. 0, with nothing written, for no file, no
// place for the answers or a texture past the file's count.
uint32_t ctpkTextureImage(int32_t* levels, uint32_t* sizes, const uint8_t* ctpk, uint32_t size, uint32_t ctpk3ds,
                          int32_t index);

// The factory of .bch files (vtable 0x006F6EBC) and of .ctpk files (0x006F6EE4): sead's direct factory with a
// resource of their own.
class BchResourceFactory : public sead::ResourceFactory {
public:
    static constexpr uint32_t k3dsSize = 0x4C;
    explicit BchResourceFactory(uint32_t address3ds) : ResourceFactory(address3ds) {}
    ~BchResourceFactory() override;   // 0x0068941C: not ported, stops the program
    sead::LoadedResource* newResource_(sead::Heap* heap, int32_t alignment) override;   // 0x006893EC
};
class CtpkResourceFactory : public sead::ResourceFactory {
public:
    static constexpr uint32_t k3dsSize = 0x4C;
    explicit CtpkResourceFactory(uint32_t address3ds) : ResourceFactory(address3ds) {}
    ~CtpkResourceFactory() override;   // 0x006894CC: not ported, stops the program
    sead::LoadedResource* newResource_(sead::Heap* heap, int32_t alignment) override;   // 0x00689420
};

// 0x44 bytes: a command list over memory its owner gives, laid out as the GPU layer's blocks are (gpu_memory.h's
// BlockNode). Its commands are the renderer's (FIX (A), docs/fixes.md): only the bookkeeping is kept.
struct CommandList {
    // 0x005FF938: cleared, then `size` bytes of commands at `commands` and `capacity` records of 28 bytes at
    // `records`, which are cleared.
    void init(uint32_t size, void* commands, uint32_t capacity, void* records);
    void clear();   // 0x005FF7F0: the records cleared and the counts reset, when it has memory

    uint32_t id = 0;               // +0x00
    void* commands = nullptr;      // +0x04
    uint32_t size = 0;             // +0x08
    uint32_t used = 0;             // +0x0C
    uint32_t m10 = 0;              // +0x10
    uint32_t m14 = 0;              // +0x14
    void* records = nullptr;       // +0x18
    uint32_t recordCapacity = 0;   // +0x1C
    uint32_t recordCount = 0;      // +0x20
    uint32_t m24 = 0;              // +0x24
    uint32_t recordIndex = 0;      // +0x28
    uint32_t mode = 0;             // +0x2C
    uint32_t m30 = 0;              // +0x30
    uint32_t m34 = 0;              // +0x34
    uint32_t m38 = 0;              // +0x38
    uint8_t m3C = 0;               // +0x3C
    uint8_t m3D = 0;               // +0x3D
    uint32_t m40 = 0;              // +0x40
};

// 0x0050525C's record (0x48 bytes): a uniform's number, the uniform, and its slots for WrldMtx, NormMtx, UnivReg,
// HslGCol, HslSCol, HslSDir, MatAmbi and MatDiff.
struct UniformRecord {
    static constexpr uint32_t k3dsSize = 0x48;
    uint8_t index = 0;                        // +0x00
    const BchShaderSetUp* uniform = nullptr;   // +0x04: the shader record
    UniformSlot slots[8];                     // +0x08
};

// 0x005616A0: the symbol named `name` looked up for the slot in the shader it names (its table byte 1: the geometry
// shader, else the vertex shader); nn::gr::searchSymbol has the rest.
bool findUniform(const nn::gr::Shader& shader, UniformSlot& slot, const char* name);

class RenderMgr {
public:
    static constexpr uint32_t k3dsSize = 0x118;

    static RenderMgr* sInstance;                                    // 0x0070BC28
    static sead::SingletonDisposer<RenderMgr>* sSingletonDisposer_;   // 0x0070BC2C
    // 0x00504C5C: made once in `heap` (the current heap when null); with no room, null.
    static RenderMgr* createInstance(sead::Heap* heap);
    // What the singleton disposer's destructor (0x00505420) does past its check. Not ported, stops the program.
    static void deleteSingleton_();

    RenderMgr(sead::Heap* disposerHeap, uint32_t address3ds);   // 0x0050547C, after the disposer

    // 0x00505094: the default shader and the lookup table loaded, with a record per uniform of the shader between.
    // `mgr` may be null (the instance when there was no room for it).
    static void loadDefaults(RenderMgr* mgr);
    // 0x00504D48: the file `name` names loaded through the resource root with the .bch factory.
    struct LoadArg;
    static sead::LoadedResource* load(RenderMgr* mgr, const LoadArg& arg);
    // 0x00504BC4: the argument for the file `name` in the "World" archive, looked for in boot record 4 and those below it.
    static LoadArg loadArg(const sead::SafeString& name);
    // 0x0050525C: a record for uniform `index`, made in `heap` (the current heap when null) and kept in the table at
    // that index (at 0 when the index is past the table's end).
    UniformRecord* makeUniformRecord(uint32_t index, const BchShaderSetUp* uniform, sead::Heap* heap);

    // 0x00504ED0: `size` bytes copied from `src` (`src3ds` its 3DS address) into VRAM at `dst`, when `dst` is in VRAM
    // and there are bytes: a copy of them in a block of the current heap when they are outside the 3DS's device
    // memory (0x14000000 on), the copy handed to the renderer (FIX (A)) under the manager's lock and the display
    // state's, the block let go.
    static void uploadToVram(const void* src, uint32_t src3ds, uint32_t dst, uint32_t size);

    sead::SingletonDisposer<RenderMgr> singletonDisposer;   // +0x00
    uint32_t uniformCount = 0;                // +0x10
    UniformRecord** uniforms = nullptr;       // +0x14
    BchResourceFactory bchFactory;            // +0x18
    CtpkResourceFactory ctpkFactory;          // +0x64
    sead::LoadedResource* shader = nullptr;   // +0xB0: "Shader/nwh3d_DefaultShader.bch"
    sead::LoadedResource* lut = nullptr;      // +0xB4: "LUT/common_lut.bch"
    CommandList commands;                     // +0xB8
    sead::CriticalSection lock;               // +0xFC
};

// 0x00504D48's argument (0x50 bytes on 0x00505094's stack): sead's load argument, the name, and three more.
struct RenderMgr::LoadArg {
    sead::ResourceLoadArg arg;     // +0x00
    sead::SafeString name;         // +0x3C
    sead::Heap* heap = nullptr;    // +0x44
    sead::FileDevice* device = nullptr;   // +0x48: the load argument's device (+0x24)
    uint8_t m4C = 1;               // +0x4C
};

// 0x0070BC20 and 0x0070BC21: what the last load was given (its +0x4C and +0x37); 0x0070BC40: the name it is loading.
extern uint8_t gLoadFlag;
extern uint8_t gLoadByte37;
// 0x0070BC24: a .bch resource the models' names are looked for in after the LUT file: the textures Link's items share, while
// their models are read (LinkModels::readItems).
extern BchResource* gModelFallback;
extern const char* gLoadingName;

}  // namespace display
}  // namespace albw

#endif
