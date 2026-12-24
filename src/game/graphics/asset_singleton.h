// The asset singleton the render task's prepare makes after the effect holder (0x00272570, 0x7CDC bytes, at
// 0x0070BC60), and the post-effect filter's holder it makes (0x002701E0, 0x60 bytes, at 0x0070BB80): the scene
// environments read from World/Byaml/SceneEnv.byaml, a block of colors, and the "PEFilter" heap
// (docs/render-task.md, "The asset singleton"). The binary has no type names: these names are ours.
#ifndef ALBW_GAME_GRAPHICS_ASSET_SINGLETON_H
#define ALBW_GAME_GRAPHICS_ASSET_SINGLETON_H

#include <cstdint>

#include "game/graphics/holder_2330f8.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/scene_env.h"
#include "game/sead/disposer.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
class LoadedResource;
class NamedResource;
class SafeString;
}  // namespace sead

namespace albw {

struct Room;

namespace display {

// The 0x58-byte object the filter makes (0x0016D9C0): cleared, a disposer in the heap holding it, its own address at
// +0x18, a delegate at +0x24 of its slot +0x08 (0x0038789C) kept at +0x20, and six 5-byte entries (-1 and 0) at +0x39.
// Vtable 0x006E62C8 (over 0x006E83AC). The filter's set-up attaches it to its model's first mesh (its node at +0x10,
// +0x38 whether attached) and writes the first entry.
struct FilterTask : sead::IDisposer {
    static constexpr uint32_t k3dsSize = 0x58;
    explicit FilterTask(uint32_t address3ds_) : sead::IDisposer(address3ds_), address3ds(address3ds_) {
        attachment.onDraw = &onDraw;
    }
    void drawn(MeshDrawing& drawing);   // 0x0038789C, its slot +0x08: the material's constant colors its entries name replaced
    uint32_t address3ds;
    MeshAttachment attachment;   // +0x10 to +0x38
    sead::Delegate1<FilterTask, MeshDrawing&> onDraw{this, &FilterTask::drawn};   // +0x24 (vtable 0x006F7B6C)
    struct Entry {
        uint32_t word = 0xFFFFFFFF;   // +0x00 (unaligned on the 3DS): the color
        uint8_t flag = 0;             // +0x04: whether it replaces the material's
    };
    Entry entries[6];            // +0x39
};

// The post-effect filter (0x0016D9C0, 0x38 bytes): its task at +0x08, a color at +0x14 (0xFF, 0xFF, 0x48, 0xFF once
// its holder sets it), 1.0 at +0x20 and sead's Vector3f::zero at +0x28.
struct PostEffectFilter {
    static constexpr uint32_t k3dsSize = 0x38;
    // 0x0016D9C0: its task from the current heap (none when there is no room).
    explicit PostEffectFilter(uint32_t address3ds_);

    // 0x0016CF38: the model file at `path` (in World) loaded into a heap of its own ("Filter", made in `heap`, the
    // current heap when null), an instance of its first model made (type 1, mode 1, states of its own, layer 0xF0) with
    // the task attached to its first mesh, its first material's first state word kept (+0x10, +0x14, the task's first
    // entry), and an animator for the file's animations (docs/render-task.md, "The post-effect filter"). A filter set
    // up before has its heap destroyed first.
    void setUp(const sead::SafeString& path, sead::Heap* heap);
    static constexpr char kMorningFogPath[] = "Environment/PEMorningFog.bch";   // 0x0016D348

    // 0x0016D47C, once a frame: its color a step nearer the one asked for (+0x10, over +0x1C steps), shown while that
    // is not clear and +0x34 is set, then put before the camera, its texture moved with the camera ("$scroll") and its
    // animator stepped.
    void calc();

    uint32_t address3ds;
    ModelInstance* instance = nullptr;          // +0x00
    sead::LoadedResource* resource = nullptr;   // +0x04: the model file's resource
    FilterTask* task = nullptr;                 // +0x08
    ModelAnimator* animator = nullptr;          // +0x0C
    int32_t m10 = -1;                           // +0x10
    uint8_t color[4] = {0xFF, 0xFF, 0xFF, 0xFF};   // +0x14
    uint32_t m18 = 0;                           // +0x18
    uint32_t m1C = 0;                           // +0x1C
    float m20 = 1.0f;                           // +0x20
    sead::Heap* heap = nullptr;                 // +0x24: the "Filter" heap
    float m28[3] = {0.0f, 0.0f, 0.0f};          // +0x28
    uint8_t m34 = 0;                            // +0x34
    uint8_t m35 = 0;                            // +0x35
    uint8_t scroll = 0;                         // +0x36: the model's user data has "$scroll"
    uint8_t morningFog = 0;                     // +0x37: the path is "Environment/PEMorningFog.bch"
};

// sead's string compare as it is inlined (0x0016CF38, 0x0027033C): equal when the same text, else character by character up
// to 0x40001 of them.
bool sameText(const char* a, const char* b);

// 0x0016D37C: an instance put before the first stereo set's camera, as far off as the eyes' pictures meet times `scale`
// (just past the near distance when that is further), turned with it and sized to fill the view there.
void placeBeforeCamera(ModelInstance& instance, float scale);

// 0x0051E940: a material animation's materials marked in the instance's states (0x005675BC); nothing for the other kinds.
void markAnimated(BchAnimation* animation, ModelInstance& instance);

// How far a filter's two textures move a frame: with the camera (0x0070BBA0, one pair or the other) and by themselves
// (0x0070BBB0), as the static initializer 0x005AB0E0 leaves them.
struct FilterScroll {
    float rates[2][2];
    float drifts[2][2];
};
extern FilterScroll gFilterScroll;

// The filter's holder (0x002701E0, 0x60 bytes, its disposer's vtable 0x006EF6AC).
class PostEffectHolder {
public:
    static constexpr uint32_t k3dsSize = 0x60;
    static PostEffectHolder* sInstance;                                   // 0x0070BB80
    static sead::SingletonDisposer<PostEffectHolder>* sSingletonDisposer_;   // 0x0070BB84
    // 0x002701E0: made once in `heap` (the current heap when null): the filter, its model file
    // "Environment/GlassFilter.bch" set up (0x0016CF38), and the 0x1E000-byte "PEFilter" heap.
    static PostEffectHolder* createInstance(sead::Heap* heap);
    static void deleteSingleton_();

    PostEffectHolder(sead::Heap* heap, uint32_t address3ds);
    // 0x002709CC, from the render singleton's calc: the fade below while +0x5C is set, then each filter's calc.
    static void calc(PostEffectHolder* self);
    // 0x0027033C: the filter of the model file `path` (in World) made the one shown, `color` its color when one is given:
    // one of the two at +0x14 when it is that file's already, else a new one in the "PEFilter" heap, once both places are
    // taken in the first of them that is not shown. With the holder's own filter covering the screen (0x0027033C's test
    // of it) or +0x20 set it only waits its turn; else the others fade out and it fades in over `frames` frames (30, or 1
    // when no other was there, for `frames` below 1), its first animation started.
    void show(const sead::SafeString& path, const uint8_t color[4], int32_t frames);
    // 0x00270784: the filters shown fade out over `frames` frames (30 for a number below 0), and none is to come in.
    void hide(int32_t frames);
    // 0x002707A4: each of the two that is shown, its color reached or not clear, fades to clear over `frames` frames.
    void fadeOthers(uint32_t frames);
    // 0x00270954: with the filter shown and its color reached, it fades out over 30 frames, and the one at +0x1C in.
    void fadeOut();
    // 0x002706E0: the filter that waits at +0x20, if any, is the one at +0x1C from here on, its color coming in over `frames` (30 for a number
    // below 0) unless the holder's own filter covers the screen.
    void showWaiting(int32_t frames);
    // 0x00270878: the others fade out and the holder's own filter comes in to its color, over 30 frames or, `atOnce`, one. Unless
    // `atOnce`, only when it is off and stands still, and +0x5C is clear.
    void fadeIn(bool atOnce);
    // 0x00270114, for a new kind of place: the filters shown forgotten and their heap emptied; the holder's own fades out when a
    // demo runs in a place of kind 8 or 0x26, or, when dropKind found it on and Link's +0xC0 is set, fades in.
    static void prepareKind(PostEffectHolder* self);
    // 0x002700A8, when a kind of place is dropped: the same forgotten, the holder's own filter clear, and whether it was on
    // kept (+0x5D).
    static void dropKind(PostEffectHolder* self);
    sead::SingletonDisposer<PostEffectHolder> singletonDisposer;   // +0x00
    PostEffectFilter* filter = nullptr;   // +0x10
    PostEffectFilter* m14 = nullptr;      // +0x14: up to two filters more
    PostEffectFilter* m18 = nullptr;      // +0x18
    PostEffectFilter* m1C = nullptr;      // +0x1C: the one to fade in as the first fades out
    PostEffectFilter* m20 = nullptr;      // +0x20: set, and a new filter takes its place here too (what sets it is not traced)
    sead::Heap* heap = nullptr;           // +0x58: "PEFilter"
    uint8_t m5C = 0;                      // +0x5C
    uint8_t m5D = 0;                      // +0x5D
};

// The asset singleton (its disposer's vtable 0x006EF6BC).
class AssetSingleton {
public:
    static constexpr uint32_t k3dsSize = 0x7CDC;
    static AssetSingleton* sInstance;                                   // 0x0070BC60
    static sead::SingletonDisposer<AssetSingleton>* sSingletonDisposer_;   // 0x0070BC64
    // 0x00272570: made once in `heap` (the current heap when null) and started (0x002738F4).
    static AssetSingleton* createInstance(sead::Heap* heap);
    static void deleteSingleton_();

    // 0x002738F4: the pools and environments made, the filter's holder made (0x002701E0), the environments read
    // (0x0027139C).
    AssetSingleton(sead::Heap* heap, uint32_t address3ds);

    // 0x0027139C: World's Byaml/SceneEnv.byaml loaded, then its "Common" entry read into the first environment and
    // its "Common_SW" entries into the second pool.
    void loadEnvironments();
    // 0x002715F8: environment `kind` (0 to 2, else the first) reset, named `name` and given the first entry of the
    // file's `name` list that has kind's key.
    void readEnvironment(int32_t kind, const sead::SafeString& name);
    // 0x00271968: each entry of the file's `name` list that has kind's key read into the next environment of the
    // second pool, numbered by its place there.
    void readSwitchEnvironments(int32_t kind, const sead::SafeString& name);

    // The environments of the place the game goes to (place_light.cpp; docs/lighting-setup.md, "A place's light").
    // 0x00271494: the light singleton's set-up, called on this object and not using it.
    static void setUpLights();
    // 0x002722F8, for a new kind of place: the environment of its kind read (the row's name without the number at its end,
    // and that with "_SW", but not for the title scene's), and the post effects dropped.
    void prepareKind(const Room& room);
    // 0x0027170C, for a new stage: the environments of its row read, the lights made ready, the areas' environments and
    // entries made, then a fog for each of the two that one of the environments in use names.
    void prepareStage(const Room& room);
    // 0x00271360 and 0x002738C0, when a kind of place and a stage are dropped. `keep` is Object70BB18::dropStage's.
    void dropKind();
    void dropStage(int32_t keep);
    // 0x002714A4: the areas' environments: one for each entry of the file's `name` list that has the key "obj", then the
    // switches'; and the lights' entries, for no area (-1) and for each of them.
    void makeAreas(const sead::SafeString& name);
    // 0x00272128: the first pool's environment of `like`'s kind, flag and numbers, else its next, reset, for objects, named
    // `name`.
    SwitchSceneEnv* areaEnvironment(const sead::SafeString& name, const SwitchSceneEnv* like);
    // 0x002725D8: each of the switches copied into the first pool's environment for it.
    void copySwitches();
    // 0x00270E38: the lights' entry of the area `area` (-1 the stage as a whole) given its lights, by the environments in use
    // and the area's own: a dark one's by the file "dlgt" names, the others by "ch0" to "ch2" and "bg0" to "bg2", in the color
    // "amb" (area_lights.cpp).
    void giveAreaSets(int32_t area);

    // 0x002724E0, as Link comes into the room whose "UNQ" is `unique` and whose number is `number`: every room's area found and
    // lit, the area he is in found by the flags as they are, and its light, places, colors and effects there at once.
    static void enterRoom(AssetSingleton* self, int16_t unique, int32_t number);
    // 0x00272E30: the area each of the stage's rooms is in (StageRoom::m3FC: the first of the first pool's environments that
    // names its "UNQ", -1 with none), and an entry of the lights for the stage as a whole and for each area that has none yet.
    void giveRoomAreas();
    // 0x00272FA4: the environments' marks cleared, and the area for the room m7CB0 taken (m7CAC): the first whose flag is as it
    // asks of those for no room, else of those for this one the one whose flag is the furthest on. It starts the list of those on.
    void startAreas();

    // 0x00273210, from the lights' step: the area's environments that wait on a flag (the first pool's, +0x578 the flag's
    // bank and +0x576 its number) come on and go off, the last to come on is the area Link is in, and when that changes
    // and `apply` is set the lights and the environment are told (docs/render-task.md, "The area's environment").
    void changeArea(int32_t apply);

    // What an area's environment changes, in this order after the lights (area_change.cpp; docs/render-task.md, "The area's
    // environment"). Each takes the environments in use as they are with the area's own: `Using`.
    // 0x0027355C: how the area's lights follow what they follow, and the places the environments fix for them.
    void changeLightPlaces();
    // 0x00271AB8: the material colors: the plain ones, then each environment's that names a color set.
    void changeColors();
    // 0x00271D94: the post effect: none, or one with its color, faded in over the area's frames.
    void changePostEffect();
    // 0x00272C20: the lights' +0xF7C ("eft").
    void changeEffect();

    // The first pool's environment `i`, or its first past the count (the original's unsigned compare).
    SwitchSceneEnv& environmentAt(int32_t i) { return pool[uint32_t(poolCount) > uint32_t(i) ? i : 0]; }

    // The last of the list at +0x7CC4, read at `pc`. FIX (A): a count outside the list's ten reads the words around it.
    int16_t lastOn(uint32_t pc) const;

    uint32_t address3ds;
    sead::SingletonDisposer<AssetSingleton> singletonDisposer;   // +0x0000
    SceneEnv* environments[3] = {};                              // +0x0010: 0x588, 0x588 and 0x5D4 bytes
    int32_t poolCount = 0;                                       // +0x001C (+0x24 points at +0x28)
    int32_t poolCapacity = 10;                                   // +0x0020
    AddressedArray<SwitchSceneEnv, 10, 0x620> pool;              // +0x0028
    SceneEnv* inUse[3] = {};                                     // +0x3D68: the environments in use, one of each kind
    int32_t switchCount = 0;                                     // +0x3D74 (+0x3D7C points at +0x3D80)
    int32_t switchCapacity = 10;                                 // +0x3D78
    AddressedArray<SwitchSceneEnv, 10, 0x620> switches;          // +0x3D80
    EnvColors colors;                                            // +0x7AC0
    sead::NamedResource* sceneEnv = nullptr;                     // +0x7CA8: SceneEnv.byaml
    int32_t m7CAC = -1;                                          // +0x7CAC: the environment in use, by its place in the pool
    int16_t m7CB0 = 0;                                           // +0x7CB0: the "UNQ" of the room Link is in (not set by the maker)
    int16_t m7CB2 = 0;                                           // +0x7CB2: that room's number (the same)
    int32_t m7CB4 = 1;                                           // +0x7CB4: the frames an area's change takes
    int32_t m7CB8 = 0;                                           // +0x7CB8: the environments on (+0x7CC0 points at +0x7CC4)
    int32_t m7CBC = 10;                                          // +0x7CBC
    int16_t m7CC4[10] = {};                                      // +0x7CC4: in the order they came on
    const SceneEnv* m7CD8 = nullptr;                             // +0x7CD8: the environment that made the last dark area dark
};

}  // namespace display
}  // namespace albw

#endif
