// What an actor's own file says ("<name>.byaml" of Archive/ActorProfile.szs), put in its profile, decompiled by hand.
// docs/stages.md, "The player's profiles".
#include <cstddef>
#include <cstring>
#include <iterator>

#include "game/actor/actor_profile.h"
#include "game/common/byaml_iter.h"

namespace albw {

namespace {

// The names a file's texts are looked up in, each list in the order of its numbers.
const char* const kDrops[] = {   // 0x0072AB94
    "Empty",     "Normal_Low", "Normal",    "Normal_High", "Rupee_Low",     "Rupee",       "Rupee_High", "Heart",       "Rupee_1",
    "Rupee_5",   "Rupee_20",   "Rupee_50",  "Rupee_100",   "Rupee_300",     "Fairy",       "Magic",      "Bee",         "Grass",
    "MediumSoldier", "LiverPurple", "LiverBlue", "LiverYellow", "Rare",     "Grass_Giri_Light", "Grass_Giri_Dark"};
const char* const kWeapons[kHitWeapons] = {   // 0x00734F8C
    "Object",   "FirePillar", "IcePillar", "Magic",   "Shield",    "Sword",     "SwordBeam", "Arrow",  "Hammer",
    "Hookshot", "Boomerang",  "Tornade",   "ShockWave", "Kandelaar", "Insectnet", "Bomb",    "Bomber", "Body"};
const char* const kTargetLists[] = {   // 0x0073075C
    "Unknown",    "MapObj",      "Enemy",        "EnemyItem",    "Npc",        "Object",   "Tag",           "Area",
    "PlayerBody", "PlayerSword", "PlayerHammer", "PlayerShield", "PlayerItem", "DoAction", "PlayerFlatBody"};
const char* const kDamages[] = {   // 0x007306DC
    "Normal", "Middle", "Big", "Boyoyon", "Boyoyon2", "Piyori", "BiriBiri", "FireDamage", "FireDamageBig", "IceDamage"};
const char* const kElements[] = {"Normal", "Fire", "Sand", "Ice"};   // 0x00730734
const char* const kPeople[] = {   // 0x0076EDC8
    "ShopManItem",       "ShopManItemUra",      "ItemHusband",       "ShopManFortune",     "ShopManFortuneUra",
    "NPCOctorok",        "MiddleMan",           "DressWoman",        "OldLady",            "KakarikoBoy",
    "NpcGameStadiumBoy", "MobWoman",            "MiddleLady",        "KakarikoGirl",       "NpcGameStadiumGirl",
    "Dwarf",             "DwarfUra",            "BlacksmithWife",    "BlacksmithWifeUra",  "Blacksmith",
    "BlacksmithUra",     "OldLadyUra",          "MaskPriest",        "MaskWoman",          "GuardMan",
    "MaskMan",           "NpcGameGiriGiriUra",  "NpcGameGiriGiri",   "NpcGameTower",       "GossipMan",
    "MiniGameKokko",     "CustomerUra",         "Customer",          "BirdLift",           "Priest",
    "PriestUra",         "CrossOldMan",         "ZoraAttendant",     "ShopManBomb",        "NpcGameTreasure",
    "NpcGameTreasureUra", "DungeonStart",       "DungeonGoal",       "Danpei",             "DanpeiUra",
    "Thief",             "ThiefGirl",           "Climber",           "BridgeMan",          "BridgeManUra",
    "TreasureHunter",    "TreasureHunterUra",   "MilkBarMaster",     "MilkBarMasterUra",   "NpcSoldier",
    "BugMan",            "NPCHinox",            "BardFlute",         "MiddleManUra",       "Scholar",
    "Commander",         "NpcKinSta",           "ShopManKinSta",     "ShopManMagic",       "ShopManMagicUra",
    "ShopManGoldenBee",  "ShopManItemLake",     "ShopManItemLakeUra", "LakeMan",           "Bard",
    "FairyBigRupee",     "NpcGameRaceStart",    "NpcGameRaceGoal",   "ShopManStallkeeper", "FairyBig",
    "BardFluteUra",      "MiddleLadyUra",       "TurtleMother",      "TurtleWall",         "TurtleBullied",
    "TurtleTurn",        "CommanderUra",        "MobWomanUra",       "ShadowLink",         "BirdUra"};

constexpr int32_t kNoWeapon = 0x1F;   // "None"

// The number of `name` in a list, or `none`.
template <size_t N>
int32_t find(const char* const (&names)[N], const char* name, int32_t none) {
    for (size_t i = 0; i < N; ++i)
        if (std::strcmp(names[i], name) == 0)
            return int32_t(i);
    return none;
}

// Where the shapes begin (+0x38) and the reactions end (+0x1C8) in the original's profile. Ours has what is between in the
// same places from the shapes on.
constexpr uint32_t kShapes = 0x38, kShadows = 0x78, kReactions = 0xE8, kRowsEnd = 0x1C8;
static_assert(offsetof(ActorProfile, shadows) - offsetof(ActorProfile, shapes) == kShadows - kShapes);
static_assert(offsetof(ActorProfile, reactions) - offsetof(ActorProfile, shapes) == kReactions - kShapes);
static_assert(sizeof(ActorShape) == 0x10 && sizeof(ActorShadowRow) == 0x1C && sizeof(ActorReaction) == 0x38);

// A value put `at` bytes into the original's profile. A list with more in it than it has room for goes on into the next one,
// as the original's does. FIX (A): what would go past the last is left out (docs/fixes.md).
template <class T>
void put(ActorProfile& profile, uint32_t at, T value) {
    if (at + sizeof value <= kRowsEnd)
        std::memcpy(reinterpret_cast<unsigned char*>(&profile) + offsetof(ActorProfile, shapes) + (at - kShapes), &value, sizeof value);
}

// The numbers under `key`, from `at` on: a list's, or a hash's in the order of its keys (the files have "X", "Y", "Z").
void putFloats(ActorProfile& profile, uint32_t at, const ByamlIter& from, const char* key) {
    ByamlIter list;
    if (!from.tryGetIterByKey(&list, key))
        return;
    for (int32_t i = 0; i < list.getSize(); ++i) {
        float value;
        if (list.tryGetFloatByIndex(&value, i))
            put(profile, at + 4 * uint32_t(i), value);
    }
}

int32_t intOr0(const ByamlIter& from, const char* key) {
    int32_t value = 0;
    from.tryGetIntByKey(&value, key);
    return value;
}

// Four are asked for at least, and all there are when there are more.
int32_t rowCount(const ByamlIter& list) { return list.getSize() <= 4 ? 4 : list.getSize(); }

// 0x00393508
void readGeneral(ActorProfile& profile, const ByamlIter& general) {
    int32_t value;
    if (general.tryGetIntByKey(&value, "IsValid"))
        profile.m20 = uint8_t(value);
    if (general.tryGetIntByKey(&value, "IsClip"))
        profile.m21 = uint8_t(value);
    if (general.tryGetIntByKey(&value, "LightType"))
        profile.m22 = uint8_t(value);
    if (general.tryGetIntByKey(&value, "GroundColor"))
        profile.m23 = uint8_t(value);
    if (general.tryGetIntByKey(&value, "MassByteSize"))
        profile.m28 = uint32_t(value);
    float number;
    if (general.tryGetFloatByKey(&number, "RotaionScale"))
        std::memcpy(&profile.m2C, &number, 4);
    if (general.tryGetFloatByKey(&number, "RotateNorthScale"))
        std::memcpy(&profile.m30, &number, 4);
    general.tryGetFloatByKey(&profile.m34, "ExecutableDistance");
    const char* name;
    if (general.tryGetStringByKey(&name, "ExtraName"))
        profile.person = findPerson(name);
}

void readReaction(ActorReaction& to, const ByamlIter& from) {
    to.m34 = 1;
    int32_t value;
    const char* name;
    if (from.tryGetIntByKey(&value, "A_Attack"))
        to.attack = int16_t(value);
    if (from.tryGetStringByKey(&name, "A_Damage"))
        to.damage = int16_t(findDamage(name));
    if (from.tryGetStringByKey(&name, "A_DmgAttr"))
        to.element = int16_t(findElement(name));
    if (from.tryGetStringByKey(&name, "A_Weapon"))
        to.weapon = int16_t(findHitWeapon(name));
    if (from.tryGetStringByKey(&name, "A_Group"))
        to.targetList = int16_t(findTargetList(name));
    if (from.tryGetIntByKey(&value, "D_Life"))
        to.life = int16_t(value);
    if (from.tryGetStringByKey(&name, "D_Release"))
        to.drops = int16_t(findDrop(name));
    for (uint32_t i = 0; i < kHitWeapons; ++i)
        to.taken[i] = int16_t(intOr0(from, kWeapons[i]));
}

}  // namespace

int32_t findDrop(const char* name) { return find(kDrops, name, -1); }
int32_t findHitWeapon(const char* name) { return std::strcmp(name, "None") == 0 ? kNoWeapon : find(kWeapons, name, -1); }
int32_t findTargetList(const char* name) { return find(kTargetLists, name, 0); }
int32_t findDamage(const char* name) { return find(kDamages, name, -1); }
int32_t findElement(const char* name) { return find(kElements, name, -1); }
int32_t findPerson(const char* name) { return find(kPeople, name, -1); }

const char* dropName(uint32_t drop) { return kDrops[drop]; }
const char* targetListName(uint32_t list) { return kTargetLists[list]; }

const char* hitWeaponName(int32_t weapon) {
    return weapon == -1 ? "Unknown" : weapon == kNoWeapon ? "None" : kWeapons[weapon];
}

const char* personName(uint32_t person) { return person < std::size(kPeople) ? kPeople[person] : "Unknown"; }

// 0x00324AC4
void readActorProfile(ActorProfile& profile, const ByamlIter& file) {
    ByamlIter list, row;
    if (file.tryGetIterByKey(&row, "General"))
        readGeneral(profile, row);

    if (file.tryGetIterByKey(&list, "Collision"))
        for (int32_t i = 0; i < rowCount(list); ++i)
            if (list.tryGetIterByIndex(&row, i)) {   // an ActorShape
                const uint32_t to = kShapes + 0x10 * uint32_t(i);
                put(profile, to + 2, uint16_t(1));
                put(profile, to, int16_t(intOr0(row, "Type")));
                putFloats(profile, to + 4, row, "Scale");
            }

    if (file.tryGetIterByKey(&list, "Shadow"))
        for (int32_t i = 0; i < rowCount(list); ++i)
            if (list.tryGetIterByIndex(&row, i)) {   // an ActorShadowRow
                const uint32_t to = kShadows + 0x1C * uint32_t(i);
                put(profile, to + 2, uint8_t(1));
                bool second = false;
                row.tryGetBoolByKey(&second, "IsXlu");
                put(profile, to + 3, uint8_t(second));
                put(profile, to, int16_t(intOr0(row, "Type")));
                putFloats(profile, to + 4, row, "Scale");
                putFloats(profile, to + 0x10, row, "Offset");
            }

    if (file.tryGetIterByKey(&list, "Reaction"))
        for (int32_t i = 0; i < rowCount(list); ++i)
            if (list.tryGetIterByIndex(&row, i) && i < 4)   // FIX (A): docs/fixes.md, as `put`
                readReaction(profile.reactions[i], row);
}

}  // namespace albw
