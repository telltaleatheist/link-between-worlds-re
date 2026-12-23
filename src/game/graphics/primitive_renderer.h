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
#include "game/graphics/render_cameras.h"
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

// A picture as the renderer's callers give it: of any class (its class's id 0x00727714).
class PrimitiveTextureBase {
public:
    virtual ~PrimitiveTextureBase() = default;
};

// What a textured shape reads of its picture, by the slot (vtable 0x006F4FBC, 0x0048AC50; its class's id 0x007275A4).
class PrimitiveTexture : public PrimitiveTextureBase {
public:
    virtual uint16_t width() const = 0;     // +0x10
    virtual uint16_t height() const = 0;    // +0x14
    virtual uint32_t address() const = 0;   // +0x18: physical
    virtual uint8_t format() const = 0;     // +0x1C
    virtual uint8_t lastLevel() const = 0;  // +0x20
};

// A picture given by where its pixels are (vtable 0x006F5134, 0x14 bytes; 0x0048C55C: 1 by 1, no address).
class PrimitiveTextureDirect : public PrimitiveTexture {
public:
    uint16_t width() const override { return uint16_t(w); }       // 0x0057DDD0
    uint16_t height() const override { return uint16_t(h); }      // 0x0057DDD8
    uint32_t address() const override { return physical; }        // 0x0057DCC4
    uint8_t format() const override { return m10; }               // 0x0057DCB4
    uint8_t lastLevel() const override { return m11; }            // 0x0057DCBC

    uint32_t w = 1, h = 1;    // +0x04
    uint32_t physical = 0;    // +0x0C
    uint8_t m10 = 0;          // +0x10
    uint8_t m11 = 0;          // +0x11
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

    // Slot +0x08 (0x00496CBC): the camera's view matrix kept.
    virtual void setCamera(const albw::display::Camera& camera);
    // Slot +0x0C (0x00496F2C): the projection's finished matrix kept.
    virtual void setProjection(albw::display::OrthoProjection& projection);
    // Slot +0x10 (0x00497DBC), before the shapes: from the frame's cursor on, every vertex attribute turned off.
    virtual void begin();
    // Slot +0x14 (0x00601354), after them: the frame's cursor moved past what they wrote.
    virtual void end();
    // Slot +0x18 (0x00496A28): the quad drawn with the model matrix `model`, its two colors the shader's.
    virtual void drawQuad(const float model[12], const float color0[4], const float color1[4]);
    // Slot +0x1C (0x00496ABC): the quad with a picture on it, from `from` on and `size` of it (1 all). A picture of
    // another class counts as none.
    virtual void drawTexturedQuad(const float model[12], const PrimitiveTextureBase& picture, const float color0[4],
                                  const float color1[4], const float from[2], const float size[2]);
    // Slot +0x34 (0x00496F50): the finer ball.
    virtual void drawBall(const float model[12], const float color0[4], const float color1[4]);

    // What a shape is drawn with (+0x324).
    enum Kind : uint8_t { kPlain, kTextured, kLines, kNone };
    // 0x004979CC: the commands that change what is drawn from the last kind to `kind`: the shader's list and matrices
    // when it changes between shapes and lines, the texture unit and combiner when the picture does.
    void setKind(uint32_t kind, const PrimitiveTexture* texture);
    // 0x004968B4: `mesh`'s attributes given, when the last draw's were another's, and its indices `index` drawn.
    void drawMesh(PrimitiveMesh& mesh, const IndexStream& index);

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
    // Set from the first draw on; the constructor leaves them as memory had them.
    const PrimitiveTexture* texture = nullptr;   // +0x328
    PrimitiveMesh* lastMesh = nullptr;     // +0x4878: whose attributes the GPU has
    uint32_t commands = 0;                 // +0x487C: where the next command goes, a 3DS address
    uint32_t start = 0;                    // +0x4880: where `begin` found the cursor
    float view[12] = {};                   // +0x4884
    float projection[16] = {};             // +0x48B4

    void setProjection(const float finished[16]);

private:
    // Up to `words` commands at +0x487C; `wrote` moves it past them.
    uint32_t* space(uint32_t words, uint32_t pc) const;
    void wrote(uint32_t words) { commands += 4 * words; }
    void forgetMesh(uint32_t pc);
    // The model matrix and the two colors given to the shapes' shader.
    void writeShape(const float model[12], const float color0[4], const float color1[4], uint32_t pc);
    void writeShader(const Pass& pass, const nn::gr::BindSymbol* symbols, uint32_t pc);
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

    // A quad to draw (0x38 bytes): its middle, its size, its two colors, and whether it lies on its side.
    struct Quad {
        float position[3] = {0.0f, 0.0f, 0.0f};   // +0x00 (sead's Vector3f::zero, 0x007A9260)
        float size[2];                            // +0x0C
        float color0[4];                          // +0x14
        float color1[4];                          // +0x24
        uint8_t turned = 0;                       // +0x34
        // 0x004950C4: both colors, and not turned.
        Quad& setColor(const float c0[4], const float c1[4]);
    };
    // A quad of one color over all of `viewport`.
    static Quad quadOver(const albw::display::Viewport& viewport, const float color[4]);

    // The renderer's calls into its implementation. FIX (A): with no renderer or implementation the original reads
    // through null.
    static void setProjection(PrimitiveRenderer* r, albw::display::OrthoProjection& projection);   // 0x00494F50
    static void setProjection(PrimitiveRenderer* r, const float finished[16]);   // the same with another kind's finished matrix
    static void setCamera(PrimitiveRenderer* r, const albw::display::Camera& camera);              // 0x004952C0
    static void begin(PrimitiveRenderer* r);                                                       // 0x00495090
    static void end(PrimitiveRenderer* r);                                                         // 0x00495080
    void setModel(const float m[12]);   // 0x00495028

    // Where a quad is, with its size (inlined in 0x00495130 and 0x004951F0).
    void placeOf(const Quad& quad, float model[12]) const;
    void drawQuad(const Quad& quad);    // 0x00495130
    // The part of a picture a quad shows, 1 all of it.
    struct PictureRect {
        float from[2];   // +0x00
        float size[2];   // +0x08
    };
    void drawTexturedQuad(const PrimitiveTextureBase& picture, const Quad& quad, const PictureRect& rect);   // 0x004951F0
    void drawBall(const float color0[4], const float color1[4]);   // 0x00494FFC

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
