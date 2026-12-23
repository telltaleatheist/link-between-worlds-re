#include "game/graphics/asset_singleton.h"

#include <new>

#include "game/app/resource_root.h"
#include "game/common/byaml_iter.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/graphics/bch_animation.h"
#include "game/graphics/bch_model.h"
#include "game/graphics/drawer_told.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/mesh_draw.h"
#include "game/graphics/render_mgr.h"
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

// 0x0038789C
void FilterTask::drawn(MeshDrawing& drawing) {
    static const uint16_t kStages[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8};   // 0x0069C6CC: each color stage's first register
    for (uint32_t color = 0; color < 6; ++color) {
        if (!entries[color].flag)
            continue;
        for (uint32_t k = 0; k < 6; ++k) {
            if ((drawing.state->m08 >> 4 * k & 0xF) != color)   // which of the six constant colors the stage takes
                continue;
            uint32_t* const out = gpu::commandSpace(drawing.cursor->at, 2, 0x00387908);
            out[0] = entries[color].word;
            out[1] = uint32_t(kStages[k] + 3) | 0x000F0000;
            drawing.cursor->at += 8;
            albw_gfx::record::tell(albw_gfx::record::CombinerConstant{uint8_t(k), drawer_told::colorOf(entries[color].word)});
        }
    }
}

PostEffectHolder* PostEffectHolder::sInstance = nullptr;
sead::SingletonDisposer<PostEffectHolder>* PostEffectHolder::sSingletonDisposer_ = nullptr;

namespace {

const char kNoText[] = "";                                         // 0x006C57E0
const char kWorld[] = "World";                                     // 0x0016D338
const char kFilterHeap[] = "Filter";                               // 0x0016D328
const char kScroll[] = "$scroll";                                  // 0x0016D368

}  // namespace

bool sameText(const char* a, const char* b) {
    if (a == b)
        return true;
    for (int32_t i = 0; i <= 0x40000; ++i) {
        if (a[i] != b[i])
            return false;
        if (!a[i])
            return true;
    }
    return false;
}

// 0x0016CF38
void PostEffectFilter::setUp(const sead::SafeString& path, sead::Heap* parent) {
    m34 = 0;
    if (heap) {
        heap->destroy();   // its slot +0x10
        resource = nullptr;
        instance = nullptr;
        animator = nullptr;
        heap = nullptr;
    }
    sead::ExpHeap* const own = sead::ExpHeap::create(0, kFilterHeap, parent, 1, false);   // 0x0010B954
    heap = own;
    sead::Heap* old = nullptr;
    if (own)
        old = sead::HeapMgr::setCurrentHeap_(own);   // 0x0010983C
    RenderMgr::LoadArg a;
    a.arg.path = sead::SafeString(kNoText);
    a.arg.alignment = 0x20;
    a.arg.archiveName = sead::SafeString(kWorld);
    a.arg.b34 = 7;
    a.arg.b35 = 0xFF;
    a.arg.b36 = 0;
    a.arg.b37 = 1;
    a.arg.b38 = 1;
    a.name = sead::SafeString(path.cstr());
    a.heap = heap;
    a.m4C = 0;
    resource = RenderMgr::load(RenderMgr::sInstance, a);   // 0x00504D48
    BchResource* const file = dynamic_cast<BchResource*>(resource);
    // FIX (A): no file (or a resource that is not a .bch file's) has the original read its models through null.
    if (!file)
        originalFaults(0x0016D064, "no post-effect filter's model file: its models read through null");
    auto firstModel = [&]() -> BchModel* {
        return file->models.ptrNum > 0 ? static_cast<BchModel*>(file->models.ptrs[0]) : nullptr;
    };
    ModelInstanceArg arg;
    arg.resourceName = sead::SafeString(kNoText);
    arg.modelName = sead::SafeString(kNoText);
    arg.model = firstModel();
    arg.type = 1;
    arg.mode = 1;
    arg.ownStates = 1;
    arg.layer = 0xF0;
    instance = createModelInstance(arg);   // 0x002C2D00
    if (!instance)
        originalFaults(0x0016D0C8, "no instance of the post-effect filter's model: its flags read through null");
    instance->flags |= 0x90001;
    // FIX (A): with no task the original reads the attachment's +0x38 through null.
    if (!task)
        originalFaults(0x004CE6B0, "a post-effect filter with no task attached: read through null");
    instance->attach(0, &task->attachment);   // 0x004CE68C
    instance->m134 = 0;   // 0.0
    instance->setShown(0);   // 0x004CF478
    const uint32_t word = *instance->stateWord(0, 0);   // 0x00584CA8
    m10 = int32_t(word);
    for (int i = 0; i < 4; ++i)
        color[i] = uint8_t(word >> (8 * i));
    task->entries[0].flag = 1;
    task->entries[0].word = word & 0x00FFFFFF;
    path.assureTermination();   // its slot +0x08, twice
    morningFog = sameText(path.cstr(), kMorningFogPath) ? 1 : 0;
    scroll = 0;
    BchModel* const m = firstModel();
    // FIX (A): a file with no models has the original read the first's record through null.
    if (!m)
        originalFaults(0x0016D1E4, "a post-effect filter's file with no models: its record read through null");
    const H3dResource& h = *m->h3d;
    const BchRef userData{m->model.section, m->model.offset + 0x94};
    if (bchIsSet(h, userData, 0x0016D1E8)) {
        const BchTarget t = bchTarget(h, userData, 0x0016D1E8);
        if (findName(h, BchRef{t.ref.section, t.ref.offset + 4}, kScroll, 7) != 0xFFFF) {   // 0x00564ABC
            scroll = 1;
            BchStateSet* const states = instance->states;
            if (!states)
                originalFaults(0x0016D21C, "a post-effect filter's instance with no states: read through null");
            for (uint32_t i = 0; int32_t(i) < int32_t(states->count); ++i)
                states->states[i].flags |= 0x3000;
        }
    }
    const int32_t n = file->animations.ptrNum;
    if (n > 0) {
        void* const block = sead::allocFromCurrentHeap(ModelAnimator::k3dsSize, sizeof(ModelAnimator));   // 0x0010BAB4
        ModelAnimator* made = nullptr;
        if (block) {
            made = new (block) ModelAnimator(n, &path, 1);   // 0x0016A2FC
            made->address3ds = sead::Heap::address3ds(block);
        }
        animator = made;
        if (!made)
            originalFaults(0x0016A2A8, "no room for the post-effect filter's animator: its table read through null");
        for (int32_t i = 0; i < n; ++i) {
            const sead::PtrArrayImpl& list = file->animations;
            BchAnimation* const anim = uint32_t(list.ptrNum) > uint32_t(i) ? static_cast<BchAnimation*>(list.ptrs[i]) : nullptr;
            made->set(uint32_t(i), anim);   // 0x0016A2A4
        }
        made->setUp(-1, -1, instance);   // 0x0016A02C
    }
    m1C = 0;
    m20 = 0.0f;
    m18 = 0;
    m35 = 0;
    // FIX (A): with no heap of its own the original calls through null.
    if (!heap)
        originalFaults(0x0016D2F4, "no post-effect filter's heap: its vtable read through null");
    heap->adjust();   // its slot +0x14
    if (own)
        sead::HeapMgr::setCurrentHeap_(old);
}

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
    // FIX (A): no room for the filter has the original set up a filter at address 0.
    if (!filter)
        originalFaults(0x0016CF54, "no room for the post-effect filter: its set-up reads through null");
    filter->setUp(sead::SafeString("Environment/GlassFilter.bch"), nullptr);   // 0x0016CF38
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
    const ByamlIter root(sceneEnv->data, sceneEnv->dataSize);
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
    const ByamlIter root(sceneEnv->data, sceneEnv->dataSize);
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

int16_t AssetSingleton::lastOn(uint32_t pc) const {
    if (m7CB8 < 1 || m7CB8 > 10)
        originalFaults(pc, "a count of environments on outside their list: read around the list");
    return m7CC4[m7CB8 - 1];
}

// 0x00273210
void AssetSingleton::changeArea(int32_t apply) {
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    const bool follow = map && map->flagOf(1, 4);
    const int16_t lastPlace = m7CB8 != 0 ? lastOn(0x0027326C) : int16_t(-1);
    if (follow && lastPlace >= 0) {
        // The last to come on goes off when its flag changes back.
        SwitchSceneEnv& last = environmentAt(lastPlace);
        if (last.m578 >= 0 && int8_t(last.m579) != int32_t(map->flagOf(last.m576, uint8_t(last.m578)))) {
            last.m584 = 0;
            --m7CB8;   // the original only when it is above 0
        }
    }
    if (follow) {
        for (int32_t i = 0; i < poolCount; ++i) {
            SwitchSceneEnv& env = pool[i];
            if (env.m578 < 0)
                continue;
            const bool flag = map->flagOf(env.m576, uint8_t(env.m578));
            if (env.kind == 3) {
                bool listed = false;
                for (int32_t k = 0; k < env.count && !listed; ++k)
                    listed = env.numbers[k] == m7CB0;
                if (!listed)
                    continue;
            }
            if (env.m584 != 0 || int8_t(env.m579) != int32_t(flag))
                continue;
            env.m584 = 1;
            if (m7CB8 < m7CBC)
                m7CC4[m7CB8++] = int16_t(i);
        }
    }
    const int32_t area = m7CB8 != 0 ? lastOn(0x00273420) : -1;
    if (m7CAC == area)
        return;
    const SwitchSceneEnv* const old = m7CAC < 0 ? nullptr : &environmentAt(m7CAC);
    const SwitchSceneEnv* const now = area < 0 ? nullptr : &environmentAt(area);
    m7CAC = area;
    if (!apply)
        return;
    int32_t number = 0;
    if (now && now->m578 >= 0)
        number = int16_t(now->m574);
    else if (old && old->m578 >= 0)
        number = int16_t(old->m574);
    m7CB4 = number;
    if (!map)   // FIX (A): the original reads the map's stage through null
        originalFaults(0x004ACC38, "an area changed with no map: its stage read through null");
    if (StageRoom* const room = map->stageRoom())
        room->m3FC = int8_t(area);
    Object70BB18::useArea(Object70BB18::sInstance, area, float(number));   // 0x0016B5B8
    changeLightPlaces();
    changeColors();
    changePostEffect();
    changeEffect();
}

}  // namespace display
}  // namespace albw
