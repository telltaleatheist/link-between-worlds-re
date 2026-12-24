// A model's instance: what the game draws of a .bch file's model (0x002C2D00 makes one; docs/bch.md, "A model's
// instances"). It shares the model's file and object (BchModel) and keeps its own material states, skeleton and bits,
// an object for each of the model's meshes, sorted for drawing, and a place in the render singleton's lists. The
// binary has no type names; these names are ours. Link's effect slots call the same functions (effect_slots.h).
#ifndef ALBW_GAME_GRAPHICS_MODEL_INSTANCE_H
#define ALBW_GAME_GRAPHICS_MODEL_INSTANCE_H

#include <cstdint>

#include "game/graphics/bch_file.h"
#include "game/graphics/draw_item.h"
#include "game/sdk/h3d_model.h"
#include "game/sead/delegate.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/ptr_array.h"
#include "game/sead/safe_string.h"

namespace sead {
class Heap;
}

namespace albw {

struct ActorProfile;
struct Object0070C8E0;

namespace display {

class BchAnimation;
class BchModel;
class BchResource;
struct BchCulling;
struct MeshDrawing;
class MeshDraw;
class H3dJointCall;
class ModelAnimator;
class ModelInstance;
union PoolSlot;
struct UniformRecord;

// What 0x002C2D00 is given (0x40 bytes on the caller's stack; Link's slots fill it with 0x002C2C9C).
struct ModelInstanceArg {
    ModelInstanceArg() = default;
    // 0x002C2C9C: an instance of `model` with states of its own, in the layer 0xC4.
    explicit ModelInstanceArg(BchModel* of) : model(of), ownStates(1), layer(0xC4) {}

    sead::SafeString resourceName;     // +0x00: the .bch resource looked up when no model is given
    sead::SafeString modelName;        // +0x08: its model; empty: the resource's name
    BchModel* model = nullptr;         // +0x10
    ModelInstance* source = nullptr;   // +0x14: an instance whose model and states are shared
    uint32_t flags = 0;                // +0x18: bit 0 states of its own; bit 30 set when they are the model's own
    uint8_t type = 0;                  // +0x1C: 0, 1 or 2 (the instance's class)
    uint8_t mode = 0;                  // +0x1D: the shadow slots' mode (the init's)
    sead::Heap* heap = nullptr;        // +0x20: the states' heap
    sead::Heap* workHeap = nullptr;    // +0x24: their work arrays' heap
    sead::Heap* slotHeap = nullptr;    // +0x28: the &4 branch's heap (0x002335E0), the current heap when null
    sead::Heap* slotHeap2 = nullptr;   // +0x2C: its second half's heap, the current heap when null
    BchSkeleton* skeleton = nullptr;   // +0x30: one given, else the instance builds its own
    BchStateSet* states = nullptr;     // +0x34: states given
    uint8_t ownStates = 0;             // +0x38: build states of its own (unless given)
    uint8_t layer = 0;                 // +0x39: passed to the instance's slot +0x10
};

// 0x0026F0F0 (0x14 bytes).
struct ColorSlot {
    uint8_t m00 = 0;       // +0x00: the color it has or goes to, its place in the list
    uint8_t m01 = 0xFF;    // +0x01: the one asked for, below 0 (signed) for none
    uint8_t m02 = 1;       // +0x02: 1 once it is at the list's first color
    uint32_t m04 = 0;      // +0x04: the steps taken
    uint32_t m08 = 0;      // +0x08: the steps it takes
    float m0C = 1.0f;      // +0x0C: one over them
    uint8_t color[4];      // +0x10: -1 by 0x0026F0F0, then set by 0x0026F124
};

// 0x0026F124 (0x28 bytes): two slots, black and grey, alpha 0xFF.
struct ColorPair {
    static constexpr uint32_t k3dsSize = 0x28;
    ColorPair();
    // 0x0026EEE0: each slot asked for another color (+0x01, below 0 for none) given it, sSteps steps to go there; with
    // `force` it goes there in one. Then a step of each slot not there yet toward its color, the asset singleton's first
    // or second list's (EnvColors), its alpha left. Whether any took one.
    int32_t step(int32_t force);
    static uint32_t sSteps;   // 0x0070BA28: 20 frames
    ColorSlot slots[2];   // +0x00, +0x14
};

// 0x003714B4 (0x14 bytes, vtable 0x006F553C): the list of what is attached to a mesh (0x004CE68C).
struct MeshLinks {
    static constexpr uint32_t k3dsSize = 0x14;
    sead::ListImpl list;   // +0x04, its count at +0x0C
    uint8_t m10 = 1;       // +0x10
};

// What 0x004CE68C attaches to a mesh: its node at +0x10 (the list at +0x1C) and whether it is attached (+0x38).
struct MeshAttachment {
    sead::TListMember<MeshAttachment> node{this};   // +0x10
    sead::IDelegate1<MeshDrawing&>* onDraw = nullptr;   // +0x20: called when the mesh's material is written, when set
    uint8_t attached = 0;                           // +0x38
};

// A mesh of an instance (0xB0 bytes, vtable 0x006C8AF4; 0x001712B4): a draw item whose key is its material's first
// word and the packed bytes, its layer (+0x87) 0xC4 once made (the instance's slot +0x10 sets it).
class MeshDraw : public DrawItem {
public:
    static constexpr uint32_t k3dsSize = 0xB0;
    MeshDraw(ModelInstance* instance, const H3dResource& file, BchRef mesh);   // 0x001712B4

    // Slot +0x08 (0x00170328): in a pass but 0, only when it is drawn in it (slot +0x10); its material, then its shape.
    bool draw(uint32_t kind, gpu::CommandCursor& cursor) override;
    // 0x00170558: where its instance stands, when the mesh drawn before was not the same one's, then the mesh: all of it, or
    // with bit 25 of the instance's flags the segments the camera sees.
    void drawShape(gpu::CommandCursor& cursor) const;
    // Slot +0x10 (0x005234B8): whether it is drawn in the pass `pass`: its instance's +0x168 has the pass's bit and it is
    // in view (+0x9C), or, in the pass 7, its instance's bits show it.
    virtual bool drawnIn(int32_t pass) const;
    // Slot +0x14 (0x0017089C, empty): what follows update.
    virtual void updated() {}
    // 0x001710CC, each frame its instance is drawn: +0x9C set to whether it is shown and in view (its byte in the render
    // holder's slot of an instance with one), its material's state's number put in its key when that changed, and the
    // state's frame (+0x1C) turned; bit 8 of the state's flags set with bit 0 when it comes into view or with `force`.
    void update(int32_t force);

    BchWordFrom materialWordFrom;        // ours: where the word at +0x80 was read
    ModelInstance* instance = nullptr;   // +0x8C
    BchRef mesh;                         // +0x90: the mesh's record (0x38 bytes)
    const H3dResource* meshFile = nullptr;   // ours: the file it is in
    BchRef material;                     // +0x94: the material's entry (0x2C bytes) in the mesh's model
    const H3dResource* materialFile = nullptr;   // ours: the file it is in
    UniformRecord* uniformRecord = nullptr;   // +0x98
    uint8_t m9C = 0;                     // +0x9C: shown and in view (update)
    uint8_t m9D = 0;                     // +0x9D: drawn whatever the pass 0 says (0x004D033C)
    int32_t index = 0;                   // +0xA0: the mesh's place in its model's list
    uint16_t mA4 = 0;                    // +0xA4: the parameters' command list's word (4 * +0x07) + 0x10, low half
    uint16_t mA6 = 0;                    // +0xA6: and the word at + 0x18
    MeshLinks* links = nullptr;          // +0xA8
};

// A mesh of an instance of type 0 (0xB8 bytes): two for each of the model's meshes, each naming the other (+0xAC), of
// two kinds with their own vtables (MeshDraw0First, MeshDraw0Second).
class MeshDraw0 : public MeshDraw {
public:
    static constexpr uint32_t k3dsSize = 0xB8;
    MeshDraw0* other = nullptr;        // +0xAC
    uint8_t mB0 = 0;                   // +0xB0: depth writes off
    uint8_t mB1 = 0;                   // +0xB1: the alpha test on

protected:
    MeshDraw0(ModelInstance* instance, const H3dResource& file, BchRef mesh) : MeshDraw(instance, file, mesh) {}
};

// vtable 0x006E18C0. Its constructor (0x00330D98) marks whether the material's commands turn depth writes off.
class MeshDraw0First : public MeshDraw0 {
public:
    MeshDraw0First(ModelInstance* instance, const H3dResource& file, BchRef mesh);
    bool draw(uint32_t kind, gpu::CommandCursor& cursor) override;   // 0x00330B40
    bool drawnIn(int32_t pass) const override;   // 0x00550954: not with depth writes off, nor when the instance is faded out
    void updated() override;                     // 0x00330D80: the second's +0x9C the same
};

// vtable 0x006E18A0. Its constructor, inlined in 0x002C3B70, names the first (+0xAC) and takes the model's own depth
// and alpha flags.
class MeshDraw0Second : public MeshDraw0 {
public:
    MeshDraw0Second(ModelInstance* instance, const H3dResource& file, BchRef mesh, MeshDraw0First* first);
    bool draw(uint32_t kind, gpu::CommandCursor& cursor) override;   // 0x003308E0
    bool drawnIn(int32_t pass) const override;   // 0x005507F0: with depth writes off or the instance partly faded
};

// 0x003FA4B8: a buffer of floats over `count` of them at `p`, each set to 0.0.
struct FloatBuffer {
    void init(float* p, uint32_t n);
    float* data = nullptr;   // +0x00
    uint32_t count = 0;      // +0x04
};

// What the instance keeps of the world object's +0x3DBDC and +0x3DBE0 (8 bytes).
struct WorldPair {
    static constexpr uint32_t k3dsSize = 8;
    const ActorProfile* object = nullptr;   // +0x00
    uint32_t m04 = 0;                      // +0x04
};

// The instance of type 1 (0x178 bytes, vtable 0x006EBEF0; 0x004D08D4), the other types' base: a disposer that joins
// the current heap.
class ModelInstance : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x178;
    explicit ModelInstance(uint32_t address3ds);   // 0x004D08D4
    // Slot +0x00 (0x004D0A60): its pool slot given up, its shadow slot given back, out of the render singleton's and
    // its model's lists, out of the four draw lists, and every mesh out of any list it is in.
    ~ModelInstance() override;

    // Slot +0x10 (0x004CF230): the layer kept at +0x16A, and in each mesh (+0x87, and bits 19 to 26 of its key).
    virtual void setLayer(uint8_t layer);
    // Slot +0x14 (0x004CE738): a mesh object for the mesh record at `mesh` of `file`, from the current heap; null with
    // no room.
    virtual MeshDraw* makeMesh(const H3dResource& file, BchRef mesh);
    // Slot +0x18 (0x004CF514): how solid it is (+0x154, 1.0 all of it), whatever `layerAdd`.
    virtual void setFade(int32_t layerAdd, float f);
    // Slot +0x1C (0x004CE0BC): the instance set up over the model, its states and skeleton (docs/bch.md).
    virtual void init(BchModel* model, BchStateSet* states, BchSkeleton* skeleton, const ModelInstanceArg& arg);

    // 0x004CEF4C, once a frame (`frame` its number) before anything is drawn: which passes draw it (+0x168), none when it
    // is hidden, its actor is not there or it is faded out, or its shadow slot is out of the view. The passes of the frame
    // before are kept at +0x169, 0 when it missed one. With bit 29 of +0x164 its actor's room fades it first (0x004ECF14).
    // Whether it is shown at all.
    int32_t choosePasses(uint32_t frame);
    // 0x004CEAF0, whenever it moved or its pose changed: +0xB0 made from its matrix (+0x80) and scale when bit 30 of +0x164
    // asks, +0x104 from that, turned with the camera's lean by +0x134 and +0x138 when +0x134 is above 0, and each joint of
    // its skeleton placed from there (h3dPlaceJoints; docs/poses.md), its first one always unless bit 24 says not to. Bit
    // 27 is set after.
    void placeJoints();
    // 0x004CFF28: where the middle of the sphere round it is, its joints placed first unless they are, and how big the sphere is by its
    // largest scale.
    void sphere(float middle[3], float& radius);
    // 0x004D033C, for an instance some pass draws: its states' number asked for when it has none (bit 23), its meshes
    // brought up to date (MeshDraw::update) and those the pass 0 draws put in the render singleton's list, and its colors
    // moved a step and written in its states. `update` 0 leaves its pose as it is (placeJoints). The camera's
    // `view` and its `inverse` are for the parts that face the camera (0x003FA428, not ported).
    void prepareDraw(const float view[12], const float inverse[12], int32_t update);
    // 0x004CFA28: with a slot in the render holder, each of its meshes' node boxes made from the model's, moved by
    // `matrix` (a skinned instance's by the tree's bone's), then each mesh culled through `view` (0x005688C0).
    void cull(BchCulling& culling, const float matrix[12], const H3dCullView& view);
    // 0x004CF600: 1 when the sphere round it (+0x140, moved by `matrix`, its radius by the largest scale) is not wholly
    // outside one of `view`'s planes, else 0; its slot's number when that is below 0.
    int32_t inView(const float matrix[12], const H3dCullView& view) const;
    // 0x00582014: faded by the room `room` of the object at 0x0070C8E0's stage: +0x158 times the room's, with its layer
    // when that is below 1.0.
    void fadeByRoom(const Object0070C8E0& map, int32_t room);

    // 0x004CE68C: `a` attached to mesh `mesh` (its links' list), leaving any list it was in.
    void attach(uint32_t mesh, MeshAttachment* a);
    // 0x004CF478: shown or not (+0x30), with the render singleton's lock held: its slot in the singleton's pool taken
    // when shown, and marked to go (+4) when hidden with all of +0x164's bits 1 to 5 set.
    void setShown(int32_t shown);
    // 0x004D0194 and 0x004D0268: each of its two colors asked for, by its place in the list of that one: held to 0 to 25, and 0 to 4.
    void askFirstColor(int32_t which);
    void askSecondColor(int32_t which);
    // 0x00584E64 and 0x00584E70: which it has of each.
    int32_t firstColor() const;
    int32_t secondColor() const;
    // 0x004CEA18: the mesh `mesh` drawn or not, by its bit of +0x28; one that comes back has its material written anew. FIX (A): of a
    // mesh there is none, none is read through null.
    void showMesh(bool shown, int32_t mesh);
    // The body of 0x0028C788 and of 0x002D4210: every material drawn with a color laid over it (0x400 of its flags) or not, and
    // so said in +0x164. `at` is where the caller's copy reads the materials' count, for a fault.
    void setLit(bool on, uint32_t at);
    // The four draw lists of the render singleton its meshes go in or out of (docs/bch.md, "Taking an instance
    // down"): each with `on` nonzero puts them in, else takes them out. With `index` at or above 0, the mesh of that
    // number alone (in each of the instance's two lists). Otherwise all of them, unless the bit of +0x164 that says
    // they are out already says so (0x004CE4C8 reads bit 1 but writes bit 3).
    void drawList1(int32_t on, int32_t index);   // 0x004CE4C8: slot 1, the singleton's second list
    void drawList2(int32_t on, int32_t index);   // 0x004CF864: slot 3, its third; bit 3
    void drawList3(int32_t on);                  // 0x004CF294: slot 4, its fourth; bit 4
    void drawList4(int32_t on);                  // 0x004CF118: slot 5, its fifth; bit 5
    // 0x004CE008 (holder_2c3034.cpp): bit 2 of +0x164 cleared (set, with `on` not 1), and, unless `on` is 0, all its meshes put in
    // the array of the pictures drawn beforehand (RenderSingleton::addToPictures).
    void putInPictures(int32_t on);
    // 0x0070BB68: the shadow slots' mode for every instance, the argument's when below 0 (-1 at the start).
    static int32_t sShadowMode;
    // 0x004CE804: the material states numbered `number` (kept at +0x15C; nothing done when it is already, unless
    // `force`). With the model's own states (+0x160 bit 30), the model's set of that number (+0x08), else one with
    // none, else the other of the two by +0x100, is given it, its states' +0x20 set to the number plus each material's
    // parameters' +0x54 (0 with `zero`), and made the model's current set and the instance's states. Otherwise the
    // instance's states are given the same +0x20 and bit 8 of their flags.
    void setStateNumber(uint32_t number, int32_t zero, int32_t force);
    // 0x004CF51C, when the area's lights change: its states given the number its actor has of the lights, or the one of the
    // entry shown when no actor is known by its world pair's number. Nothing with no pair or no actors.
    void takeLights();
    // 0x004D0134: each of its meshes' (+0x5C) +0x89 set to `v`, and bits 28 and 29 of their keys to its two low bits.
    void setMeshes07(uint8_t v);
    // 0x004D0804: after its model's file came back from VRAM: its states given their textures again (bit 8 of their flags
    // set), its slot in the render holder given up and claimed again in `heap` when it has one, and bit 14 of +0x164 set.
    void takeTextures(sead::Heap* heap);
    // 0x00564A78: the number of its model's joint named `name`, 0xFFFF for none.
    uint32_t joint(const sead::SafeString& name) const;
    // 0x00584C14: the place among its meshes of the one its model's file names `name` (the names of a visibility animation's
    // targets), -1 for none.
    int32_t meshNamed(const sead::SafeString& name) const;
    // 0x003B59C8, given what holds an instance (+0x04) and its animator (+0x28): what plays is to stop with the next step, and every
    // joint is put back as the model's file has it.
    static void rest(ModelInstance* instance, ModelAnimator* animator);
    // 0x00584CA8: the place of word `word` past +0x24 of material `material`'s state.
    uint32_t* stateWord(int32_t material, int32_t word);

    sead::TListMember<ModelInstance> singletonNode{this};   // +0x10: in the render singleton's list (+0x50)
    BchStateSet* states = nullptr;       // +0x20
    BchSkeleton* skeleton = nullptr;     // +0x24
    // +0x28: the model's bits copied (its meshes' visibility, by its record); their byte +0x30 is also whether the
    // instance is shown (1 from the constructor and the copy; setShown).
    BchBits bits;
    FloatBuffer weights;                 // +0x34: three floats a bone, for a skinned model
    sead::TListMember<ModelInstance> modelNode{this};   // +0x3C: in the model's list (+0xC4)
    PoolSlot* poolSlot = nullptr;        // +0x4C: its slot in the render singleton's pool
    BchModel* model = nullptr;           // +0x50
    WorldPair* world = nullptr;          // +0x54
    uint32_t m58 = 0;                    // +0x58: the last frame it was asked about (choosePasses)
    sead::PtrArrayImpl meshes = {0, 0, nullptr};   // +0x5C
    sead::PtrArrayImpl meshes68 = {0, 0, nullptr};   // +0x68: a second list of the instance's meshes
    float scale[3];                      // +0x74: 0x007A9254, sead's Vector3f's ones
    float matrix80[12];                  // +0x80: the 3x4 identity
    float matrixB0[12];                  // +0xB0: the 3x4 identity
    float rotation[9];                   // +0xE0: the 3x3 identity (0x007A95DC)
    float matrix104[12];                 // +0x104: the 3x4 identity
    uint32_t m134 = 0;                   // +0x134: 0.0, then the world object's +0x2C
    uint32_t m138 = 0x3F000000;          // +0x138: 0.5, then its +0x30
    int32_t shadowSlot = -1;             // +0x13C: the shadow slot claimed, -1 for none
    float shadowCenter[4] = {};          // +0x140: zero (0x007A9260 and 0.0), then the model's center and radius
    ColorPair* colors = nullptr;         // +0x150
    float m154 = 1.0f;                   // +0x154: how solid it is (setFade)
    float m158 = 1.0f;                   // +0x158: its own part of that (fadeByRoom)
    int32_t m15C = -1;                   // +0x15C
    uint32_t argFlags = 0;               // +0x160: the argument's +0x18
    uint32_t flags = 0x4000003F;         // +0x164
    uint8_t m168 = 0xFF;                 // +0x168: a bit for each pass that draws it (choosePasses)
    uint8_t m169 = 0xFF;                 // +0x169: the frame before's
    uint8_t layer = 0xC4;                // +0x16A
    uint8_t skinned = 0;                 // +0x16B: bit 1 of the model's record's first byte
    H3dJointCall* m16C = nullptr;        // +0x16C: what changes joints of its own as they are placed, or nothing
    uint32_t m170 = 0, m174 = 0;         // +0x170
};

// The instance of type 0 (0x190 bytes, vtable 0x006DBB44; 0x002C4098): two lists of meshes more.
class ModelInstance0 : public ModelInstance {
public:
    static constexpr uint32_t k3dsSize = 0x190;
    explicit ModelInstance0(uint32_t address3ds) : ModelInstance(address3ds) {}   // 0x002C4098
    // Slot +0x10 (0x002C3DA4): the layer kept at +0x16A, given to each first mesh and, one more, to each second; and
    // to both, at +0x88 and bit 27 of the key, whether +0x154 is below 1.0 (its bits compared as a signed number).
    void setLayer(uint8_t layer) override;
    // Slot +0x14 (0x002C3D9C): no mesh, so type 1's init makes none.
    MeshDraw* makeMesh(const H3dResource& file, BchRef mesh) override;
    // Slot +0x1C (0x002C3B70): type 1's init (0x004CE0BC; no meshes, slot +0x14), then two meshes for each of the model's (MeshDraw0), the
    // firsts at +0x178 and the seconds at +0x184; the instance's meshes (+0x5C) made the firsts and its second list
    // (+0x68) the seconds, and the flags' bit 29 set.
    void init(BchModel* model, BchStateSet* states, BchSkeleton* skeleton, const ModelInstanceArg& arg) override;
    // Slot +0x18 (0x002C3EB4): +0x154 set to `f` held to 0.0 to 1.0. When that starts or ends a fade (below 1.0, its bits
    // compared), each mesh's layer: the instance's `layerAdd` later while it lasts, the seconds' one more.
    void setFade(int32_t layerAdd, float f) override;

    sead::PtrArrayImpl firsts = {0, 0, nullptr};    // +0x178
    sead::PtrArrayImpl seconds = {0, 0, nullptr};   // +0x184
};

// 0x00504CC0: the resource root's resource named `name` (every slot), when it is a .bch resource.
BchResource* findBchResource(const sead::SafeString& name);
// 0x00533400: the resource's model named `name`, or null.
BchModel* findModel(const BchResource& resource, const sead::SafeString& name);
// 0x005330BC: the place of that model in the resource, -1 for none.
int32_t findModelNumber(const BchResource& resource, const sead::SafeString& name);
// 0x00533304: the resource's animation of the kind `kind` (its record's +0x05: 0 bones, 1 materials, 2 shapes) named `name`, or
// null. FIX (A): no resource is read through null.
BchAnimation* findAnimation(const BchResource* resource, const sead::SafeString& name, uint32_t kind);
// 0x002C2D00: an instance made as `arg` asks (the states and skeleton built when not given), set up, given its layer
// and put in the render singleton's list and its model's.
ModelInstance* createModelInstance(ModelInstanceArg& arg);

}  // namespace display
}  // namespace albw

#endif
