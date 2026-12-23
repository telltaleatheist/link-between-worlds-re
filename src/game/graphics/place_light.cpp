// A place's light made ready and dropped, decompiled by hand: the lights every place has, the environments
// World/Byaml/SceneEnv.byaml gives a kind of place and a stage, the areas' entries and the fogs (object_0070bb18.h,
// asset_singleton.h, holder_50450c.h). docs/lighting-setup.md, "A place's light". Each originalFaults here is FIX (A)
// (docs/fixes.md).
#include <cstring>
#include <new>

#include "game/app/engine_singleton.h"
#include "game/app/resource_root.h"
#include "game/common/byaml_iter.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070bb18.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/demo/demo.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/bch_file.h"
#include "game/graphics/holder_50450c.h"
#include "game/graphics/light_ctrl.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/safe_string.h"
#include "game/player/state_machine.h"

namespace albw {

namespace {

const float kBlack[4] = {0.0f, 0.0f, 0.0f, 1.0f};   // sead's Color4f::cBlack (0x0079DFAC)
constexpr uint32_t kSets = 51;                      // the color sets at +0x284
constexpr uint32_t kAreaSets = 48;                  // those the areas' entries take

LightColorSet& setAt(Object70BB18& lights, uint32_t number) { return lights.colors284[number < kSets ? number : 0]; }

// A .bch file of one of the environment's folders in World's archive, loaded for the stage (inline in 0x0016B2E4 and
// 0x0050419C); null when no device has it.
display::BchResource* loadFile(const char* folder, const sead::SafeString& name) {
    display::RenderMgr::LoadArg a;
    a.arg.path = "";   // 0x006C57E0
    a.arg.alignment = 0x20;
    a.arg.archiveName = folder;
    a.arg.b34 = 7;
    a.arg.b35 = 4;
    a.name = sead::SafeString(name.cstr());
    a.m4C = 0;   // all of it in main memory, none in VRAM
    const sead::FormatFixedSafeString<128> path("%s/%s", folder, name.cstr());   // 0x00689578
    ResourceRoot* const root = ResourceRoot::sInstance;
    if (!root)
        originalFaults(0x001E0BDC, "no resource root: its device read through null");
    a.device = root->deviceWith(sead::SafeString(path.cstr()), -1);   // 0x001E0B94
    if (!a.device)
        return nullptr;
    a.arg.b36 = 0xF;
    a.arg.b37 = 1;
    a.arg.b38 = 1;
    return dynamic_cast<display::BchResource*>(display::RenderMgr::load(display::RenderMgr::sInstance, a));   // 0x00504D48
}

display::LightList* makeList() {
    void* const block = sead::allocFromCurrentHeap(display::LightList::k3dsSize, sizeof(display::LightList));   // 0x0010BAB4
    return block ? new (block) display::LightList() : nullptr;
}

void fillList(display::LightList* list, display::BchResource* file) {
    if (!list)
        originalFaults(0x00270C28, "no room for a place's lights: their file written through null");
    list->fill(file, nullptr);   // 0x00270C14
}

const MapRow& rowOf(const Room& room) {
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    if (!map)
        originalFaults(0x00582278, "no object at 0x0070C8E0: its rows read through null");
    const MapRow* const row = map->row(room.kind, room.number);   // 0x00582260
    if (!row)
        originalFaults(0x006898B0, "a kind with no rows: its name read through null");
    return *row;
}

}  // namespace

// ---- the lights -----------------------------------------------------------------------------------------------------

void Object70BB18Entry::make() {
    m04 = m06 = -1;
    for (LightColorSet*& s : sets)
        s = nullptr;
    m20 = nullptr;
    m24 = nullptr;
    count = frames = 0;
    share = 1.0f;
    fading = m35 = 0;
}

// 0x001B7980. No destructor runs, as on the 3DS.
void Object70BB18Entry::release() {
    for (LightColorSet*& s : sets)
        s = nullptr;
    m06 = m04 = -1;
    sead::freeBlock(m20);   // 0x0058FA5C
    sead::freeBlock(m24);
    m20 = nullptr;
    m24 = nullptr;
}

// 0x001B78E0
void Object70BB18Entry::giveSet(uint32_t place, display::LightList* list, const float color[4]) {
    const uint32_t number = 6u * uint32_t(int32_t(m04)) + place;
    LightColorSet*& at = sets[place < 6 ? place : 0];
    at = &setAt(*Object70BB18::sInstance, number);
    LightColorSet& s = *at;
    s.m15 = s.m16 = s.m17 = 1;
    s.m08 = s.m0C = s.m10 = 0.0f;
    s.m00 = list;
    s.m14 = 1;
    s.m04 = number;
    std::memcpy(s.colors[1], color, sizeof s.colors[1]);
    std::memcpy(s.colors[0], color, sizeof s.colors[0]);
}

void Object70BB18::freeItem(int32_t i) {
    Object70BB18Item* const item = items7C[i];
    item->m00 = items7CFree;
    items7CFree = item;
}

// 0x0048C320
void Object70BB18::eraseItems(int32_t i, int32_t num) {
    if (num < 0)
        return;
    for (int32_t k = i; k + num < items7CNum; ++k)
        items7C[k] = items7C[k + num];
    items7CNum -= num;
}

// 0x0016B2E4
display::BchResource* Object70BB18::loadLightSet(const sead::SafeString& name) {
    return loadFile("World/Environment/LightSet", name);
}

// 0x0016AF1C
void Object70BB18::setUp(Object70BB18* self) {
    if (!self)
        originalFaults(0x0016AF2C, "no light singleton: its flags written through null");
    self->mFA7 = 1;
    self->mFA8 = 1;
    const EngineSingleton* const engine = EngineSingleton::sInstance;
    if (!engine)
        originalFaults(0x0016AF50, "no engine singleton: its mode read through null");
    const char* const name = engine->m25 == 2   ? "title_triforce.bch"
                             : engine->m25 == 3 ? "staffroll_picture.bch"
                                                : "gt_common.bch";
    display::BchResource* file = loadLightSet(name);
    self->mF6C = makeList();
    fillList(self->mF6C, file);
    file = loadLightSet("cross_info_f.bch");
    self->mF70 = makeList();
    fillList(self->mF70, file);
    Object70BB18Entry& own = self->pairs[1];
    own.m04 = 8;
    own.m06 = -2;
    own.giveSet(0, self->mF6C, kBlack);
    own.giveSet(2, self->mF70, kBlack);
    const int32_t n = self->items7CNum;
    for (int32_t i = 0; i < n; ++i)
        self->freeItem(i);
    self->eraseItems(0, n);
    self->mFA7 = 0;
}

void Object70BB18::clearColorSet(uint32_t i) {
    LightColorSet& s = setAt(*this, i);
    s.m00 = nullptr;
    s.m14 = 0;
    s.m15 = s.m16 = s.m17 = 1;
    s.m08 = s.m0C = s.m10 = 0.0f;
}

void Object70BB18::releaseEntries() {
    for (int32_t i = 0; i < m90; ++i) {
        Object70BB18Entry* const e = m98[i];
        e->release();
        e->m00 = m9C;
        m9C = e;
    }
    m90 = 0;
}

// 0x0016A910, 0x0016B438
void Object70BB18::turnOff(Object70BB18* self, uint32_t at) {
    if (!self)
        originalFaults(at, "no light singleton: its flag written through null");
    self->mFA8 = 1;
}

// 0x0016B1B8
void Object70BB18::prepareStage(Object70BB18* self) {
    if (!self)
        originalFaults(0x0016B1CC, "no light singleton: written through null");
    self->mF78 = 0;
    // FIX (A): the bytes 0x003CBCDC leaves are the stack's leftovers in the original; ours are 0. No reader of them was found in the ported code.
    uint8_t state[display::kLightingStateBytes] = {};
    display::lightingState(state);   // 0x003CBCDC
    for (uint32_t i = 0; i < kAreaSets; ++i) {
        std::memcpy(self->buffers.lights + 0x278 * i + 4, state, sizeof state);   // 0x00110D44
        self->clearColorSet(i);
    }
    self->mFA8 = 1;
    self->mF74 = nullptr;
    self->releaseEntries();
    self->mF94 = uint8_t(1 - self->mF94);
    sead::Heap* const heap = self->heaps[self->mF94];
    if (!heap)
        originalFaults(0x0016B2AC, "no \"LightHeap\": its vtable read through null");
    heap->freeAll();   // its slot +0x28
    self->mFA8 = 0;
    self->mFA9 = 0;
    self->mFAA = 0;
    self->mF88 = 0.85f;
}

// 0x0016C710
void Object70BB18::dropStage(Object70BB18* self, int32_t keep) {
    if (!self)
        originalFaults(0x0016C720, "no light singleton: its flag written through null");
    self->mFA8 = 1;
    if (keep && self->mF74) {
        const int32_t first = int16_t(uint32_t(uint16_t(self->mF74->m04)) * 6u);
        for (int32_t k = 0; k < 6; ++k)
            self->colorsDAC[k] = setAt(*self, uint32_t(first + k));
        for (int32_t i = 0; i < self->items7CNum;) {
            Object70BB18Item* const item = self->items7C[i];
            if (!item)
                originalFaults(0x0016C810, "no list of lights in its place: its flags read through null");
            item->list.flags &= uint8_t(~1u);
            bool kept = false;
            for (int32_t k = 0; k < 6 && !kept; ++k)
                kept = self->colorsDAC[k].m00 == &item->list;
            if (kept) {
                ++i;
                continue;
            }
            self->freeItem(i);
            self->eraseItems(i, 1);
        }
    } else {
        const int32_t n = self->items7CNum;
        for (int32_t i = 0; i < n; ++i)
            self->freeItem(i);
        self->eraseItems(0, n);
    }
    for (uint32_t i = 0; i < kAreaSets; ++i)
        self->clearColorSet(i);
    for (display::LightCtrl* const light : self->lights)
        display::LightCtrl::fadeOut(light);
    self->releaseEntries();
}

// 0x0016A91C. With no room or no free slot the original writes the numbers through null.
bool Object70BB18::addArea(Object70BB18* self, int32_t area) {
    if (!self)
        originalFaults(0x0016A920, "no light singleton: its entries read through null");
    for (int32_t i = 0; i < self->m90; ++i)
        if (self->m98[i]->m06 == area)
            return false;
    Object70BB18Entry* made = nullptr;
    if (self->m90 < self->m94) {
        made = self->m9C;
        if (made) {
            self->m9C = made->m00;
            made->m00 = nullptr;
            made->make();
        }
        self->m98[self->m90++] = made;
    }
    if (!made)
        originalFaults(0x0016AA08, "no room for an area's lights: their numbers written through null");
    made->m06 = int16_t(area);
    made->m04 = int16_t(uint32_t(area) + 1u);
    return true;
}

// 0x0016B444. It answers 1, which its caller does not use.
void Object70BB18::enterRoom(Object70BB18* self, int32_t room, int32_t area) {
    if (!self)
        originalFaults(0x0016B44C, "no light singleton: written through null");
    self->mF78 = 0;
    self->mFA5 = uint8_t(room);
    self->mF74 = nullptr;
    self->mF74 = self->areaEntry(area, 0x0016B480);
    if (!self->mF74)
        originalFaults(0x0016B4BC, "no lights for the area of the room gone into: read through null");
    const Object00709DF8* const world = Object00709DF8::sInstance;
    const bool darkBattle = self->mF74->m20 && world && uint32_t(world->room.kind - 0x18) <= 2;
    display::RenderSingleton* const render = display::RenderSingleton::sInstance;
    if (!render)
        originalFaults(0x0016B510, "no render singleton: its flags read through null");
    uint8_t& flags = render->m2C18[7];
    flags = darkBattle ? uint8_t(flags | 8) : uint8_t(flags & ~8);
    for (display::LightCtrl* const light : self->lights)
        display::LightCtrl::fadeOut(light);
}

// 0x0053F9B8
int8_t Object0070FB60::part14ByteC0(const Object0070FB60* object) {
    if (!object)
        originalFaults(0x0053F9B8, "no Link object: its +0x14 read through null");
    if (!object->m14)
        originalFaults(0x0053F9C0, "no part at Link's +0x14");
    return static_cast<int8_t>(object->m14->mBC[0xC0 - 0xBC]);
}

namespace display {

// ---- a room's light -------------------------------------------------------------------------------------------------

// 0x00272E30
void AssetSingleton::giveRoomAreas() {
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    Object70BB18* const lights = Object70BB18::sInstance;
    if (!map)
        originalFaults(0x00272E50, "no object at 0x0070C8E0: its stage read through null");
    StageObject* const stage = map->stage;
    if (Object70BB18::addArea(lights, -1))
        giveAreaSets(-1);
    if (!stage)
        originalFaults(0x00272E7C, "no stage: its count of rooms read through null");
    for (int32_t i = 0; i < stage->roomCount; ++i) {
        StageRoom& room = stage->rooms[i];
        int32_t area = -1;
        for (int32_t k = 0; k < poolCount && area < 0; ++k)
            if (pool[k].isFor(room.entry.unique))
                area = k;
        room.m3FC = int8_t(area);
        if (Object70BB18::addArea(lights, area))
            giveAreaSets(area);
    }
}

// 0x00272FA4, up to where it runs on into changeArea.
void AssetSingleton::startAreas() {
    m7CB8 = 0;
    for (int32_t i = 0; i < poolCount; ++i)
        pool[i].m584 = 0;
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    const bool follow = map && map->flagOf(1, 4);
    m7CAC = -1;
    for (int32_t i = 0; i < poolCount; ++i) {
        SwitchSceneEnv& env = pool[i];
        const bool waits = env.m578 >= 0;
        const bool forRoom = env.kind >= 3 || !waits;
        if (forRoom && !env.isFor(m7CB0))
            continue;
        if (waits) {
            const bool flag = map && map->flagOf(env.m576, uint8_t(env.m578));
            if (!follow || int8_t(env.m579) != int32_t(flag))
                continue;
            env.m584 = 1;
        }
        if (!forRoom) {
            m7CAC = i;
            break;
        }
        if (m7CAC >= 0) {
            const SwitchSceneEnv& best = environmentAt(m7CAC);
            if (env.m578 < best.m578 || (env.m578 == best.m578 && env.m576 <= best.m576))
                continue;
        }
        m7CAC = i;
    }
    if (m7CAC >= 0 && m7CB8 < m7CBC)
        m7CC4[m7CB8++] = int16_t(m7CAC);
}

// 0x002724E0
void AssetSingleton::enterRoom(AssetSingleton* self, int16_t unique, int32_t number) {
    if (!self)
        originalFaults(0x002724F0, "no asset singleton: the room gone into written through null");
    self->m7CB0 = unique;
    self->m7CB2 = int16_t(number);
    self->giveRoomAreas();
    self->startAreas();
    self->changeArea(0);
    if (StageRoom* const room = Object0070C8E0::sInstance->stageRoom())
        room->m3FC = int8_t(self->m7CAC);
    Object70BB18::enterRoom(Object70BB18::sInstance, number, self->m7CAC);
    self->changeLightPlaces();
    self->changeColors();
    self->changePostEffect();
    self->changeEffect();
}

// 0x0026FB30
void LightCtrl::fadeOut(LightCtrl* self) {
    if (!self)
        originalFaults(0x0026FB30, "no light: its effect read through null");
    if (int8_t(self->m08) > 0 && (self->state.current == 1 || self->state.current == 2))
        self->state.changeState(3);   // 0x00660BA4
}

// ---- the fogs -------------------------------------------------------------------------------------------------------

namespace {

constexpr float kLowest = -3.40282347e+38f;   // 0x0070B9F0, as the static initializer 0x005A1414 leaves it

}  // namespace

float EnvironmentSource::floatAt(uint32_t off) const {
    float v;
    std::memcpy(&v, bytes + off, sizeof v);
    return v;
}

void EnvironmentSource::setFloat(uint32_t off, float value) { std::memcpy(bytes + off, &value, sizeof value); }

// 0x00504AEC
Entry50450C::Entry50450C()
    : resource(nullptr), source(nullptr), m10(kLowest), m14(0.0f), m70(0), m7C(0), m80(0xFFFF), m84(0x1.0001p-16f), m88(0), m89(1), m8A(1) {
    static const float kEye[3] = {0.0f, 0.0f, 10.0f}, kUp[3] = {0.0f, 1.0f, 0.0f};
    for (int i = 0; i < 3; ++i) {
        camera.eye[i] = kEye[i];
        camera.target[i] = 0.0f;
        camera.up[i] = kUp[i];
    }
}

// 0x005044B8
void Holder50450C::clear(Holder50450C* self) {
    if (!self)
        originalFaults(0x005044C0, "no camera holder: its entries read through null");
    for (int32_t i = 0; i < self->entries.ptrNum; ++i) {
        void* const e = self->entries.ptrs[i];
        self->entries.freeHead = new (e) sead::ObjArray<Entry50450C>::FreeSlot{self->entries.freeHead};
    }
    self->entries.ptrNum = 0;
    self->m658 = nullptr;
}

// 0x0050419C
bool Holder50450C::useFog(Holder50450C* self, uint32_t number, const sead::SafeString& name) {
    if (!self)
        originalFaults(0x005041B0, "no camera holder: its entries read through null");
    auto& all = self->entries;
    for (int32_t i = 0; i < all.ptrNum; ++i) {
        Entry50450C* const e = static_cast<Entry50450C*>(all.ptrs[i]);
        if (!e)
            originalFaults(0x005041DC, "no fog in its place: its file read through null");
        if (!e->resource)
            originalFaults(0x005041E0, "a fog with no file: the file's name read through null");
        e->resource->name.assureTermination();
        if (sameText(e->resource->name.cstr(), name.cstr()) && e->m70 == number) {
            self->m658 = e;
            return true;
        }
    }
    BchResource* const file = loadFile("World/Environment/Fog", name);
    if (!file)
        return false;
    void* slot = nullptr;
    if (all.ptrNum < all.ptrNumMax) {
        slot = all.freeHead;
        if (slot)
            all.freeHead = all.freeHead->next;
        all.ptrs[all.ptrNum++] = slot;
    }
    if (!slot)
        originalFaults(0x00504404, "no room for a fog: written through null");
    Entry50450C* const e = new (slot) Entry50450C;
    all.ptrs[all.ptrNum - 1] = e;
    e->resource = file;
    if (!file->h3d)
        originalFaults(0x00504410, "a fog's file not prepared: its contents read through null");
    const H3dResource& h = *file->h3d;
    const BchTarget record = bchTarget(h, bchEntryAt(h, 0x54, 0, 0x00504414), 0x00504418);
    bchBytes(h, record.ref, EnvironmentSource::kBytes, 0x00504428);
    e->source = reinterpret_cast<EnvironmentSource*>(record.host);
    e->m70 = uint8_t(number);
    e->m88 = 1;
    e->m74 = e->m78 = e->source->floatAt(0x38);
    e->m80 = 0;
    e->m84 = 0.0f;
    e->m7C = 0;
    e->m08 = e->source->floatAt(0x30);
    e->m0C = e->source->floatAt(0x34);
    e->m14 = kLowest;
    self->m658 = e;
    return true;
}

// ---- the post effects -----------------------------------------------------------------------------------------------

namespace {

// Inline in both below: the filters the holder's heap has forgotten, the heap emptied.
void emptyFilters(PostEffectHolder* self, uint32_t noHolderAt, uint32_t noHeapAt) {
    if (!self)
        originalFaults(noHolderAt, "no post effects' holder: its heap read through null");
    if (!self->heap)
        originalFaults(noHeapAt, "no post effects' heap: its vtable read through null");
    self->heap->freeAll();   // its slot +0x28
    self->m14 = nullptr;
    self->m18 = nullptr;
    self->m1C = nullptr;
}

}  // namespace

// 0x002700A8
void PostEffectHolder::dropKind(PostEffectHolder* self) {
    emptyFilters(self, 0x002700B0, 0x002700B4);
    PostEffectFilter& f = *self->filter;
    self->m5D = f.m35 || self->m5C ? 1 : 0;
    f.m10 = int32_t(uint32_t(f.m10) & 0x00FFFFFFu);
    f.m1C = 1;
    f.m20 = 1.0f;
    f.m18 = 0;
    f.m34 = 1;
}

// 0x00270114
void PostEffectHolder::prepareKind(PostEffectHolder* self) {
    emptyFilters(self, 0x0027011C, 0x00270120);
    self->m20 = nullptr;
    if (Demo::sInstance && object00709DF8Is8Or26()) {   // 0x0070A210, 0x004B083C
        self->fadeOut();                                 // 0x00270954
    } else if (self->m5D && Object0070FB60::sInstance && Object0070FB60::part14ByteC0(Object0070FB60::sInstance)) {
        self->fadeOthers(1);   // 0x002707A4
        PostEffectFilter& f = *self->filter;
        uint32_t word = 0;
        for (int i = 0; i < 4; ++i)
            word |= uint32_t(f.color[i]) << (8 * i);
        f.m10 = int32_t(word);
        f.m1C = 1;
        f.m20 = 1.0f;
        f.m18 = 0;
        f.m34 = 1;
    }
    self->m5D = 0;
}

// ---- the environments -----------------------------------------------------------------------------------------------

// 0x00271494
void AssetSingleton::setUpLights() { Object70BB18::setUp(Object70BB18::sInstance); }

// 0x002722F8
void AssetSingleton::prepareKind(const Room& room) {
    Object70BB18::turnOff(Object70BB18::sInstance, 0x0016B43C);   // 0x0016B438
    poolCount = 0;
    switchCount = 0;
    for (SceneEnv*& e : inUse)
        e = nullptr;
    sead::FixedSafeString<64> name;
    name.copy(rowOf(room).name, -1);
    // The digits at its end taken off (sead's rstrip, inline).
    for (int32_t i = sead::SafeString(name.buffer).calcLength() - 1; i >= 0; --i) {
        if (name.buffer[i] < '0' || name.buffer[i] > '9')
            break;
        name.buffer[i] = '\0';
    }
    readEnvironment(1, name.cstr());   // 0x002715F8
    const EngineSingleton* const engine = EngineSingleton::sInstance;
    if (!engine)
        originalFaults(0x00272450, "no engine singleton: its mode read through null");
    if (engine->m25 != 2 || room.kind != 0) {
        name.append(sead::SafeString("_SW"), -1);        // 0x00689928
        readSwitchEnvironments(1, name.cstr());   // 0x00271968
    }
    m7CB2 = -1;
    m7CB0 = -1;
    PostEffectHolder::prepareKind(PostEffectHolder::sInstance);
}

// 0x0027170C
void AssetSingleton::prepareStage(const Room& room) {
    m7CB4 = 1;
    // The kind's own switches stay; those of the stage before are dropped.
    int32_t kept = 0;
    for (int32_t i = 0; i < switchCount; ++i) {
        switches[i].m584 = 0;
        if (switches[i].kind >= 2)
            break;
        ++kept;
    }
    if (kept <= switchCapacity)
        switchCount = kept;
    const MapRow& row = rowOf(room);
    sead::FixedSafeString<64> name;
    name.copy(row.name, -1);
    name.append(sead::SafeString("_SW"), -1);
    readEnvironment(2, row.name);
    readSwitchEnvironments(2, name.cstr());
    readSwitchEnvironments(3, name.cstr());
    Object70BB18::prepareStage(Object70BB18::sInstance);
    m7CB8 = 0;
    poolCount = 0;
    for (int i = 0; i < 3; ++i)
        inUse[i] = environments[i];
    makeAreas(row.name);
    Holder50450C::clear(Holder50450C::sInstance);   // 0x005044B8
    for (uint32_t k = 0; k < 2; ++k) {
        for (int e = 2; e >= 0; --e) {
            if (!inUse[e])
                originalFaults(0x002718E8, "no environment of a kind: its fog's name read through null");
            const char* const fog = inUse[e]->fogs[k].cstr();
            if (fog[0] && Holder50450C::useFog(Holder50450C::sInstance, k, sead::SafeString(fog)))   // 0x0050419C
                break;
        }
    }
}

// 0x002714A4
void AssetSingleton::makeAreas(const sead::SafeString& name) {
    const ByamlIter root(sceneEnv->data, sceneEnv->dataSize);
    ByamlIter list;
    if (root.tryGetIterByKey(&list, name.cstr())) {
        ByamlIter entry;
        for (int32_t i = 0; list.tryGetIterByIndex(&entry, i); ++i) {
            int32_t v;
            if (entry.tryGetIntByKey(&v, "obj"))
                areaEnvironment(name, nullptr)->read(entry);
        }
    }
    copySwitches();
    Object70BB18* const lights = Object70BB18::sInstance;
    for (int32_t area = -1; area < poolCount; ++area) {
        Object70BB18::addArea(lights, area);   // 0x0016A91C
        giveAreaSets(area);                    // 0x00270E38
    }
}

// 0x00272128
SwitchSceneEnv* AssetSingleton::areaEnvironment(const sead::SafeString& name, const SwitchSceneEnv* like) {
    if (like) {
        const auto has = [like](int16_t number) {
            for (int32_t k = 0; k < like->count; ++k)
                if (like->numbers[k] == number)
                    return true;
            return false;
        };
        for (int32_t i = 0; i < poolCount; ++i) {
            SwitchSceneEnv& e = pool[i];
            if (e.kind != like->kind || e.m578 != like->m578 || e.m576 != like->m576 || e.count != like->count)
                continue;
            int32_t k = 0;
            while (k < e.count && has(e.numbers[k]))
                ++k;
            if (k >= e.count)
                return &e;
        }
    }
    if (poolCount >= poolCapacity)
        originalFaults(0x002722AC, "the areas' environments are full: the next one's vtable is read through null");
    SwitchSceneEnv& e = pool[poolCount++];
    e.reset();
    e.kind = 3;
    e.kindSet = true;
    e.name.copy(name, -1);
    e.m582 = uint16_t(poolCount - 1);
    return &e;
}

// 0x002725D8
void AssetSingleton::copySwitches() {
    for (int32_t i = 0; i < switchCount; ++i) {
        const SwitchSceneEnv& from = switches[i];
        SwitchSceneEnv& to = *areaEnvironment(sead::SafeString(from.name.cstr()), &from);
        to.name.copy(from.name.cstr());
        for (int k = 0; k < 3; ++k)
            to.characters[k].copy(from.characters[k].cstr());
        for (int k = 0; k < 3; ++k)
            to.backgrounds[k].copy(from.backgrounds[k].cstr());
        for (int k = 0; k < 2; ++k)
            to.fogs[k].copy(from.fogs[k].cstr());
        to.colorSet.copy(from.colorSet.cstr());
        std::memcpy(to.ambient, from.ambient, sizeof to.ambient);
        std::memcpy(to.fixed, from.fixed, sizeof to.fixed);
        for (int k = 0; k < 4; ++k)
            for (int32_t c = 0; c < to.colors.counts[k]; ++c)
                to.colors.list(k)[c] = from.colors.list(k)[c];
        to.postEffect.copy(from.postEffect.cstr());
        std::memcpy(to.postEffectColor, from.postEffectColor, sizeof to.postEffectColor);
        to.postEffectFlags = from.postEffectFlags;
        to.fixedFlags = from.fixedFlags;
        to.m57C = from.m57C;
        to.follow = from.follow;
        std::memcpy(to.effect, from.effect, sizeof to.effect);
        to.m574 = from.m574;
        to.m579 = from.m579;
        to.m578 = from.m578;
        to.m576 = from.m576;
        to.changed = from.changed;
        to.m57E = from.m57E;
        to.kind = from.kind;
        to.envName.copy(from.envName.cstr());
        to.m57F = from.m57F;
        for (int32_t k = 0; k < from.count; ++k)
            to.numbers[k] = from.numbers[k];
        if (from.count <= to.capacity)
            to.count = from.count;
        to.m584 = 0;   // and +0x582, its place in the pool, as it was
    }
}

// 0x00271360
void AssetSingleton::dropKind() {
    switchCount = 0;
    poolCount = 0;
    Object70BB18::turnOff(Object70BB18::sInstance, 0x0016A914);   // 0x0016A910
    PostEffectHolder::dropKind(PostEffectHolder::sInstance);
}

// 0x002738C0
void AssetSingleton::dropStage(int32_t keep) {
    Object70BB18::dropStage(Object70BB18::sInstance, keep);
    Holder50450C::clear(Holder50450C::sInstance);
    poolCount = 0;
}

}  // namespace display
}  // namespace albw
