#include "game/graphics/asset_singleton.h"

#include <new>

#include "game/app/resource_root.h"
#include "game/common/byaml_iter.h"
#include "game/common/not_ported.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/safe_string.h"

namespace albw {
namespace display {

namespace {

// The SafeStrings the static initializer 0x005C4138 makes from 0x0074F73C on, 8 bytes each: the kinds' keys
// (0x0074F78C) are the last four, so a kind below 0 takes one of the keys before them.
const char* const kKeys[14] = {"ch0", "ch1", "ch2", "bg0", "bg1", "bg2", "isfixed_ch", "isfixed", "fog0", "fog1",
                               "cmn", "crs", "stg", "obj"};

// The kind's key, read as the original reads it: the table's entry at the kind (-10 to 3 stay in the keys above).
// Every caller passes 0. Past them the original reads the .bss words around the keys (the tests' memory has zeros
// after them, so kind 4 faults at the key's vtable read); the port stops there (FIX (A), docs/fixes.md).
const char* kindKey(int32_t kind, uint32_t at) {
    if (kind < -10 || kind > 3)
        originalFaults(at, "an environment kind past the key strings: its key's vtable is read through null");
    return kKeys[kind + 10];
}

// A new environment in a block from the current heap (0x0010BAB4), or null when there is no room.
template <class T>
T* makeEnv() {
    void* block = sead::allocFromCurrentHeap(T::k3dsSize, sizeof(T));
    return block ? new (block) T(sead::Heap::address3ds(block)) : nullptr;
}

}  // namespace

// ---- the post-effect filter -----------------------------------------------------------------------------------------

// 0x0016D9C0
PostEffectFilter::PostEffectFilter(uint32_t address3ds_) : address3ds(address3ds_) {
    void* block = sead::allocFromCurrentHeap(FilterTask::k3dsSize, sizeof(FilterTask));
    if (block)
        task = new (block) FilterTask(sead::Heap::address3ds(block));   // cleared by 0x00110490 first
}

PostEffectHolder* PostEffectHolder::sInstance = nullptr;
sead::SingletonDisposer<PostEffectHolder>* PostEffectHolder::sSingletonDisposer_ = nullptr;

void (*PostEffectHolder::sSetUpFilter)(PostEffectFilter*, const sead::SafeString&, sead::Heap*) =
    [](PostEffectFilter*, const sead::SafeString&, sead::Heap*) { notPorted(0x0016CF38); };

// 0x002701E0
PostEffectHolder* PostEffectHolder::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(PostEffectHolder));
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        PostEffectHolder* h = new (block) PostEffectHolder(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &h->singletonDisposer;
        sInstance = h;
    }
    return sInstance;
}

// The disposer's slot 0 (vtable 0x006EF6AC: 0x00270920), past its check.
void PostEffectHolder::deleteSingleton_() { notPorted(0x00270920); }

PostEffectHolder::PostEffectHolder(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds) {
    void* block = sead::allocFromCurrentHeap(PostEffectFilter::k3dsSize, sizeof(PostEffectFilter));
    filter = block ? new (block) PostEffectFilter(sead::Heap::address3ds(block)) : nullptr;
    sSetUpFilter(filter, sead::SafeString("Environment/GlassFilter.bch"), nullptr);
    if (!filter)
        originalFaults(0x00270290, "no room for the post-effect filter: its color is stored through null");
    // The color at 0x0070BB88 (0xFF, 0x48, 0xFF, 0xFF from the static initializer 0x005AB0E0), its bytes turned around.
    static constexpr uint8_t kColor[4] = {0xFF, 0x48, 0xFF, 0xFF};
    for (int i = 0; i < 4; ++i)
        filter->color[i] = kColor[3 - i];
    heap = sead::ExpHeap::create(0x1E000, "PEFilter", nullptr, 1, false);
}

// ---- the asset singleton --------------------------------------------------------------------------------------------

AssetSingleton* AssetSingleton::sInstance = nullptr;
sead::SingletonDisposer<AssetSingleton>* AssetSingleton::sSingletonDisposer_ = nullptr;

// 0x00272570
AssetSingleton* AssetSingleton::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(AssetSingleton));
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        AssetSingleton* s = new (block) AssetSingleton(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &s->singletonDisposer;
        sInstance = s;
    }
    return sInstance;
}

// The disposer's slot 0 (vtable 0x006EF6BC: 0x00272DC0), past its check.
void AssetSingleton::deleteSingleton_() { notPorted(0x00272DC0); }

// 0x002738F4
AssetSingleton::AssetSingleton(sead::Heap* heap, uint32_t address3ds_)
    : address3ds(address3ds_),
      singletonDisposer(heap, address3ds_),
      pool(address3ds_ + 0x28),
      switches(address3ds_ + 0x3D80) {
    environments[0] = makeEnv<SceneEnv>();
    environments[1] = makeEnv<SceneEnv>();
    environments[2] = makeEnv<NamedSceneEnv>();
    PostEffectHolder::createInstance(nullptr);
    loadEnvironments();
}

// 0x0027139C
void AssetSingleton::loadEnvironments() {
    sead::ResourceLoadArg arg;
    arg.path = "Byaml/SceneEnv.byaml";
    arg.alignment = 0x20;
    arg.archiveName = "World";
    arg.b34 = 7;
    arg.b35 = 0xFF;
    arg.b36 = 0;
    arg.b37 = 0;
    arg.b38 = 1;
    if (!ResourceRoot::sInstance)
        originalFaults(0x001E1F8C, "no resource root: its load reads its slot through null");
    sceneEnv = ResourceRoot::sInstance->load(arg);
    readEnvironment(0, "Common");
    readSwitchEnvironments(0, "Common_SW");
}

// 0x002715F8
void AssetSingleton::readEnvironment(int32_t kind, const sead::SafeString& name) {
    SceneEnv* env = environments[uint32_t(kind) < 3 ? kind : 0];
    if (!env)
        originalFaults(0x0027161C, "no environment: its kind is stored through null");
    env->kind = int8_t(kind);
    env->kindSet = true;
    env->reset();
    env->name.copy(name, -1);
    if (!sceneEnv)
        originalFaults(0x0027164C, "no SceneEnv.byaml: its bytes are read through null");
    const ByamlIter root(sceneEnv->data);
    ByamlIter list;
    if (!root.tryGetIterByKey(&list, name.cstr()))
        return;
    ByamlIter entry;
    for (int32_t i = 0; list.tryGetIterByIndex(&entry, i); ++i) {
        int32_t v;
        if (entry.tryGetIntByKey(&v, kindKey(env->kind, 0x002716C4))) {
            env->read(entry);
            return;
        }
    }
}

// 0x00271968
void AssetSingleton::readSwitchEnvironments(int32_t kind, const sead::SafeString& name) {
    if (!sceneEnv)
        originalFaults(0x00271988, "no SceneEnv.byaml: its bytes are read through null");
    const ByamlIter root(sceneEnv->data);
    ByamlIter list;
    if (!root.tryGetIterByKey(&list, name.cstr()))
        return;
    ByamlIter entry;
    for (int32_t i = 0; list.tryGetIterByIndex(&entry, i); ++i) {
        int32_t v;
        if (!entry.tryGetIntByKey(&v, kindKey(kind, 0x00271A08)))
            continue;
        if (switchCount >= switchCapacity)
            originalFaults(0x00271A58, "the switch environments are full: the next one's vtable is read through null");
        SwitchSceneEnv& env = switches[switchCount++];
        env.reset();
        env.kind = int8_t(kind);
        env.kindSet = true;
        env.name.copy(name, -1);
        env.m582 = uint16_t(switchCount - 1);
        env.read(entry);
    }
}

}  // namespace display
}  // namespace albw
