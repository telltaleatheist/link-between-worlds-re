// Link's models and motions (link_models.h), decompiled by hand. docs/link-models.md.
#include "game/player/link_models.h"

#include <new>

#include "game/actor/actor_profile.h"
#include "game/app/resource_root.h"
#include "game/common/actors.h"
#include "game/common/byaml_iter.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/graphics/bch_animation.h"
#include "game/graphics/holder_2c3034.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_mgr.h"
#include "game/player/effect_slots.h"
#include "game/player/flat_link.h"
#include "game/player/hit_receiver.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"
#include "game/player/player.h"
#include "game/player/player_model.h"
#include "game/player/state_machine.h"

namespace albw {

using display::BchModel;
using display::BchResource;

namespace {

// FIX (A), here and at each originalFaults below: a read or a write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something Link's models need is not there: used through null");
    return *object;
}

constexpr uint32_t kLink = 0x20;   // the word at 0x006930E0: his actor kind

BchModel* named(const sead::LoadedResource* file, const char* name) {
    const auto* const r = static_cast<const BchResource*>(file);
    return findModel(there(r, 0x0053340C), sead::SafeString(name));   // 0x00533400
}

// The file's first model, or null; `at` is where the file is read.
BchModel* first(const sead::LoadedResource* file, uint32_t at) {
    const auto& r = there(static_cast<const BchResource*>(file), at);
    return r.models.ptrNum != 0 ? static_cast<BchModel*>(r.models.ptrs[0]) : nullptr;
}

// Link's models that are one file's first.
struct FirstModel {
    uint8_t slot;
    uint8_t file;   // of his profile's
    uint32_t at;
};
constexpr FirstModel kFirstModels[] = {
    {2, 8, 0x00346774},   {3, 2, 0x00346794},   {4, 3, 0x003467B4},   {5, 4, 0x003467D4},   {6, 5, 0x003467F4},
    {13, 6, 0x00346814},  {14, 7, 0x00346834},  {20, 9, 0x00346854},  {21, 10, 0x00346874}, {22, 11, 0x00346894},
    {23, 12, 0x003468B4}, {24, 13, 0x003468D4}, {27, 15, 0x00346948}, {28, 16, 0x00346968}, {29, 17, 0x003469C0},
    {30, 18, 0x003469E0}, {31, 20, 0x00346A00},
};
constexpr uint32_t kSharedTextures = 19;   // the file of his profile's that the items' models take textures from

// The items whose models are read as Link has them.
struct Item {
    uint8_t number;   // the Player's
    uint8_t slot;     // the model's
    uint32_t at;      // where its file is read; 0 for the one whose model is looked for by its name
};
constexpr Item kItems[kLinkItems] = {
    {4, 11, 0x00346388},  // the arrow
    {3, 17, 0x003463A4},  // the boomerang
    {4, 10, 0x003463C0},  // the bow
    {6, 12, 0x003463DC},  // the hammer
    {0xB, 16, 0},         // the hookshot
    {8, 7, 0x0034641C},   // the fire rod
    {7, 8, 0x00346438},   // the sand rod
    {9, 9, 0x00346454},   // the ice rod
    {0xA, 15, 0x00346470},   // the tornado rod
    {0xC, 18, 0x003464D4},   // the lamp
    {0xD, 19, 0x003464F0},   // the net
};
constexpr int32_t kItem1F = 0x1F;

// "<folder><name>.bch" of the "World" archive, read into `heap`.
struct File {
    File(const char* folder, const char* name, sead::Heap* heap) {
        path.copy(sead::SafeString(folder));
        path.append(sead::SafeString(name), -1);     // 0x00689928
        path.append(sead::SafeString(".bch"), -1);
        arg = display::RenderMgr::loadArg(sead::SafeString(path.cstr()));
        arg.arg.b35 = 0xFF;
        arg.heap = heap;
        arg.m4C = 0;
    }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    BchResource* load() { return static_cast<BchResource*>(display::RenderMgr::load(display::RenderMgr::sInstance, arg)); }

    sead::FixedSafeString<256> path;
    display::RenderMgr::LoadArg arg;
};

bool isRoom(const Room& room, int8_t kind, int32_t number) { return room.kind == kind && room.number == number; }

}  // namespace

// --- the object that holds them ---

// 0x005183CC
void Object00711010::createInstance(sead::Heap* heap) {
    if (sInstance)
        return;
    void* const block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Object00711010));   // 0x0010CEE0
    if (!block) {
        sSingletonDisposer_ = nullptr;
        return;
    }
    auto* const made = new (block) Object00711010(heap, sead::Heap::address3ds(block));
    sSingletonDisposer_ = &made->singletonDisposer;
    void* const models = sead::allocFromCurrentHeap(LinkModels::k3dsSize, sizeof(LinkModels));   // 0x0010BAB4
    made->models = models ? new (models) LinkModels(sead::Heap::address3ds(models)) : nullptr;
    sInstance = made;
}

void Object00711010::deleteSingleton_() { sInstance = nullptr; }

// --- the models and the motions ---

// 0x00346538
LinkModels::LinkModels(uint32_t address3ds) : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds) {
    for (int32_t i = 0; i < kLinkItems; ++i) {
        itemLevels[i] = 6;
        itemFiles[i] = nullptr;
    }
    const ActorProfile& link = *actorProfile(kLink);   // 0x0019B04C
    models[0] = named(link.models[0], "Link_model");
    seconds[0] = named(link.models[0], "Link_model_sl");
    for (int32_t n = 0; n < kLinkMotions; ++n) {
        if (ofStage(n, nullptr))
            continue;
        motions[n] = findAnimation(static_cast<const BchResource*>(link.models[1]), motionName(n), 0);
        display::BchAnimation::rebind(motions[n], models[0]);
        display::BchAnimation::rebind(motions[n], seconds[0]);
    }
    for (const FirstModel& m : kFirstModels)
        models[m.slot] = first(link.models[m.file], m.at);
    models[25] = named(link.models[14], "FinR");
    models[26] = named(link.models[14], "FinL");

    sead::ResourceLoadArg arg;
    arg.path = sead::SafeString("Byaml/GetItem.byaml");
    arg.archiveName = sead::SafeString("World");
    arg.b36 = 10;
    arg.b37 = 1;
    arg.b38 = 1;
    sead::NamedResource& file = there(there(ResourceRoot::sInstance, 0x001E206C).load(arg), 0x00346AA8);   // 0x001E1EDC
    m3D0 = file.data;
    getItems = game_new<GetItemTable>(m3D0, file.dataSize);
    if (sead::ResourceMgr::sInstance)
        file.destroy();   // 0x0048BB30
}

// 0x00345C54
bool LinkModels::ofStage(int32_t n, const Room* room) {
    if (n < kFirstStageMotion || n >= kLinkMotions)
        return false;
    if (!room)
        return true;
    const auto in = [room](int8_t kind, int32_t number) { return isRoom(*room, kind, number); };
    switch (n) {
    case 0x97: case 0x98: case 0x99: case 0x9A:
        return in(1, 0x25);
    case 0x9B: case 0x9C:
        return in(0, 0x21);
    case 0x9D:
        return in(0, 6) || in(0, 0x1A);
    case 0x9E: case 0x9F: case 0xA0: case 0xA1: case 0xA2:
        return in(2, 0) || in(3, 3);
    case 0xA3: case 0xA4: case 0xAF:
        return in(5, 9);
    case 0xA5: case 0xA6:
        return in(9, 2) || in(0, 0x13) || in(1, 0xF);
    case 0xA7:
        return in(2, 0x12) || in(0, 0xA);
    case 0xA8: case 0xA9:
        return in(2, 0);
    case 0xAA:
        return in(0, 0x28) || in(0, 0x2B);
    case 0xAB:
        return in(4, 0xE);
    case 0xAC:
        return in(0, 0x1A);
    default:   // 0xAD and 0xAE
        return in(2, 0xB);
    }
}

// 0x0028E064
sead::SafeString LinkModels::motionName(int32_t n) {
    return sead::SafeString(static_cast<uint32_t>(n) < static_cast<uint32_t>(kLinkMotions) ? gameTables().linkMotionNames[n] : "???");
}

// 0x003459C8
bool LinkModels::readStageMotions() {
    sead::Heap* const heap = there(ResourceRoot::sInstance, 0x001E1E90).emptyLinkAnm2();
    const Room& room = there(Object00709DF8::sInstance, 0x00345CD4).room;
    bool any = false;
    for (int32_t n = kFirstStageMotion; n < kLinkMotions; ++n) {
        if (!ofStage(n, &room)) {
            motions[n] = nullptr;
            continue;
        }
        const sead::SafeString name = motionName(n);
        motions[n] = findAnimation(File("LinkAnm2/", name.cstr(), heap).load(), name, 0);
        display::BchAnimation::rebind(motions[n], models[0]);
        display::BchAnimation::rebind(motions[n], seconds[0]);
        any = true;
    }
    return any;
}

// 0x00345F20
bool LinkModels::readItems() {
    const auto levelOf = [](int32_t item) { return Object0070FB60::itemLevel(Object0070FB60::sInstance, item); };
    bool changed = false;
    for (int32_t i = 0; i < kLinkItems; ++i) {
        const int32_t level = levelOf(kItems[i].number);
        changed = changed || level != itemLevels[i];
        itemLevels[i] = level;
    }
    const int32_t less = static_cast<int32_t>(static_cast<uint32_t>(levelOf(kItem1F)) - 2u);
    const int8_t of1F = static_cast<int8_t>(less < 0 ? 0 : less);
    if (m430 != of1F)
        m430 = of1F;
    else if (!changed)
        return false;

    sead::Heap* const heap = there(ResourceRoot::sInstance, 0x001E1EB4).emptyPlayerItem();
    display::gModelFallback = static_cast<BchResource*>(actorProfile(kLink)->models[kSharedTextures]);
    for (int32_t i = 0; i < kLinkItems; ++i) {
        const Item& item = kItems[i];
        int32_t level = levelOf(item.number);
        if (level == 0)
            level = 2;
        // A quality past an item's own four reaches the next one's names, as the original's does. FIX (A): past them all ours stops.
        const int64_t name = 4 * i + int64_t(level) - 1;
        if (name < 0 || name >= 4 * kLinkItems)
            originalFaults(0x006899B0, "a quality no item has: what lies past the names of its files is read as one");
        File file("PlayerItem/", gameTables().linkItemFiles[name / 4][name % 4], heap);
        file.arg.device = ResourceRoot::sInstance->findDevice(sead::SafeString(file.path.cstr()), -1);
        BchResource* const loaded = file.load();
        models[item.slot] = item.at ? first(loaded, item.at) : named(loaded, "Shooter");
        itemFiles[i] = loaded;
    }
    display::gModelFallback = nullptr;
    return true;
}

// 0x003A56A8, each row made empty first (0x003A55E8)
GetItemTable::GetItemTable(const uint8_t* file, uint32_t size) {
    const ByamlIter top(file, size);
    if (top.getSize() != kRows)
        return;
    for (int32_t i = 0; i < kRows; ++i) {
        ByamlIter in;
        const char* key = nullptr;
        if (!top.tryGetIterByIndex(&in, i) || !in.tryGetStringByIndex(&key, 0))
            continue;
        GetItemRow& row = rows[i];
        in.tryGetFloatByIndex(&row.mC8, 2);
        for (int32_t k = 0; k < 6; ++k)
            in.tryGetFloatByIndex(&row.mB0[k], 3 + k);
        for (int32_t k = 0; k < 3; ++k)
            in.tryGetFloatByIndex(&row.mCC[k], 9 + k);
        for (int32_t k = 0; k < 3; ++k)
            in.tryGetIntByIndex(&row.mD8[k], 15 + k);
        const auto text = [&in](sead::FixedSafeString<32>& out, int32_t k) {
            const char* from = nullptr;
            if (in.tryGetStringByIndex(&from, k))
                out.append(sead::SafeString(from), -1);   // 0x00689928
        };
        text(row.m2C, 12);
        text(row.m58, 13);
        text(row.m84, 14);
        text(row.m00, 1);
        in.tryGetIntByIndex(&row.mE4, 18);
        int32_t what = 0;
        in.tryGetIntByIndex(&what, 19);
        if (what >= 0 && what <= 3)
            row.mE8 = static_cast<uint8_t>(what);
    }
}

// --- a stage made ready ---

// 0x001DCD9C
void Object00711010::makeModels(Object00711010* self) { player::Player::makeModels(there(self, 0x001DCD9C).m14); }

// 0x001DCDA4
void player::Player::makeModels(Player* self) {
    LinkModels& models = there(there(Object00711010::sInstance, 0x001DCDB4).models, 0x001DCDB8);
    const bool again = models.readItems();   // slot +0x08
    Player& player = there(self, 0x001DCDD0);
    player.m6BE = again;
    if (again)
        for (EffectSlot* const slot : player.m630)
            there(slot, 0x001DCDE0).clear();   // slot +0x0C
    PlayerPart604::readFlat(player.m604, again);
    if (models.readStageMotions()) {
        there(player.model, 0x0028D800).upper.takeMotions();
        player.model->lower.takeMotions();
    }
    there(player.m614, 0x002914B4).takeStage();
}

// 0x00341290
void player::PlayerPart604::readFlat(PlayerPart604* self, bool again) {
    if (again) {
        sead::Heap* const heap = there(ResourceRoot::sInstance, 0x001E1ED4).m1950.heap;   // 0x001E1ECC
        const sead::ScopedCurrentHeapSetter current(heap);
        PlayerPart604& his = there(self, 0x003412CC);
        display::FollowingView::clearInstances(his.picture);
        FlatLink& flat = there(his.m28, 0x003412DC);
        flat.picture = his.picture;
        flat.readBody(there(there(Object00711010::sInstance, 0x003412EC).models, 0x003412F8).m430, heap);
    }
    there(there(self, 0x00341310).m28, 0x002D3050).readStageBody();
}

// --- a new kind of place ---

// 0x005183A4
void Object00711010::prepareKind(Object00711010* self) {
    display::ModelInstance::sShadowMode = 1;
    player::Player::prepareKind(there(self, 0x005183B4).m14);
    display::ModelInstance::sShadowMode = -1;
}

// 0x001DBD7C
void player::Player::prepareKind(Player* self) {
    Player& player = there(self, 0x001DBD84);
    if (object00709DF8Is8Or26())   // 0x0028F7C8, with 0x004B083C
        there(player.m614, 0x0028F7DC).mBC[0xC0 - 0xBC] = 0;
    const Room& room = there(Object00709DF8::sInstance, 0x001DBD94).room;
    player.part40C.prepareKind(room.kind == 7 || room.kind == 0x25);
    there(player.m608, 0x003619FC).prepareKind();
    if (player.effects.m20)   // 0x003521A8
        player.effects.m20->room = room.kind;
}

// 0x002557A0
void player::PlayerItems::prepareKind(bool own) {
    m24 = 0;
    m25 = 0;
    m20 = own;
    if (const Object00709DF8* const world = Object00709DF8::sInstance) {
        const uint32_t kind = static_cast<uint32_t>(static_cast<int32_t>(world->room.kind));
        if (kind < 0x40) {
            m24 = m10C[kind];
            m25 = m14C[kind];
        }
    }
    if (!own)
        return;
    for (int32_t i = 0; i < 5; ++i)
        m04[i] = mDC[i];
    m18 = static_cast<uint32_t>(m28[0x11]);
    m1C = there(m00, 0x0052EB54).slotWith(0x11);
}

// 0x0052EB40
int8_t player::Player::slotWith(int8_t item) const {
    for (int8_t i = 0; i < 3; ++i)
        if (m694[i].m05 == item)
            return i;
    return -1;
}

// 0x0055696C
int32_t Object0070FB60::itemLevel(const Object0070FB60* object, int32_t item) {
    return there(there(object, 0x0055696C).m10, 0x0055697C).part40C.m28[item];
}

// 0x00537C00
uint32_t Object0070FB60::bottleContents(const Object0070FB60* object, uint32_t n) {
    const player::PlayerItems& items = there(there(object, 0x00537C00).m10, 0x00537C24).part40C;
    return n <= 4 && items.m28[n + 0x12] != 0 ? items.mDC[n] : 0xE;
}

}  // namespace albw
