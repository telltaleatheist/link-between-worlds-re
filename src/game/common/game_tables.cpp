// The game's tables from code.bin (game_tables.h).
#include "game/common/game_tables.h"

#include <cstring>

#include "../../crt/arm_float.h"
#include "game/common/not_ported.h"

namespace albw {

namespace {

constexpr uint32_t kCodeBase = 0x00100000;
constexpr uint32_t kAtanTable = 0x006C53D8;
constexpr uint32_t kSinCosTable = 0x006C3AB8;
constexpr uint32_t kFilterSizes = 0x00716150;
constexpr uint32_t kSoundNames = 0x00711FC8;
constexpr uint32_t kSoundRows = 0x007120E4;
constexpr uint32_t kSoundRowNames = 0x00711F90;
constexpr uint32_t kStaffCreditName = 0x00711F6C;
constexpr uint32_t kCrossBattleName = 0x00711F64;
constexpr uint32_t kBossClearName = 0x00711F68;
constexpr uint32_t kGroupStates = 0x00712368;
constexpr uint32_t kMusicNames = 0x00711EB0;
constexpr uint32_t kMusicName00257918 = 0x00257918;
constexpr uint32_t kMachine2Names = 0x00711E68;
constexpr uint32_t kMachine2Text = 0x00295B54;
constexpr uint32_t kRingSoundName = 0x0025BCA4;
constexpr uint32_t kCreditPoints = 0x006A37C0;
constexpr uint32_t kRoomFieldNames = 0x007121C0;
constexpr uint32_t kRoomGroupNames = 0x007122D4;
constexpr uint32_t kRoomDungeonNames = 0x00712390;
constexpr uint32_t kDarkFieldNames = 0x00711F58;
constexpr uint32_t kFlagBits = 0x0069BC52;
constexpr uint32_t kEffectPointLists = 0x00716338;
constexpr uint32_t kEffectPoints = 0x006B4D88;
constexpr uint32_t kStageInRows = 0x006A3490;
constexpr uint32_t kStageOutRows = 0x006A3630;
constexpr uint32_t kHeightScales = 0x006A36AC;
constexpr uint32_t kDefaultShadowLinks = 0x00694940;
constexpr uint32_t kLinkItemFiles = 0x006A3288;
constexpr uint32_t kLinkMotionRows = 0x0070FC30;
constexpr uint32_t kActorGroups = 0x00693A60;
constexpr uint32_t kActorModelCounts = 0x00693CE0;
constexpr uint32_t kActorModelSize = 0x0069305C;   // that of the kinds with none of their own
constexpr uint32_t kFieldParts = 0x0069E0B8;
constexpr uint32_t kEntryIds = 0x0069E248;
constexpr uint32_t kDropRows = 0x00694068;
constexpr uint32_t kCameraLooks = 0x00708AA0;
constexpr uint32_t kFileRoomRows = 0x00712978;
constexpr uint32_t kMapAreaRows = 0x0070C4C8;
constexpr uint32_t kFileRoomPickRows = 0x006A4A88;
constexpr uint32_t kExpTable = 0x006C4AC8;
constexpr uint32_t kLogTable = 0x006C4BD0;
constexpr uint32_t kEnd = kEffectPointLists + sizeof(GameTables::effectPointLists) / 2 * 4;

GameTables gTables;
bool gLoaded = false;

uint32_t word(const uint8_t* code, uint32_t address) {
    const uint8_t* p = code + (address - kCodeBase);
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

// Whether the format `f`, which goes to the host's formatter, has the conversions `wanted` names and no other '%'.
bool takes(const char* f, const char* wanted) {
    for (const char* p = f; (p = std::strchr(p, '%')) != nullptr; p += 2, wanted += 2)
        if (!wanted[0] || p[1] != wanted[1])
            return false;
    return !wanted[0];
}

// The text at `address` into `out` (64 bytes with its zero); false when it is outside the code or longer.
bool text(const uint8_t* code, std::size_t size, uint32_t address, char (&out)[64]) {
    if (address < kCodeBase || address - kCodeBase >= size)
        return false;
    for (uint32_t i = 0; i < 64 && address - kCodeBase + i < size; ++i) {
        out[i] = static_cast<char>(code[address - kCodeBase + i]);
        if (!out[i])
            return true;
    }
    return false;
}

bool loadSoundNames(const uint8_t* code, std::size_t size) {
    for (uint32_t i = 0; i < 71; ++i)
        if (!text(code, size, word(code, kSoundNames + 4 * i), gTables.soundNames[i]))
            return false;
    // 0x005E3428: row i (1 to 7) takes the word kFrom[i] of those at 0x00711F90; 0x00711FB0 takes the eighth (7).
    static const uint32_t kFrom[8] = {0, 6, 2, 1, 0, 3, 4, 5};
    for (uint32_t i = 0; i < 13; ++i) {
        const uint32_t row = kSoundRows + 12 * i;
        const uint32_t name = (i >= 1 && i <= 7) ? word(code, kSoundRowNames + 4 * kFrom[i]) : word(code, row);
        if (!text(code, size, name, gTables.soundRows[i].name))
            return false;
        gTables.soundRows[i].m04 = static_cast<int32_t>(word(code, row + 4));
        gTables.soundRows[i].m08 = static_cast<int32_t>(word(code, row + 8));
    }
    for (uint32_t i = 0; i < 15; ++i)
        if (!text(code, size, word(code, kMusicNames + 4 * i), gTables.musicNames[i]))
            return false;
    if (!text(code, size, kMusicName00257918, gTables.musicName00257918))
        return false;
    for (uint32_t i = 0; i < 13; ++i)
        if (!text(code, size, word(code, kMachine2Names + 4 * i), gTables.machine2Names[i]))
            return false;
    if (!text(code, size, kMachine2Text, gTables.machine2Text))
        return false;
    if (!text(code, size, word(code, kRingSoundName), gTables.ringSoundName))
        return false;
    for (uint32_t i = 0; i < 12; ++i)
        gTables.creditPoints[i] = word(code, kCreditPoints + 4 * i);
    gTables.actorKind00693814 = word(code, 0x00693814);
    gTables.actorKind00693810 = word(code, 0x00693810);
    gTables.actorKind00693700 = word(code, 0x00693700);
    gTables.actorKind00693350 = word(code, 0x00693350);
    gTables.actorKind006932C4 = word(code, 0x006932C4);
    for (uint32_t i = 0; i < 15; ++i)
        gTables.heightScales[i] = albw_f32_from_bits(word(code, kHeightScales + 4 * i));
    for (uint32_t i = 0; i < sizeof gTables.groupStates; ++i) {
        gTables.groupStates[i] = code[kGroupStates - kCodeBase + i];
        if (gTables.groupStates[i] >= 19)   // the states the machine has
            return false;
    }
    return text(code, size, word(code, kStaffCreditName), gTables.staffCreditName) &&
           text(code, size, word(code, kCrossBattleName), gTables.crossBattleName) &&
           text(code, size, word(code, kBossClearName), gTables.bossClearName) &&
           text(code, size, word(code, kSoundRowNames + 0x1C), gTables.soundName00711FB0);
}

// A table of `count` name pointers at `address`; a null one is left empty and marked in `null`.
template <std::size_t Count>
bool loadNames(const uint8_t* code, std::size_t size, uint32_t address, char (&out)[Count][64], bool (&null)[Count]) {
    for (uint32_t i = 0; i < Count; ++i) {
        const uint32_t at = word(code, address + 4 * i);
        null[i] = at == 0;
        out[i][0] = '\0';
        if (at != 0 && !text(code, size, at, out[i]))
            return false;
    }
    return true;
}

// 0x005C1AE4, its part that fills the music tables' null entries from the field table (it also sets the four words
// from 0x00712230, which no ported code reads).
void fillRoomMusicNames(bool (&groupNull)[37], bool (&dungeonNull)[12]) {
    static const struct {
        bool group;
        uint32_t at;
        uint32_t from;
    } kFill[] = {{true, 3, 11}, {true, 7, 12}, {true, 13, 12}, {true, 10, 8}, {true, 21, 14}, {false, 3, 9}, {false, 11, 10}};
    for (const auto& f : kFill) {
        char* to = f.group ? gTables.roomGroupNames[f.at] : gTables.roomDungeonNames[f.at];
        std::memcpy(to, gTables.roomFieldNames[f.from], 64);
        (f.group ? groupNull[f.at] : dungeonNull[f.at]) = false;
    }
}

// False when a name is not where the US build keeps it, or an entry is null after the fill.
bool loadRoomMusicNames(const uint8_t* code, std::size_t size) {
    bool fieldNull[27], groupNull[37], dungeonNull[12], darkNull[3];
    if (!loadNames(code, size, kRoomFieldNames, gTables.roomFieldNames, fieldNull) ||
        !loadNames(code, size, kRoomGroupNames, gTables.roomGroupNames, groupNull) ||
        !loadNames(code, size, kRoomDungeonNames, gTables.roomDungeonNames, dungeonNull) ||
        !loadNames(code, size, kDarkFieldNames, gTables.darkFieldNames, darkNull))
        return false;
    for (bool b : fieldNull)
        if (b)
            return false;
    fillRoomMusicNames(groupNull, dungeonNull);
    for (bool b : groupNull)
        if (b)
            return false;
    for (bool b : dungeonNull)
        if (b)
            return false;
    for (bool b : darkNull)
        if (b)
            return false;
    static const uint32_t kTexts[6] = {0x005385F4, 0x0053860C, 0x00538940, 0x0053894C, 0x00538960, 0x00538EF8};
    for (uint32_t i = 0; i < 6; ++i)
        if (!text(code, size, kTexts[i], gTables.roomTexts[i]))
            return false;
    static const uint32_t kMachine1Texts[6] = {0x00259E18, 0x0025A348, 0x0025A840, 0x0025A1C8, 0x006A44A8, 0x006A44B8};
    for (uint32_t i = 0; i < 6; ++i)
        if (!text(code, size, kMachine1Texts[i], gTables.machine1Texts[i]))
            return false;
    static const uint32_t kFieldSounds[12] = {0x0025942C, 0x00259510, 0x00259834, 0x00259900, 0x00259CA0, 0x0025A44C,
                                              0x0025A494, 0x0025A618, 0x0025AA18, 0x0025AE40, 0x0025AEC0, 0x0025AF1C};
    for (uint32_t i = 0; i < 12; ++i)
        if (!text(code, size, kFieldSounds[i], gTables.fieldSounds[i]))
            return false;
    if (!text(code, size, 0x00322458, gTables.groupNameFormat) || !text(code, size, 0x00257E44, gTables.bardSongSound))
        return false;
    if (!text(code, size, 0x00322140, gTables.groupCountFormat) || !text(code, size, 0x00322148, gTables.groupBindFormat) ||
        !text(code, size, 0x0025B194, gTables.roomSound))
        return false;
    return takes(gTables.groupNameFormat, "%s") && takes(gTables.groupBindFormat, "%s") &&
           takes(gTables.groupCountFormat, "%s%d");
}

bool loadPlaceGroups(const uint8_t* code, std::size_t size) {
    bool none[37];
    if (!text(code, size, word(code, 0x0071222C), gTables.commonLoadGroup) ||
        !loadNames(code, size, 0x00712240, gTables.loadGroupNames, none))
        return false;
    for (bool b : none)
        if (b)
            return false;
    static const uint32_t kTexts[4] = {0x00259784, 0x002597A4, 0x002597DC, 0x002597C4};
    for (uint32_t i = 0; i < 4; ++i)
        if (!text(code, size, kTexts[i], gTables.loadGroupTexts[i]) || !takes(gTables.loadGroupTexts[i], ""))
            return false;
    return text(code, size, 0x006A448C, gTables.demoGroupFormat) && takes(gTables.demoGroupFormat, "%d") &&
           text(code, size, 0x006A449C, gTables.kindGroupFormat) && takes(gTables.kindGroupFormat, "%s") &&
           text(code, size, 0x002597F4, gTables.soundGroupFormat) && takes(gTables.soundGroupFormat, "%s") &&
           text(code, size, 0x00588328, gTables.riddleSounds[0]) && text(code, size, 0x00588340, gTables.riddleSounds[1]);
}

void loadStageRows(const uint8_t* code, uint32_t at, StageRow* rows, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i, at += 32) {
        StageRow& r = rows[i];
        r.kind = static_cast<int8_t>(code[at - kCodeBase]);
        r.number = static_cast<int32_t>(word(code, at + 4));
        r.m08 = static_cast<int32_t>(word(code, at + 8));
        const uint32_t bits[4] = {word(code, at + 0xC), word(code, at + 0x10), word(code, at + 0x18), word(code, at + 0x1C)};
        std::memcpy(&r.scale, &bits[0], 4);
        std::memcpy(&r.yAdd, &bits[1], 4);
        std::memcpy(&r.low, &bits[2], 4);
        std::memcpy(&r.high, &bits[3], 4);
        r.clamp = code[at + 0x14 - kCodeBase];
    }
}

// False when a list's pointer is not at a point of the block.
bool loadEffectPoints(const uint8_t* code) {
    constexpr uint32_t points = sizeof(gTables.effectPoints) / sizeof(gTables.effectPoints[0]);
    for (uint32_t i = 0; i < points; ++i)
        for (uint32_t k = 0; k < 3; ++k) {
            const uint32_t bits = word(code, kEffectPoints + 12 * i + 4 * k);
            std::memcpy(&gTables.effectPoints[i][k], &bits, 4);
        }
    for (uint32_t i = 0; i < sizeof(gTables.effectPointLists) / 2; ++i) {
        const uint32_t at = word(code, kEffectPointLists + 4 * i);
        if (at < kEffectPoints || (at - kEffectPoints) % 12 != 0 || (at - kEffectPoints) / 12 >= points)
            return false;
        gTables.effectPointLists[i] = static_cast<uint16_t>((at - kEffectPoints) / 12);
    }
    return true;
}

// 0x005D0FF8's rows: each name read from its text; false when one is not a text or an actor's rows are not its count's.
bool loadActorNames(const uint8_t* code, std::size_t size) {
    for (uint32_t id = 0; id < 0x280; ++id) {
        gTables.actorGroups[id] = static_cast<int8_t>(code[kActorGroups - kCodeBase + id]);
        gTables.actorModelCounts[id] = code[kActorModelCounts - kCodeBase + id];
    }
    uint32_t next = 0;
    bool ok = true;
#define ACTOR_NAME(id, at) ok = ok && text(code, size, at, gTables.actorNames[id]);
#define ACTOR_MODEL_NAME(id, slot, at)                                       \
    if (slot == 0)                                                           \
        gTables.actorModelFirst[id] = static_cast<uint16_t>(next);           \
    ok = ok && next - gTables.actorModelFirst[id] == slot &&                 \
         slot < gTables.actorModelCounts[id] && text(code, size, at, gTables.actorModelNames[next++]);
#include "game/actor/actor_names_0x005D0FF8.inc"
#undef ACTOR_NAME
#undef ACTOR_MODEL_NAME
    if (!ok || next != kActorModelNames)
        return false;
    uint32_t counted = 0;
    for (uint32_t id = 0; id < 0x280; ++id)
        counted += gTables.actorModelCounts[id];
    return counted == kActorModelNames;
}

// The kinds whose model has a size of its own, and where it is (docs/actors.md, "The profiles"): tools/gen_actor_model_sizes.py's rows.
constexpr struct {
    uint16_t kind;
    uint32_t at;
} kActorModelSizes[] = {
    {17, 0x0069AC60}, {18, 0x006965C0}, {19, 0x00697A38}, {20, 0x00698DF4}, {22, 0x00696B88}, {23, 0x00696BB0}, {24, 0x00696B50},
    {70, 0x006A1490}, {71, 0x006A1494}, {112, 0x006A0BC0}, {170, 0x0069EAFC}, {171, 0x0069EA9C}, {435, 0x0069EC50}, {499, 0x00699174},
    {500, 0x0069500C}, {501, 0x00695010}, {502, 0x00695014}, {503, 0x00695458}, {504, 0x00695018}, {505, 0x006968F8}, {506, 0x006959D0},
    {507, 0x006978A0}, {508, 0x00697090}, {509, 0x0069A8D0}, {510, 0x0069AA7C}, {511, 0x0069A940}, {512, 0x0069ABD4}, {513, 0x00698588},
    {514, 0x00698BE0}, {515, 0x00698CCC}, {516, 0x00698634}, {517, 0x00695BEC}, {518, 0x00695BEC}, {519, 0x0069AA80}, {520, 0x0069AA84},
    {521, 0x00695CD8}, {522, 0x00695CDC}, {523, 0x006964A4}, {524, 0x006964A4}, {525, 0x006964A4}, {526, 0x0069A5D4}, {527, 0x0069A5D8},
    {528, 0x0069A5DC}, {529, 0x0069A5E0}, {530, 0x0069A5E4}, {531, 0x0069A534}, {532, 0x0069A538}, {533, 0x0069A5E8}, {534, 0x0069A5EC},
    {535, 0x0069A53C}, {536, 0x0069A5F0}, {537, 0x0069A5F4}, {538, 0x0069A5F8}, {539, 0x0069A540}, {540, 0x006968A0}, {541, 0x00697510},
    {542, 0x00695CD4}, {543, 0x00698ECC}, {544, 0x00695540}, {545, 0x00695544}, {546, 0x00695540}, {547, 0x00695544}, {548, 0x00695548},
    {549, 0x00698940}, {550, 0x00698940}, {551, 0x00695918}, {552, 0x0069708C}, {553, 0x00696838}, {554, 0x00698ED0}, {555, 0x00699110},
    {556, 0x00697AE4}, {557, 0x0069827C}, {558, 0x006A21BC}, {559, 0x006A1F64}, {560, 0x006A20E4}, {561, 0x006A2130}, {563, 0x0069B2AC},
    {564, 0x0069B1D4}, {565, 0x0069B1D8}, {566, 0x00698474}, {567, 0x00698478}, {568, 0x006962BC}, {569, 0x0069889C}, {570, 0x006988A0},
    {571, 0x0069889C}, {572, 0x006988A4}, {573, 0x006988A4}, {574, 0x0069B050}, {575, 0x0069B144}, {576, 0x0069B050}, {577, 0x0069B144},
    {578, 0x006986D0}, {579, 0x006986D4}, {580, 0x00695A80}, {581, 0x00696DCC}, {582, 0x006976FC}, {583, 0x00697244}, {584, 0x006962B8},
    {585, 0x00695354}, {586, 0x00696BB4}, {587, 0x00696BB8}, {588, 0x006959D4}, {589, 0x00695AC4}, {590, 0x00695AC8}, {591, 0x0069AC5C},
    {592, 0x00696FDC}, {593, 0x0069833C}, {594, 0x0069833C}, {595, 0x00696DD0}, {596, 0x00696DD4}, {597, 0x006971D0}, {598, 0x006971D0},
    {599, 0x006971D4}, {600, 0x00698CCC}, {601, 0x0069B364}, {602, 0x00696760}, {603, 0x0069789C}, {604, 0x0069847C}, {605, 0x006968A4},
    {607, 0x0069750C}, {608, 0x0069750C}, {609, 0x0069A85C}, {610, 0x00695860}, {611, 0x006A2CA4}, {612, 0x0069AB64}, {613, 0x006A2CA4},
    {614, 0x0069554C}, {616, 0x0069B1D0}, {617, 0x0069B1D0}, {618, 0x00697AE0}, {619, 0x00698340}, {620, 0x00696698}, {621, 0x0069683C},
    {622, 0x0069723C}, {623, 0x00696C8C}, {624, 0x006977B4}, {625, 0x00697834},
};

// False when a size is outside the code.
bool loadActorModelSizes(const uint8_t* code, std::size_t size) {
    for (float& of : gTables.actorModelSizes)
        of = albw_f32_from_bits(word(code, kActorModelSize));
    for (const auto& row : kActorModelSizes) {
        if (row.at - kCodeBase > size - 4)
            return false;
        gTables.actorModelSizes[row.kind] = albw_f32_from_bits(word(code, row.at));
    }
    return true;
}

// 0x005C7318's rows, the numbers beside their names, and the table at 0x006A3288; false when a name is not a text.
bool loadLinkNames(const uint8_t* code, std::size_t size) {
    bool ok = true;
#define LINK_MOTION_NAME(n, at) ok = ok && text(code, size, at, gTables.linkMotionNames[n]);
#include "game/player/link_motion_names_0x005C7318.inc"
#undef LINK_MOTION_NAME
    for (uint32_t n = 0; n < kLinkMotions; ++n) {
        const uint32_t row = kLinkMotionRows + 0x18 * n;
        gTables.linkMotions[n] = {code[row + 8 - kCodeBase], albw_f32_from_bits(word(code, row + 0xC)),
                                  albw_f32_from_bits(word(code, row + 0x10)), albw_f32_from_bits(word(code, row + 0x14))};
    }
    for (uint32_t i = 0; i < kLinkItems * 4; ++i)
        ok = ok && text(code, size, word(code, kLinkItemFiles + 4 * i), gTables.linkItemFiles[i / 4][i % 4]);
    return ok;
}

// 0x003C5604's fill, read out of its literal pools: it takes each place's word through a literal that points at it, the
// places in order and the literals in the same order, so a run of places is a run of literals.
bool loadEntryActors(const uint8_t* code, std::size_t size) {
    for (uint32_t i = 0; i < kEntryPlaces; ++i) {
        const uint8_t* p = code + (kEntryIds - kCodeBase + 2 * i);
        gTables.entryIds[i] = static_cast<uint16_t>(p[0] | p[1] << 8);
        gTables.entryActors[i] = 0;
    }
    static const struct {
        uint32_t place;
        uint32_t count;
        uint32_t literals;
    } kRuns[] = {{0, 330, 0x003C65B0}, {330, 7, 0x003C760C}, {338, 83, 0x003C7628}, {422, 147, 0x003C7774}};
    bool given[0x280] = {};
    for (const auto& run : kRuns)
        for (uint32_t i = 0; i < run.count; ++i) {
            const uint32_t at = word(code, run.literals + 4 * i);
            if (at - kCodeBase > size - 4)   // before the code or past its end
                return false;
            const uint32_t actor = word(code, at);
            if (actor >= 0x280 || given[actor])   // each actor has one place at most
                return false;
            given[actor] = true;
            gTables.entryActors[run.place + i] = static_cast<int32_t>(actor);
        }
    return true;
}

uint16_t half(const uint8_t* code, uint32_t address) {
    const uint8_t* p = code + (address - kCodeBase);
    return static_cast<uint16_t>(p[0] | p[1] << 8);
}

// 0x005CAAD4, its part that writes the first 0xC bytes of the 27 rows at 0x00712978 (0x005CAD58 to 0x005CAFFC): a room
// each, its +0x08 always 0 and +0x0A 1.
void loadFileRooms(const uint8_t* code) {
    static const struct {
        int8_t kind;
        int8_t number;
    } kRooms[kFileRooms] = {{0, 0x02}, {0, 0x03}, {0, 0x0D}, {0, 0x13}, {0, 0x0F}, {0, 0x1E}, {0, 0x1A},
                            {0, 0x22}, {0, 0x0A}, {0, 0x11}, {0, 0x18}, {0, 0x14}, {0, 0x06}, {0, 0x01},
                            {1, 0x02}, {1, 0x04}, {1, 0x00}, {1, 0x0F}, {1, 0x1E}, {1, 0x20}, {1, 0x14},
                            {1, 0x1A}, {1, 0x22}, {1, 0x13}, {1, 0x11}, {1, 0x0B}, {1, 0x03}};
    for (int32_t i = 0; i < kFileRooms; ++i) {
        FileRoomRow& r = gTables.fileRooms[i];
        const uint32_t at = kFileRoomRows + 0x34 * uint32_t(i);
        r.kind = kRooms[i].kind;
        r.number = kRooms[i].number;
        for (uint32_t k = 0; k < 5; ++k) {
            r.story[k] = half(code, at + 0xC + 2 * k);
            r.own[k] = half(code, at + 0x16 + 2 * k);
            r.kindFlags[k] = static_cast<int32_t>(word(code, at + 0x20 + 4 * k));
        }
    }
}

// 0x005CAAD4, its part that writes the lists the six rows at 0x006A4A88 point to (0x0079B878 to 0x0079B9AF): each room's +0x08
// 0 and +0x0A 1. False when a row is not of the size of its list.
bool loadFileRoomPicks(const uint8_t* code) {
    static const struct {
        int32_t count;
        FileRoomPicks::Place rooms[8];
    } kLists[kFileRoomPicks] = {
        {2, {{0, 0x11}, {0, 0x1A}}},
        {3, {{0, 0x11}, {0, 0x1A}, {0, 0x14}}},
        {2, {{0, 0x11}, {0, 0x1A}}},
        {4, {{0, 0x11}, {0, 0x18}, {0, 0x14}, {0, 0x0F}}},
        {7, {{0, 0x11}, {0, 0x18}, {0, 0x14}, {0, 0x0D}, {0, 0x01}, {0, 0x06}, {0, 0x0F}}},
        {8, {{0, 0x11}, {1, 0x11}, {0, 0x18}, {0, 0x14}, {0, 0x0D}, {0, 0x01}, {0, 0x06}, {0, 0x0F}}}};
    for (int32_t i = 0; i < kFileRoomPicks; ++i) {
        FileRoomPicks& r = gTables.fileRoomPicks[i];
        const uint32_t at = kFileRoomPickRows + 0xC * uint32_t(i);
        std::memcpy(r.rooms, kLists[i].rooms, sizeof r.rooms);
        r.count = static_cast<int32_t>(word(code, at + 4));
        r.flag = half(code, at + 8);
        if (r.count != kLists[i].count)
            return false;
    }
    return true;
}

}  // namespace

bool loadGameTables(const uint8_t* code, std::size_t size) {
    if (size < kFilterSizes - kCodeBase + sizeof(gTables.filterSizes) || size < kEnd - kCodeBase)
        return false;
    for (uint32_t i = 0; i < 256; ++i)
        for (uint32_t k = 0; k < 4; ++k)
            gTables.sinCos.row[i][k] = albw_f32_from_bits(word(code, kSinCosTable + 16 * i + 4 * k));
    for (uint32_t i = 0; i < 129; ++i) {
        gTables.atan[i].base = word(code, kAtanTable + 8 * i);
        const uint32_t bits = word(code, kAtanTable + 8 * i + 4);
        std::memcpy(&gTables.atan[i].slope, &bits, 4);
    }
    for (uint32_t i = 0; i < 3; ++i)
        gTables.filterSizes[i] = word(code, kFilterSizes + 4 * i);
    for (uint32_t i = 0; i < sizeof(gTables.flagBits) / 2; ++i) {
        const uint8_t* p = code + (kFlagBits - kCodeBase + 2 * i);
        gTables.flagBits[i] = static_cast<uint16_t>(p[0] | p[1] << 8);
    }
    for (int32_t row = -128; row < 128; ++row) {
        const uint8_t* const at = code + (kDropRows - kCodeBase) + row * 26;
        for (uint32_t i = 0; i < 13; ++i)
            gTables.dropRows[row + 128][i] = uint16_t(at[2 * i] | at[2 * i + 1] << 8);
    }
    std::memcpy(gTables.defaultShadowLinks, code + (kDefaultShadowLinks - kCodeBase), sizeof gTables.defaultShadowLinks);
    const auto pairs = [code](uint32_t at, float (*out)[2], uint32_t n) {
        for (uint32_t i = 0; i < 2 * n; ++i) {
            const uint32_t bits = word(code, at + 4 * i);
            std::memcpy(&out[i / 2][i % 2], &bits, 4);
        }
    };
    pairs(kExpTable, gTables.fastMath.exp_table, 33);
    pairs(kLogTable, gTables.fastMath.log_table, 256);
    for (uint32_t i = 0; i < 2; ++i) {
        const uint32_t at = kCameraLooks + 0x2C * (0x23 + i);
        const auto real = [code, at](uint32_t offset) { return albw_f32_from_bits(word(code, at + offset)); };
        PlacedLook& look = gTables.stairLooks[i];
        look.fov = real(0x00);
        look.pitch = 0x2AAAAAAA;   // 60 degrees
        look.yaw = word(code, at + 0x08);
        look.distance = real(0x0C);
        look.stereo.depth = real(0x10);
        look.stereo.strength = real(0x14);
        look.stereo.m08 = int32_t(word(code, at + 0x18));
        look.offset[0] = real(0x1C);
        look.offset[1] = real(0x20);
        look.offset[2] = real(0x24);
        look.m28 = uint16_t(word(code, at + 0x28));
        look.m2A = uint16_t(word(code, at + 0x28) >> 16);
    }
    loadStageRows(code, kStageInRows, gTables.stageInRows, 13);
    loadStageRows(code, kStageOutRows, gTables.stageOutRows, 3);
    loadFileRooms(code);
    std::memcpy(gTables.fieldParts, code + (kFieldParts - kCodeBase), sizeof gTables.fieldParts);
    for (int32_t i = 0; i < kMapAreas; ++i) {
        const uint8_t* const p = code + (kMapAreaRows + 0x18 * uint32_t(i) + 0xC - kCodeBase);
        gTables.mapAreas[i] = {p[0], p[1], p[2], p[3]};
    }
    if (!loadFileRoomPicks(code) || !loadSoundNames(code, size) || !loadRoomMusicNames(code, size) ||
        !loadPlaceGroups(code, size) || !loadEffectPoints(code) || !loadActorNames(code, size) || !loadActorModelSizes(code, size) ||
        !loadLinkNames(code, size) ||
        !loadEntryActors(code, size))
        return false;
    gLoaded = true;
    return true;
}

const float* actorModelSize(uint32_t kind) { return &gTables.actorModelSizes[kind]; }

bool gameTablesLoaded() { return gLoaded; }

const GameTables& gameTables() {
    if (!gLoaded)
        stopProgram(kExitNotPorted, "the game's tables from code.bin are not loaded (albw::loadGameTables)");
    return gTables;
}

}  // namespace albw
