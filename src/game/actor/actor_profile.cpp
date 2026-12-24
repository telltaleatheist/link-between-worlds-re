// The actors' profiles (actor_profile.h), decompiled by hand.
#include "game/actor/actor_profile.h"

#include "game/actor/area_change_clip.h"
#include "game/app/resource_root.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/graphics/render_mgr.h"
#include "game/player/player.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/safe_string.h"
#include "game/sdk/ctr_host.h"

namespace albw {

namespace {

const char kNoPath[] = "";        // 0x006C57E0
const char kWorld[] = "World";    // 0x0019B398
const char kActor[] = "Actor/";   // 0x0019B3A4
const char kBch[] = ".bch";       // 0x0019B3AC

// The makers that are ported: a line a kind, by its number, the least first.
struct Maker {
    uint32_t kind;
    Actor* (*make)(const Placement& record);
};
constexpr Maker kMakers[] = {
    {32, player::Player::make},    // PlayerObject
    {358, AreaLoad::make},         // AreaLoad
    {360, AreaChangeClip::make},   // AreaChangeClip
};

// The 640 profiles, one per id, as the static initializers make them (0x0019B51C): each its id, the size of its model, its models none, and
// its maker for the kinds that are ported.
struct ProfileTable {
    ProfileTable() {
        for (uint32_t i = 0; i < kActorIds; ++i) {
            profiles[i].id = i;
            profiles[i].modelSize = actorModelSize(i);
        }
        for (const Maker& m : kMakers)
            profiles[m.kind].make = m.make;
    }
    ActorProfile profiles[kActorIds];
};

ProfileTable& table() {
    static ProfileTable t;
    return t;
}

}  // namespace

// 0x0019B04C
ActorProfile* actorProfile(uint32_t id) { return &table().profiles[id < kActorIds ? id : 0]; }

const ActorReaction* actorReaction(const ActorProfile& profile, uint32_t index) {
    return index < 4 ? &profile.reactions[index] : nullptr;
}

const char* actorName(const ActorProfile& profile) { return gameTables().actorNames[profile.id < kActorIds ? profile.id : 0]; }

// 0x0019B064
void loadActorModels(ActorProfile& profile, bool anyDevice, sead::Heap* heap) {
    const GameTables& t = gameTables();
    const uint32_t id = profile.id;
    const uint32_t count = id < kActorIds ? t.actorModelCounts[id] : 0;   // 0x002E01AC (0x002E0150's names with it)
    if (count == 0)
        return;
    display::RenderMgr::LoadArg a;
    a.arg.path = sead::SafeString(kNoPath);
    a.arg.alignment = 0x20;
    a.arg.archiveName = sead::SafeString(kWorld);
    a.arg.b34 = 7;
    const int8_t group = t.actorGroups[id];   // 0x002E0168
    a.arg.b35 = group == 0 ? 2 : 4;
    if (anyDevice)
        a.arg.b35 = 0xFF;
    a.arg.b36 = 0;
    a.arg.b37 = 0;
    a.arg.b38 = 0;
    a.heap = heap;
    a.m4C = 1;
    for (uint32_t i = 0; i < count; ++i) {
        if (profile.models[i])
            continue;
        sead::FixedSafeString<256> path;
        path.copy(sead::SafeString(kActor));
        path.append(sead::SafeString(t.actorModelNames[t.actorModelFirst[id] + i]));
        path.append(sead::SafeString(kBch));
        a.name = sead::SafeString(path.cstr());
        a.device = nullptr;
        if (int8_t(a.arg.b35) != -1) {
            if (!ResourceRoot::sInstance)
                originalFaults(0x001E2494, "no resource root: its boot record is read through null");
            a.device = ResourceRoot::sInstance->findDevice(sead::SafeString(path.cstr()), int8_t(a.arg.b35));
        }
        profile.models[i] = display::RenderMgr::load(display::RenderMgr::sInstance, a);
    }
}

// 0x002610A0. The time the loads take is measured and not used: the tick before (0x0010DA24) and the span after
// (0x005808BC, the tick again through svc 0x28).
void loadActorGroup(int32_t group) {
    const GameTables& t = gameTables();
    const uint64_t start = nn::os::GetSystemTick();
    for (uint32_t id = 0; id < kActorIds; ++id)
        if (t.actorGroups[id] == group)   // 0x002E0168
            if (ActorProfile* const p = actorProfile(id))
                loadActorModels(*p, false, nullptr);
    static_cast<void>(nn::os::GetSystemTick() - start);
}

// 0x0026110C
void dropActorGroup(int32_t group) {
    if (group == 0)
        return;
    for (uint32_t id = 0; id < kActorIds; ++id)
        if (gameTables().actorGroups[id] == group)   // 0x002E0168
            if (ActorProfile* const p = actorProfile(id))
                for (sead::LoadedResource*& model : p->models)
                    model = nullptr;
}

}  // namespace albw
