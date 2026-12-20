// sead's primitive renderer: the singleton the root task's prepare makes (0x00715190), and its 3DS implementation,
// which loads its shader from the player's RomFS ("World/Shader/primitive_renderer_ctr.bsm") and keeps the GPU commands
// that load it (docs/render-task.md, "The primitive renderer"). The binary has no type names: the class names are
// sead's (its PrimitiveRenderer and PrimitiveRendererCTR), taken because the layout matches theirs (the singleton's
// disposer, the implementation at +0x20, a model matrix at +0x24) and the shader's file name says so; the members'
// names are ours.
#ifndef ALBW_GAME_GRAPHICS_PRIMITIVE_RENDERER_H
#define ALBW_GAME_GRAPHICS_PRIMITIVE_RENDERER_H

#include <cstdint>

#include "game/graphics/primitive_util.h"
#include "game/sdk/gr_render_parts.h"
#include "game/sdk/gr_shader_full.h"
#include "game/sdk/gr_vertex.h"
#include "game/sead/disposer.h"
#include "game/sead/safe_string.h"
#include "game/sead/singleton.h"

namespace sead {

class Heap;

// A list of indices for a draw (0x10 bytes): the indices, where the GPU reads them, their number and a flag.
struct IndexStream {
    uint16_t* indices = nullptr;   // +0x00
    uint32_t physical = 0;         // +0x04: a 3DS physical address
    uint32_t count = 0;            // +0x08
    uint8_t m0C = 0;               // +0x0C
};

// A mesh of the renderer (0x7AC bytes, 0x0049790C): its vertex attributes, its index list and its three arrays, which
// the attributes read (the shader's Vertex, TexCoord0 and ColorRate). The arrays are the heap's (0x00496C18).
struct PrimitiveMesh {
    nn::gr::Vertex vertex;      // +0x000: the attribute object's first values (0x003CD328, 0x003CD2E0, 0x003CD2EC)
    IndexStream index;          // +0x790: the constructor sets all but the indices
    float* positions = nullptr;   // +0x7A0: three for each vertex
    float* texCoords = nullptr;   // +0x7A4: two for each vertex
    float* colorRates = nullptr;  // +0x7A8: one for each vertex
};

class PrimitiveRendererCTR {
public:
    static constexpr uint32_t k3dsSize = 0x48F4;

    // 0x00497E80 (vtable 0x006F6DBC): the bind symbols' kinds and tables, the unit sets, the combiners and the meshes.
    PrimitiveRendererCTR();
    PrimitiveRendererCTR(const PrimitiveRendererCTR&) = delete;
    PrimitiveRendererCTR& operator=(const PrimitiveRendererCTR&) = delete;

    // Slot 0 (0x004970E8): from the shader binary, two command lists, each with the symbols it binds: the vertex shader
    // alone (for the shapes) and with the geometry shader (for lines). A shader object (0x128E8 bytes from the heap's
    // end) is made, read twice, and freed; each list is written into the heap's largest block, which is then cut to
    // it. Then the meshes (makeMeshes), and the units' and combiners' last values. `size` is ours, for the checks.
    virtual void prepareFromBinaryImpl(Heap* heap, const uint8_t* binary, uint32_t size);
    // Slot +0x04 (0x00496958): the file at `path` read with `heap` current (when given), aligned to 0x20, then slot 0
    // on what was read.
    virtual void prepareImpl(Heap* heap, const SafeString& path);

    // A command list and the symbols bound with it.
    struct Pass {
        uint32_t* commands = nullptr;   // +0x00
        uint32_t words = 0;             // +0x04
    };

    Pass shapes;                           // +0x04
    nn::gr::BindSymbol shapeSymbols[9];    // +0x0C: wvp, user, color0, color1, uv_src, uv_size, Vertex, TexCoord0, ColorRate
    Pass lines;                            // +0x54
    nn::gr::BindSymbol lineSymbols[10];    // +0x5C: the same, then dmp_Line.width (the geometry shader's)
    nn::gr::UnitSet units[2];              // +0x0AC, +0x154
    nn::gr::Combiner combiners[2];         // +0x1FC, +0x290
    uint8_t m324 = 3;                      // +0x324
    PrimitiveMesh meshes[7];               // +0x32C: quad, line, cube, two spheres, two circles
    IndexStream indexStreams[4];           // +0x38E0: the constructor sets all but the indices
    PrimitiveMesh moreMeshes[2];           // +0x3920: two cylinders

private:
    // The meshes' part of slot 0 (0x00497378 to 0x004978B8): each mesh's arrays made in `heap` (the current heap when
    // null) and filled from its table, and the four index lists of the outlines (docs/render-task.md).
    void makeMeshes(Heap* heap);
    // 0x00496C18: a mesh's three arrays for `vertices` and its indices for `indices` made in `heap`, in that order; a
    // block the heap has no room for is null.
    static void allocMesh(Heap* heap, PrimitiveMesh& mesh, int32_t vertices, int32_t indices);
    // 0x00496DE4: the mesh's arrays filled from `table`, flushed for the GPU, and its attributes read from them (the
    // shapes' symbols); its index list's address and count.
    void setMeshVertex(PrimitiveMesh& mesh, const PrimitiveRendererUtil::Vertex* table, int32_t vertices,
                       int32_t indices);
    // 0x00496CCC: the line's mesh (meshes[1]): two vertices and two indices, read with the lines' symbols.
    void makeLineMesh(Heap* heap);
    // 0x00496FEC: the cube's outline (indexStreams[1]), 17 indices.
    void makeCubeOutline(Heap* heap);

    // One command list (0x004971B4 to 0x0049723C, and again from 0x004972F0): the heap's largest block taken (from
    // `heap`, or the current heap), the commands written into it, its count kept, and the block cut to them.
    static void makeCommands(Heap* heap, const nn::gr::FullShader& shader, Pass& pass);
};

class PrimitiveRenderer {
public:
    static constexpr uint32_t k3dsSize = 0x54;

    static PrimitiveRenderer* sInstance;                                     // 0x00715190
    static SingletonDisposer<PrimitiveRenderer>* sSingletonDisposer_;        // 0x00715194
    // 0x00494F60: made once in `heap` (the current heap when null): its singleton disposer joins that heap, its own
    // disposer the heap that holds it.
    static PrimitiveRenderer* createInstance(Heap* heap);
    // 0x00495030, the singleton disposer's destructor past its check: the renderer destroyed through its slot 0
    // (0x004952D0) and forgotten.
    static void deleteSingleton_();

    // 0x004950E8: the implementation made (0x48F4 bytes from `heap`) and kept, then its slot +0x04 run.
    void prepare(Heap* heap, const SafeString& path);

    PrimitiveRenderer(Heap* heap, uint32_t address3ds);
    PrimitiveRenderer(const PrimitiveRenderer&) = delete;
    PrimitiveRenderer& operator=(const PrimitiveRenderer&) = delete;

    // The renderer's own disposer (+0x00, vtable 0x006F6A10, made by 0x0010CE7C after the singleton disposer): its
    // destructor (0x004952D0) gives the implementation's block back. The two are members so that they join their heaps
    // in the original's order; the renderer as a whole is never destroyed, only its disposers.
    class Disposer : public IDisposer {
    public:
        Disposer(PrimitiveRenderer* owner, uint32_t address3ds) : IDisposer(address3ds), owner_(owner) {}
        ~Disposer() override;   // 0x004952D0

    private:
        PrimitiveRenderer* owner_;
    };

    SingletonDisposer<PrimitiveRenderer> singletonDisposer;   // +0x10 (vtable 0x006F6A00)
    Disposer disposer;                                        // +0x00
    PrimitiveRendererCTR* impl = nullptr;                     // +0x20
    float modelMtx[12];                                       // +0x24: the 3x4 identity (copied by 0x001119F4)
};

}  // namespace sead

#endif
