// A model's instance: what the game draws of a .bch file's model (0x002C2D00 makes one; docs/bch.md, "A model's
// instances"). It shares the model's file and object (BchModel) and keeps its own material states, skeleton and bits,
// an object for each of the model's meshes, sorted for drawing, and a place in the render singleton's lists. The
// binary has no type names; these names are ours. Link's effect slots call the same functions (effect_slots.h).
#ifndef ALBW_GAME_GRAPHICS_MODEL_INSTANCE_H
#define ALBW_GAME_GRAPHICS_MODEL_INSTANCE_H

#include <cstdint>

#include "game/graphics/bch_file.h"
#include "game/sdk/h3d_model.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/ptr_array.h"
#include "game/sead/safe_string.h"

namespace sead {
class Heap;
}

namespace albw {

struct Object3DBDC;

namespace display {

class BchModel;
class BchResource;
class MeshDraw;
class ModelInstance;
union PoolSlot;
struct UniformRecord;

// What 0x002C2D00 is given (0x40 bytes on the caller's stack; Link's slots fill it with 0x002C2C9C).
struct ModelInstanceArg {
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
    uint8_t m00 = 0;       // +0x00
    uint8_t m01 = 0xFF;    // +0x01
    uint8_t m02 = 1;       // +0x02
    uint32_t m04 = 0;      // +0x04
    uint32_t m08 = 0;      // +0x08
    float m0C = 1.0f;      // +0x0C
    uint8_t color[4];      // +0x10: -1 by 0x0026F0F0, then set by 0x0026F124
};

// 0x0026F124 (0x28 bytes): two slots, black and grey, alpha 0xFF.
struct ColorPair {
    static constexpr uint32_t k3dsSize = 0x28;
    ColorPair();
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
    uint8_t attached = 0;                           // +0x38
};

// 0x00273AA4 (0x10 bytes): sead's list member, its four words 0; the mesh's constructor then names itself (+0x08).
// The seven are the mesh's places in the render singleton's lists (+0x288C on): slot 1 in its second, 3 in its third,
// 4 in its fourth, 5 in its fifth (docs/bch.md, "Taking an instance down").
struct MeshDrawSlot : sead::TListMember<MeshDraw> {
    MeshDrawSlot() : sead::TListMember<MeshDraw>(nullptr) {}
};

// A mesh of an instance (0xB0 bytes, vtable 0x006C8AF4 over its base's 0x006D78B4; 0x001712B4). Its sort key is the
// 64-bit number +0x7C:+0x78: the packed bytes above the material's first word.
class MeshDraw {
public:
    static constexpr uint32_t k3dsSize = 0xB0;
    MeshDraw(ModelInstance* instance, const H3dResource& file, BchRef mesh);   // 0x001712B4
    // Virtual, as on the 3DS (its kinds have their own vtables): a kind is told apart by its class, and the vtable
    // pointer leads the object, so a MeshDraw* is its block's address.
    virtual ~MeshDraw() = default;
    // 0x00429EB4: the keys compared as unsigned 64-bit numbers: 1 above, 0 the same, -1 below.
    static int32_t compare(const void* a, const void* b);
    // +0x7C from the bytes +0x84 to +0x89 (inlined twice in 0x001712B4 and in 0x004CF230).
    uint32_t packed() const;

    MeshDrawSlot slots[7];               // +0x04
    uint32_t keyLow = 0;                 // +0x78: +0x80
    uint32_t keyHigh = 0;                // +0x7C: packed()
    uint32_t materialWord = 0;           // +0x80: the material's parameters' first word
    BchWordFrom materialWordFrom;        // ours: where that word was read
    uint8_t state20 = 0;                 // +0x84: the material's state's +0x20, its low byte (5 bits packed)
    uint8_t uniform = 0;                 // +0x85: the material's uniform record's number
    uint8_t mesh06 = 0;                  // +0x86: the mesh's +0x06, its low byte
    uint8_t layer = 0xFF;                // +0x87: 0xC4 once made; the instance's slot +0x10 sets it
    uint8_t m88 = 0;                     // +0x88
    uint8_t mesh07 = 0;                  // +0x89: the mesh's +0x07, its two low bits
    ModelInstance* instance = nullptr;   // +0x8C
    BchRef mesh;                         // +0x90: the mesh's record (0x38 bytes)
    const H3dResource* meshFile = nullptr;   // ours: the file it is in
    BchRef material;                     // +0x94: the material's entry (0x2C bytes) in the mesh's model
    const H3dResource* materialFile = nullptr;   // ours: the file it is in
    UniformRecord* uniformRecord = nullptr;   // +0x98
    uint8_t m9C = 0;                     // +0x9C
    uint8_t m9D = 0;                     // +0x9D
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
};

// vtable 0x006E18A0. Its constructor, inlined in 0x002C3B70, names the first (+0xAC) and takes the model's own depth
// and alpha flags.
class MeshDraw0Second : public MeshDraw0 {
public:
    MeshDraw0Second(ModelInstance* instance, const H3dResource& file, BchRef mesh, MeshDraw0First* first);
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
    const Object3DBDC* object = nullptr;   // +0x00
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
    // Slot +0x1C (0x004CE0BC): the instance set up over the model, its states and skeleton (docs/bch.md).
    virtual void init(BchModel* model, BchStateSet* states, BchSkeleton* skeleton, const ModelInstanceArg& arg);

    // 0x004CE68C: `a` attached to mesh `mesh` (its links' list), leaving any list it was in.
    void attach(uint32_t mesh, MeshAttachment* a);
    // 0x004CF478: shown or not (+0x30), with the render singleton's lock held: its slot in the singleton's pool taken
    // when shown, and marked to go (+4) when hidden with all of +0x164's bits 1 to 5 set.
    void setShown(int32_t shown);
    // The four draw lists of the render singleton its meshes go in or out of (docs/bch.md, "Taking an instance
    // down"): each with `on` nonzero puts them in, else takes them out. With `index` at or above 0, the mesh of that
    // number alone (in each of the instance's two lists). Otherwise all of them, unless the bit of +0x164 that says
    // they are out already says so (0x004CE4C8 reads bit 1 but writes bit 3).
    void drawList1(int32_t on, int32_t index);   // 0x004CE4C8: slot 1, the singleton's second list
    void drawList2(int32_t on, int32_t index);   // 0x004CF864: slot 3, its third; bit 3
    void drawList3(int32_t on);                  // 0x004CF294: slot 4, its fourth; bit 4
    void drawList4(int32_t on);                  // 0x004CF118: slot 5, its fifth; bit 5
    // 0x0070BB68: the shadow slots' mode for every instance, the argument's when below 0 (-1 at the start).
    static int32_t sShadowMode;
    // 0x004CE804: the material states numbered `number` (kept at +0x15C; nothing done when it is already, unless
    // `force`). With the model's own states (+0x160 bit 30), the model's set of that number (+0x08), else one with
    // none, else the other of the two by +0x100, is given it, its states' +0x20 set to the number plus each material's
    // parameters' +0x54 (0 with `zero`), and made the model's current set and the instance's states. Otherwise the
    // instance's states are given the same +0x20 and bit 8 of their flags.
    void setStateNumber(uint32_t number, int32_t zero, int32_t force);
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
    float m154 = 1.0f;                   // +0x154
    float m158 = 1.0f;                   // +0x158
    int32_t m15C = -1;                   // +0x15C
    uint32_t argFlags = 0;               // +0x160: the argument's +0x18
    uint32_t flags = 0x4000003F;         // +0x164
    uint8_t m168 = 0xFF;                 // +0x168
    uint8_t m169 = 0xFF;                 // +0x169
    uint8_t layer = 0xC4;                // +0x16A
    uint8_t skinned = 0;                 // +0x16B: bit 1 of the model's record's first byte
    uint32_t m16C = 0, m170 = 0, m174 = 0;   // +0x16C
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

    sead::PtrArrayImpl firsts = {0, 0, nullptr};    // +0x178
    sead::PtrArrayImpl seconds = {0, 0, nullptr};   // +0x184
};

// 0x00504CC0: the resource root's resource named `name` (every slot), when it is a .bch resource.
BchResource* findBchResource(const sead::SafeString& name);
// 0x00533400: the resource's model named `name`, or null.
BchModel* findModel(const BchResource& resource, const sead::SafeString& name);
// 0x002C2D00: an instance made as `arg` asks (the states and skeleton built when not given), set up, given its layer
// and put in the render singleton's list and its model's.
ModelInstance* createModelInstance(ModelInstanceArg& arg);

}  // namespace display
}  // namespace albw

#endif
