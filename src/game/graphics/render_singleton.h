// The render task's third singleton (0x0012F77C, at 0x0070B960, 0x2C34 bytes), which the task's prepare makes after the
// second (docs/render-task.md, "The render singleton"): three pools, six lists, the "Culling" thread, two projections,
// three stereo camera sets and three camera sets, three GPU memory objects, and four command lists (two uploaded to
// VRAM, two copied to the current heap). The binary has no type names: these names are ours.
#ifndef ALBW_GAME_GRAPHICS_RENDER_SINGLETON_H
#define ALBW_GAME_GRAPHICS_RENDER_SINGLETON_H

#include <cstdint>
#include <new>
#include <utility>

#include "game/graphics/gpu_memory.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/render_cameras.h"
#include "game/sead/critical_section.h"
#include "game/sead/delegate.h"
#include "game/sead/list.h"
#include "game/sead/ptr_array.h"
#include "game/sead/singleton.h"
#include "game/sead/thread.h"

namespace sead {
class Heap;
}

namespace albw {
namespace display {

// A member made later than the members around it, where the original's constructor makes it (its place in its heap's
// list of disposers depends on the order). Never destroyed: the objects holding these are never destroyed here.
template <class T>
class MadeLater {
public:
    template <class... Args>
    void make(Args&&... args) {
        new (static_cast<void*>(bytes_)) T(std::forward<Args>(args)...);
    }
    T& operator*() { return *reinterpret_cast<T*>(bytes_); }
    const T& operator*() const { return *reinterpret_cast<const T*>(bytes_); }
    T* operator->() { return reinterpret_cast<T*>(bytes_); }
    const T* operator->() const { return reinterpret_cast<const T*>(bytes_); }

private:
    alignas(T) unsigned char bytes_[sizeof(T)];
};

// The "Culling" thread (0x0025EDD0, vtable 0x006D6C08, 0x90 bytes): priority 0x10, a stack of 0x1000 bytes, a queue
// of 0x20 messages it takes without waiting, on processor 1.
class CullingThread : public sead::Thread {
public:
    static constexpr uint32_t k3dsSize = 0x90;
    explicit CullingThread(uint32_t address3ds);
    // Slot +0x3C (0x0025ED4C): with +0x8C set, the second singleton's culling (Holder2330F8::cullHandedOver); then
    // a sleep of a millisecond of the system tick.
    void calc(sead::MessageQueue::Element message) override;
    uint8_t m8C = 0;   // +0x8C
};

// The millisecond the Culling thread sleeps, in ticks, kept the first time its calc runs (a function's static: its
// guard word 0x0070B934, the value 0x0070B938).
extern uint32_t gCullingWaitGuard;   // 0x0070B934
extern int64_t gCullingWait;         // 0x0070B938

// 0x002FEA9C (vtable 0x006DE848, 0x48 bytes, a disposer at +0 in the current heap): a command list recorded once and played
// back as often as it is wanted (docs/startup-world.md, "The lists recorded once"). It has two blocks: one is recorded while
// the GPU may still be reading the other.
struct GpuMemoryObject {
    static constexpr uint32_t k3dsSize = 0x48;
    explicit GpuMemoryObject(uint32_t address3ds);
    // 0x002FE7B4: under the display state's lock, two blocks made and built with `size` and `records`, their memory's
    // addresses kept in `self` (which may be null: the constructor's caller builds what it was given), and the
    // block that was current made current again.
    static void build(GpuMemoryObject* self, uint32_t size, uint32_t records);
    // 0x002FE9A8: nothing recorded: playing it back draws nothing.
    void forget();
    // 0x002FE9CC: under the display state's lock, held until the recording ends, its next block emptied and made current; the
    // answer is where to write.
    gpu::CommandCursor& record();
    // 0x002FE86C: what the cursor was moved over closed into a record, the block that was current made current again, the
    // lock given back, and the next recording turned to the other block.
    void end();
    // 0x002FEA3C: the same with the commands already closed; `bytes` as endCallingList takes it, or 0.
    void end(uint32_t bytes);
    // 0x002FE918: the last recording drawn: by a record of its own when it is in pieces, else by a jump to it (none at 16
    // bytes or fewer).
    void play();

    sead::IDisposer disposer;    // +0x00
    gpu::CommandCursor cursor;   // +0x10
    uint32_t previous = 0;       // +0x24: the block that was current
    uint32_t blocks[2] = {};     // +0x28
    uint32_t ends[2] = {};       // +0x30: where each block's recording ended
    uint32_t starts[2] = {};     // +0x38: each block's memory
    uint32_t firstBytes = 0;     // +0x40: the last recording's first piece, 0 when it is in one
    // +0x44: the block recorded next; built; being recorded; something recorded.
    uint8_t next = 0, built = 0, recording = 0, recorded = 0;

private:
    void finish();   // the end the two share
};

class DrawItem;
struct EyeView;
struct LightBuffers;
class MeshDraw;
class ModelInstance;

// An 8-byte slot of the first pool: a free one holds the next free one; a taken one the instance it was taken for and
// a byte that marks it to go (0x004CF478).
union PoolSlot {
    PoolSlot* next;
    uint32_t words[2];
    struct {
        ModelInstance* instance;   // +0x00
        uint8_t leaving;           // +0x04
    } taken;
};

// The first pool (+0x5C, 0x1014 bytes): sead's fixed array of objects, 0x200 slots of 8 bytes (+0x14) and their
// pointers (+0x1014), the free slots linked in order.
struct SlotPool {
    sead::PtrArrayImpl array;   // +0x00
    PoolSlot* freeHead;         // +0x0C
    PoolSlot* work;             // +0x10
    PoolSlot slots[0x200];      // +0x14
    void* pointers[0x200];      // +0x1014
};

// The other two (+0x1870, +0x207C, 0x80C bytes each): sead's fixed array of 0x200 pointers.
struct PointerPool {
    sead::PtrArrayImpl array;   // +0x00
    void* pointers[0x200];      // +0x0C
};

// A command list copied to the current heap: the block and its words.
struct HeapCommands {
    uint32_t* block = nullptr;
    uint32_t words = 0;
};

class RenderSingleton {
public:
    static constexpr uint32_t k3dsSize = 0x2C34;

    static RenderSingleton* sInstance;                                       // 0x0070B960
    static sead::SingletonDisposer<RenderSingleton>* sSingletonDisposer_;   // 0x0070B964
    // 0x0012F77C: made once in `heap` (the current heap when null).
    static RenderSingleton* createInstance(sead::Heap* heap);
    // What the singleton disposer's destructor does past its check (0x001304A0). Not ported, stops the program.
    static void deleteSingleton_();
    // 0x00133410 (slot +0x00): the Culling thread told to quit and waited for (its slot +0x20), then the two locks
    // and the projections taken down. Never called; preserved.
    static void destroy(RenderSingleton* self);

    // 0x0051E6D0: whether a ball `radius` wide at `place` can be seen by either eye, by the planes of the first of the two views
    // alone. A place with a number that isn't one can. FIX (A): with no singleton it is read through null.
    static bool ballInView(const RenderSingleton* self, const float place[3], float radius);

    // 0x00132A20
    RenderSingleton(sead::Heap* disposerHeap, uint32_t address3ds);

    // 0x0012FDB4, the method of the delegate at +0x30: the singleton at 0x0070BB18's 0x0016BC34 (not ported), when
    // there is one.
    void onDelegate();

    // 0x00132384, from the render task's enter (0x0014B768): +0x2C1E cleared; the surface instance made once (the
    // first model of "Actor/ZSurface.bch" from the "World" archive), hidden; the six camera sets reset (0x0026EC7C);
    // the two stencil instances made once from the first model file of actor 0x167, hidden, given 0.0 at +0x134 and
    // the layers 0xF1 and 0xF2 (docs/render-task.md, "The render singleton's start").
    void start();

    // 0x001312BC, from the render task's calc: the cameras (below), then the lights (0x0016AAAC) and, unless the screen
    // is covered, the environments (0x00503F50) and the post-effect filters (0x002709CC).
    static void calc(RenderSingleton* self, bool covered);
    // Its code up to the lights: the engine singleton's +0x22 kept at +0x2C1D; the six camera sets' calcs, the second
    // of each three first given the first's cameras unless bit 0 of +0x2C1F is set; then the two views. When
    // `covered` is false and bit 1 of +0x2C1F clear, all that is drawn too: how far the camera moved, the instances
    // shown, and the lights' first view. Whether it did.
    static bool updateCameras(RenderSingleton* self, bool covered);
    // That code's second part: each instance in the first pool stepped (or its slot given back), then the first
    // list's items gathered in the second pool. `ready`: 0x00232D34's answer; `still`: the camera barely moves.
    void stepInstances(bool ready, bool still);

    // 0x00130134: each instance of the list at +0x50 given the number of its lights (ModelInstance::takeLights).
    void tellLights();

    // 0x001329C4: `instance` put at the end of the list at +0x50 (its node at +0x10), leaving any list it was in.
    void addInstance(ModelInstance* instance);
    // 0x001300D4: a slot of the first pool taken for `instance` and listed in the pool's array; null when the array
    // is full. With no free slot left, null is listed and answered.
    PoolSlot* takeSlot(ModelInstance* instance);

    // 0x0012F880: a mesh put last in the array at +0x1870, nothing when it is full; under the lock at +0x2BAC with `lock`.
    static void addToDraw(RenderSingleton* rs, MeshDraw* mesh, int32_t lock);

    // 0x0013080C, 0x0012FD38: the top screen's camera set (the first of stereoSets) given this projection, or this
    // look-at camera, and no longer the direct one (+0x2C8).
    void usePerspective(const PerspectiveProjection& projection);
    void useLookAt(const LookAtCamera& camera);
    // 0x0012F75C, 0x0012F60C: how near and how far is seen (+0x2C10, +0x2C14), the top set's inverse projection's too.
    void setNear(float distance);
    void setFar(float distance);
    // The depth the top set's two eyes meet at, and how strong the 3D is; the eyes made by 0x003E22D4.
    void setStereo(float depth, float strength);
    // 0x0012FDD0: +0x2B68 to +0x2BA7 for a camera that looks down: a turn about the line across its picture, 0 up to 55
    // degrees down, 30 from 85 on and evenly between.
    void leanTo(const LookAtCamera& camera);
    // How much of that lean something takes that faces `facing`: `share` of it, that times `upright` when it faces up the
    // picture, and between the two by how far it does (0x0051E8AC; 1.0 with no lean); and the turn that gives (0x0051E5F8).
    float leanShare(const float facing[3], float share, float upright) const;
    void leanTurn(float out[9], const float facing[3], float share, float upright) const;

    // `item`'s first slot put at the end of the first list when it is linked in none, leaving any list it still names; or
    // taken out of the list it names. With `lock`, under the lock at +0x2BAC. The singleton may be null, as below.
    static void listDraw(RenderSingleton* rs, DrawItem* item, bool lock);     // 0x00130B74
    static void unlistDraw(RenderSingleton* rs, DrawItem* item, bool lock);   // 0x001310F4

    // A mesh put in one of the lists at +0x288C, under the lock at +0x2BAC, when it is in no list (its slot's node
    // unlinked), leaving the list its slot names first; or taken out of the list its slot names when its node is
    // linked, the count of the list the function is for lowered (whichever list it was in). The singleton is passed:
    // the callers read it from 0x0070B960 and hand it on null when there is none, which is read through only past the
    // node's check.
    static void addToList1(RenderSingleton* rs, MeshDraw* mesh);        // 0x0012F7EC: slot 1, list 1 (+0x2898)
    static void removeFromList1(RenderSingleton* rs, MeshDraw* mesh);   // 0x0012FBAC
    static void addToList2(RenderSingleton* rs, MeshDraw* mesh);        // 0x00130040: slot 3, list 2 (+0x28A4)
    static void removeFromList2(RenderSingleton* rs, MeshDraw* mesh);   // 0x001302A8
    static void addToList3(RenderSingleton* rs, MeshDraw* mesh);        // 0x00130778: slot 4, list 3 (+0x28B0)
    static void removeFromList3(RenderSingleton* rs, MeshDraw* mesh);   // 0x00130930
    static void addToList4(RenderSingleton* rs, MeshDraw* mesh);        // 0x001306E4: slot 5, list 4 (+0x28BC)
    static void removeFromList4(RenderSingleton* rs, MeshDraw* mesh);   // 0x001308BC

    // The scene of a frame, drawn in three layers. The top screen's draw records each in the list of its number at +0x40, then plays
    // it back; the right eye's plays it again, and the bottom screen's draws its own.
    static void recordLayer0(RenderSingleton* rs);            // 0x0013066C
    static void recordLayer1(RenderSingleton* rs);            // 0x00130AA0
    static void recordLayer2(RenderSingleton* rs);            // 0x0013117C
    // 0x00130334: the layer's camera, meshes and recorded list made the ones worked on.
    void chooseLayer(uint32_t layer);
    // 0x001309A4: the layer's meshes written at `cursor`, under the lock at +0x2BAC; nothing while bit 0 of sNoMeshes is set.
    // `kind`: 0 the first layer's, 2 the array at +0x207C, 1, 3, 4 and 5 the list chosen, in which 1 with +0x2C19 clear leaves out
    // some. The original is given the first camera set too, which it does not read.
    void drawMeshes(gpu::CommandCursor& cursor, int kind);
    void beginMeshes();   // inline in that and in 0x003BB8EC: nothing drawn before, and the lights' block
    // 0x00130160: the meshes of the array sorted by their keys (0x0048C428), then each drawn (its slot +0x08), the last one
    // drawn kept. Going from the picture's own layers (above 0xF0) back to the world's, the GPU's state is begun again.
    void drawArray(gpu::CommandCursor& cursor, int kind);
    // 0x001304F0: the same with the list (0x0049F434); without `all`, only the meshes of the layers above 0xF0.
    void drawList(gpu::CommandCursor& cursor, int kind, bool all);
    void beginStateAgain(gpu::CommandCursor& cursor);   // inline in both
    static uint32_t sNoMeshes;   // 0x0070B968: only drawMeshes names its address
    // Each draws its layer over the screen's picture (0 the top screen, 1 its right eye, 2 the bottom): the eye's camera and
    // projection given to the shaders (drawView), then the layer's recorded list played back, nothing with nothing recorded. The
    // bottom screen's (never the second's) are written there and then, from the lists at +0x2898 and +0x28BC.
    static void drawLayer0(RenderSingleton* rs, int screen);   // 0x001321B8
    static void drawLayer1(RenderSingleton* rs, int screen);   // 0x001326D8: with +0x2C1C, over depth and stencil cleared first
    // 0x00132784. The top screen's marks the record the light table's copy waits for; the bottom's gives the last lights' rows
    // their places first, and marks every light as not changed after.
    static void drawLayer2(RenderSingleton* rs, int screen);
    // 0x0012FC20: the camera set of layer `layer` (the first's for another number), and the camera and projection of the
    // screen's eye, made the ones drawn with. A top eye's projection takes its near and far distances from +0x2C10. Any other
    // screen leaves them.
    void chooseEye(int screen, uint32_t layer);
    // 0x0012F914 (in holder_2c3034.cpp): the top screen's picture for each eye, to be drawn once in the next frame from the meshes at
    // +0x207C and laid under the world from then on, made in a heap of their own in the render task's for captures, which is
    // emptied first. The far scenery is left out of the world meanwhile. False, and nothing done, while a screen capture is shown;
    // false with no actors too, though the pictures are made.
    bool makeEyeViews();
    // 0x001303C8 (there too): the array at +0x207C emptied, and filled with the meshes of every instance whose actor is in the
    // room `room` of the stage (Placement::isIn), Link's left out; those instances are in no pass but the pictures' then.
    static void takeRoom(RenderSingleton* rs, int32_t room);
    // 0x0012F8E8: a mesh put last in that array, nothing when it is full.
    static void addToPictures(RenderSingleton* rs, MeshDraw* mesh);
    // 0x0012F62C (there too): both let go, and the far scenery back in the world.
    void dropEyeViews();
    // 0x00130C1C: the fixed commands, the state commands and the viewport's called, then that camera and projection given to the
    // shaders: at `cursor`, or with none in a list of its own. The original is given the two, which are the ones chosen here.
    void drawView(gpu::CommandCursor* cursor);
    void drawView(gpu::CommandCursor* cursor, const float* view, const float* projection);
    // Inline in 0x003BB8EC: `instance`'s meshes alone (kind 7) over the screen last drawn to, seen by that camera, its depths begun again.
    static void drawAlone(RenderSingleton* rs, const ModelInstance* instance, const float* view, const float* projection);
    // 0x00131244: the two matrices at the end of that, at `at`; where they end. `writer` writes first.
    uint32_t putView(uint32_t at, const float* view, const float* projection, uint32_t writer) const;
    // The finished matrix of the projection the last screen or eye was drawn with (+0x29FC).
    const float* drawnFinishedProjection();

    // The constructor's last part (0x00133378 on): the delegate given to the object the engine singleton keeps at
    // +0x1C, once its type is checked. The tests stand in for it.
    static void (*sTail)(RenderSingleton* self);
    static void tail(RenderSingleton* self);

    // +0x00: the vtable 0x006C63F4
    sead::SingletonDisposer<RenderSingleton> singletonDisposer;   // +0x04 (vtable 0x006EF5A8)
    uint32_t m14 = 0;                                            // +0x14
    uint16_t m18 = 0xFFFF;                                       // +0x18
    uint16_t m1A = 0xFFFF;                                       // +0x1A
    const DrawItem* lastMesh = nullptr;                          // +0x1C: the last mesh drawn
    const float* layerView = nullptr;                            // +0x20: the view of the layer worked on, written with it
    LightBuffers* lights = nullptr;                              // +0x24
    uint32_t m28 = 0;                                            // +0x28 to +0x2E: begun again before a layer's meshes, as +0x14 is
    uint8_t m2C = 0, m2D = 0;
    uint16_t m2E = 0;
    sead::Delegate<RenderSingleton> delegate;                    // +0x30 (vtable 0x006F7AAC)
    GpuMemoryObject* gpuMemory[3] = {};                          // +0x40
    GpuMemoryObject* list4C = nullptr;                           // +0x4C: the one of the three a step works on
    sead::ListImpl list50;                                       // +0x50
    SlotPool poolA;                                              // +0x5C
    PointerPool poolB;                                           // +0x1870: the meshes to draw (addToDraw)
    PointerPool poolC;                                           // +0x207C: the meshes of the pictures drawn beforehand (makeEyeViews)
    PointerPool* layerMeshes = nullptr;                          // +0x2888: the first layer's meshes: the array at +0x1870
    sead::ListImpl lists[5];                                     // +0x288C, 0xC apart
    sead::ListImpl* layerList = nullptr;                         // +0x28C8: the other layers' meshes: list 2 or 3
    uint32_t m28CC = 0;                                          // +0x28CC
    // The first stereo set (0x0051E5B8 and 0x0051E5D8 take its camera and projection). FIX (A): with no singleton or no
    // set, the original reads through null.
    static CameraSet& topCameras();
    StereoCameraSet& topSet(uint32_t writer);                    // FIX (A): stops at `writer` with none
    StereoCameraSet* stereoSets[3] = {};                         // +0x28D0
    CameraSet* cameraSets[3] = {};                               // +0x28DC
    CameraSet* drawnSet = nullptr;                               // +0x28E8: chooseEye's three
    CullingThread* culling = nullptr;                            // +0x28EC
    H3dCullView views[2];                                        // +0x28F0, +0x296C
    float m29E8[3] = {0.0f, 0.0f, 0.0f};                         // +0x29E8: sead's Vector3f::zero (0x007A9260)
    float m29F4 = 2.0f;                                          // +0x29F4
    const Camera* drawnCamera = nullptr;                         // +0x29F8
    const Projection* drawnProjection = nullptr;                 // +0x29FC: `frustum`, or the one the set at +0x28E8 uses
    FrustumProjection frustum;                                   // +0x2A00
    OrthoProjection ortho;                                       // +0x2AAC
    uint8_t m2B58[4] = {0, 2, 0x5A, 0x5C};                       // +0x2B58
    uint32_t m2B5C = 0;                                          // +0x2B5C
    uint8_t m2B60[4] = {0, 2, 0x56, 0x59};                       // +0x2B60
    uint32_t m2B64 = 0;                                          // +0x2B64
    float m2B68[3] = {1.0f, 0.0f, 0.0f};                         // +0x2B68: what the lean turns about; sead's Vector3f::ex (0x007A9230) first
    float m2B74[3] = {0.0f, 0.0f, 1.0f};                         // +0x2B74: up the picture, level; sead's Vector3f::ez (0x007A9248) first
    uint32_t m2B80 = 0;                                          // +0x2B80: the lean, below 0
    float m2B84[9];                                              // +0x2B84: the lean's turn; the identity's (0x001151D8) first
    uint32_t m2BA8 = 0;                                          // +0x2BA8
    MadeLater<sead::CriticalSection> lockA;                      // +0x2BAC (0x0010B830)
    MadeLater<sead::CriticalSection> lockB;                      // +0x2BC8
    ModelInstance* surface = nullptr;                            // +0x2BE4: "World" of Actor/ZSurface.bch
    HeapCommands depthList;                                      // +0x2BE8: the blend and depth commands
    HeapCommands maskList;                                       // +0x2BF0: the depth and write mask commands
    const uint32_t* depthListAt6 = nullptr;                      // +0x2BF8: the first list's seventh word
    uint32_t fixedListVram = 0, fixedListWords = 0;              // +0x2BFC
    uint32_t stateListVram = 0, stateListWords = 0;              // +0x2C04
    float m2C10 = 0.1f, m2C14 = 1000.0f;                         // +0x2C10
    uint8_t m2C18[8] = {0, 0, 1, 1, 0, 0, 0, 0};                 // +0x2C18: whether there is a lean; +0x2C1E cleared by the start
    EyeView* eyeViews[2] = {};                                   // +0x2C20: laid under the first layer for each eye, or none
    sead::Heap* eyeHeap = nullptr;                               // +0x2C28: "UraTex", which holds them
    ModelInstance* stencilSphere = nullptr;                      // +0x2C2C: "StencilSphere"
    ModelInstance* stencilPlane = nullptr;                       // +0x2C30: "StencilPlane"
};

}  // namespace display
}  // namespace albw

#endif
