// The one place the game's own tables read from the player's code.bin live (docs/native-objects.md, "The game's tables
// from code.bin"): the platform layer fills them once from the player's ExeFS code, and the tests from ALBW_CODE_BIN.
// Each is read a byte at a time, so the host's byte order doesn't matter. Nothing here is ever in the repository.
#ifndef ALBW_GAME_COMMON_GAME_TABLES_H
#define ALBW_GAME_COMMON_GAME_TABLES_H

#include <cstddef>
#include <cstdint>

#include "game/common/placed_look.h"
#include "game/engine/fast_math.h"
#include "game/engine/mtx_math.h"

namespace albw {

// One row of sead's atan table: the angle (a full turn is 2^32) at the row's start and its slope over the row.
struct AtanRow {
    uint32_t base;
    float slope;
};

// A row of the sound commands' table at 0x007120E4 (12 bytes: the name's pointer and two words).
struct SoundCommandRow {
    char name[64];            // empty where the pointer is to an empty text
    int32_t m04;
    int32_t m08;
};

// A row of the tables kind 14 of Link's state actions looks the area up in (32 bytes): StageIn's 13 at 0x006A3490
// (an area's kind, number and +0x08, as the room at [0x00709DF8]+0x18 has them) and StageOut's 3 at 0x006A3630.
struct StageRow {
    int8_t kind;      // +0x00
    int32_t number;   // +0x04
    int32_t m08;      // +0x08
    float scale;      // +0x0C: Link raised by sead's Vector3f::ey times this when he comes in
    float yAdd;       // +0x10: added to his speed's y each frame
    uint8_t clamp;    // +0x14: nonzero, his height is held between +0x18 and +0x1C
    float low;        // +0x18
    float high;       // +0x1C
};

// The actors' model-file names, all ids' in one list (the rows of 0x005D0FF8, src/game/actor/actor_names_0x005D0FF8.inc).
constexpr uint32_t kActorModelNames =
#define ACTOR_NAME(id, text)
#define ACTOR_MODEL_NAME(id, slot, text) +1
    0
#include "game/actor/actor_names_0x005D0FF8.inc"
    ;
#undef ACTOR_NAME
#undef ACTOR_MODEL_NAME

// A row of the table at 0x00712978 (0x34 bytes; docs/stages.md, "The place behind the file select"): a room, and the
// flags its place is shown with.
struct FileRoomRow {
    int8_t kind;            // +0x00
    int32_t number;         // +0x04
    uint16_t story[5];      // +0x0C: event flags, the latest first
    uint16_t own[5];        // +0x16: event flags of the place itself
    int32_t kindFlags[5];   // +0x20: flags of the kind's save entry, below 0 for none
};
constexpr int32_t kFileRooms = 27;

// An area of the field's map (0x18 bytes at 0x0070C4C8): the square it is on, or the first of its four when it is wide.
struct MapArea {
    uint8_t row;       // +0x0C
    uint8_t column;    // +0x0D
    uint8_t wide;      // +0x0E
    uint8_t apart;     // +0x0F: on no square
};
constexpr int32_t kMapAreas = 0x28;

// A row of the table at 0x006A4A88 (12 bytes): the rooms one of which is shown behind the file select next, from the event
// flag on.
struct FileRoomPicks {
    struct Place {
        int8_t kind;
        int32_t number;
    };
    Place rooms[8];    // the list the row points to (12 bytes each on the 3DS), written by the static initializer 0x005CAAD4
    int32_t count;     // +0x04
    uint16_t flag;     // +0x08: 0 in the first row
};
constexpr int32_t kFileRoomPicks = 6;

// How many places the stage files' IDs have (the tables at 0x0069E248 and 0x0070C998).
constexpr int32_t kEntryPlaces = 570;

// Link's motions (the rows at 0x0070FC30), and the items of his whose models are read as he has them, each in four qualities.
constexpr int32_t kLinkMotions = 0xB0;
constexpr int32_t kLinkItems = 11;

// How one of Link's motions is played (0x0070FC30's rows, past the name).
struct LinkMotionRow {
    uint8_t loops;   // +0x08: whether it goes round
    float rate;      // +0x0C: the frames it moves on by each step
    float from;      // +0x10: the frame it starts at; below 0, its first
    float last;      // +0x14: its last frame; below 0, its own
};

struct GameTables {
    // What may be left behind (0x00694068, rows of 13 chances in a thousand): the row numbered by a signed byte is at
    // its value plus 128, as the original reads for any.
    uint16_t dropRows[256][13];
    // How the camera looks at Link on the stairs: rows 0x23 and 0x24 of the camera's table at 0x00708AA0 (0x2C bytes each), their
    // pitch as the static initializer 0x005DD848 sets it.
    PlacedLook stairLooks[2];
    AtanRow atan[129];        // 0x006C53D8: atan(i / 128) for i from 0 to 128 (the last row's base is 0x20000000, 45 degrees)
    SinCosTable sinCos;       // 0x006C3AB8: the sine and cosine of each 256th of a turn, with their slopes (0x00115154)
    uint32_t filterSizes[3];  // 0x00716150: nn::snd's reverb's default comb and all-pass lengths, in samples
    // The sound commands' names (docs/sound.md, "The sound commands"): the 71 at 0x00711FC8; the 13 rows at
    // 0x007120E4, rows 1 to 7 named as the static initializer 0x005E3428 sets them, from the words at 0x00711F90; and
    // the name at 0x00711FB0, which that initializer also sets.
    char soundNames[71][64];
    SoundCommandRow soundRows[13];
    char soundName00711FB0[64];
    // The staff credits' music (the word 0x00711F6C), which a scene change lets play on (0x004EB6BC).
    char staffCreditName[64];
    // The two other names 0x004EA1E4 asks for (the words 0x00711F64 and 0x00711F68): the battle against a Shadow Link's, and
    // the one after a boss.
    char crossBattleName[64];
    char bossClearName[64];
    // The first music machine's state for each sound group (0x00712368).
    uint8_t groupStates[37];
    // The music names the third music machine knows (docs/sound.md, "The music's kinds"): the 15 at 0x00711EB0.
    char musicNames[15][64];
    // The music name in 0x00257528's own code (its literal at 0x00257918).
    char musicName00257918[64];
    // The second music machine's names: the 13 at 0x00711E68 (its static initializer 0x005CA1C4 sets only the words
    // after them), and the text in 0x00295ABC's own code (its literal at 0x00295B54).
    char machine2Names[13][64];
    char machine2Text[64];
    // The ring's sound name, the text 0x0025BC5C's code names (its literal at 0x0025BCA4).
    char ringSoundName[64];
    // The stream positions (in samples) at which the staff credits' music moves the credits on (0x002583E4 copies
    // the twelve words at 0x006A37C0, +0xA0 of the data at 0x006A3720, to its stack).
    uint32_t creditPoints[12];
    // The actor kinds 0x00257A68 and 0x0025808C look for: the words at 0x00693814, 0x00693810 and 0x00693700.
    uint32_t actorKind00693814;
    uint32_t actorKind00693810;
    uint32_t actorKind00693700;
    // The actor kind 0x0030598C plays the small Hyrule door's closing for (the word at 0x00693350).
    uint32_t actorKind00693350;
    // The kind of the actor that moves what the camera looks at for a room (camera_tags.h; the word at 0x006932C4).
    uint32_t actorKind006932C4;
    StageRow stageInRows[13];
    StageRow stageOutRows[3];
    // How much of a 3D sound's height below the listener counts in its heard distance, by its user parameter's bits 18
    // to 21 (0x002569FC): the 15 floats at 0x006A36AC, for the values 1 to 15.
    float heightScales[15];
    // The room music's names (docs/sound.md, "Room music"): the field table's 27 at 0x007121C0, the group table's 37
    // at 0x007122D4 and the dungeon table's 12 at 0x00712390, with the entries the file leaves null filled as the
    // static initializer 0x005C1AE4 fills them; the dark field's three at the words 0x00711F58 to 0x00711F60; and the
    // six texts in 0x005382AC's own code (at 0x005385F4, 0x0053860C, 0x00538940, 0x0053894C, 0x00538960, 0x00538EF8).
    char roomFieldNames[27][64];
    char roomGroupNames[37][64];
    char roomDungeonNames[12][64];
    char darkFieldNames[3][64];
    char roomTexts[6][64];
    // What 0x00259550 names a place's sound groups by (docs/sound.md, "The world's part in the sound"): the group every place
    // of the maps shares (the word 0x0071222C); each sound group's own (the 37 at 0x00712240); the title's, the one stage of
    // the dark field's that has its own, and the bosses' rooms' before and after the save's flag 0x2D2 (0x00259784, 0x002597A4,
    // 0x002597DC, 0x002597C4); and the formats for a cutscene's number (one "%d", 0x006A448C), for a kind's name and for a
    // sound group's (one "%s" each, 0x006A449C, 0x002597F4).
    char commonLoadGroup[64];
    char loadGroupNames[37][64];
    char loadGroupTexts[4][64];
    char demoGroupFormat[64];
    char kindGroupFormat[64];
    char soundGroupFormat[64];
    // The two sounds 0x00588268 asks for (0x00588328 and 0x00588340).
    char riddleSounds[2][64];
    // The first music machine's six texts: the sounds DungeonEast, DungeonWind, DungeonCastle and DungeonHera start
    // (in their code at 0x00259E18, 0x0025A348, 0x0025A840 and 0x0025A1C8) and the two names 0x00539024 gives
    // kinds 9 and 12 (0x006A44A8, 0x006A44B8).
    char machine1Texts[6][64];
    // The sounds the first music machine's field and special-place handlers start and stop, each from its own code:
    // Volcano (0x0025942C), Mountain (0x00259510), HolyPlace (0x00259834), WaterFall (0x00259900), ZoraSpring
    // (0x00259CA0), ForestSword (0x0025A44C), UnderBridge (0x0025A494), WaterFallPre (0x0025A618), WalkwayHyrule
    // (0x0025AA18), WalkwayLowrule (0x0025AE40), ForestSwordEpilogue's exit (0x0025AEC0) and enter (0x0025AF1C).
    char fieldSounds[12][64];
    // The format 0x003223B8 names a group's sound by (0x00322458): one "%s" (the item's label) and no other '%'.
    char groupNameFormat[64];
    // The formats 0x00321D9C names the sound by that takes the place of several started at once (0x00322140, 0x00322148):
    // one "%s" (the item's label) with a "%d" after it (how many), and one "%s" alone.
    char groupCountFormat[64];
    char groupBindFormat[64];
    // The sound the first music machine keeps going in the rooms that ask for it (0x0025B194).
    char roomSound[64];
    // The engine's table-driven exp and log (0x006C4AC8, 0x006C4BD0).
    FastMathTables fastMath;
    // The sound BardSong starts for its two actors (0x00257E44).
    char bardSongSound[64];
    // The bit of each event flag id (0x00120B44's table at 0x0069BC52, the ids 0 to 0x406, whose bits run 0 to 1,016;
    // the halfword after them is not a bit of the 1,024-bit array).
    uint16_t flagBits[0x407];
    // The effect library's unit point lists (docs/effects.md, "The shapes"): the 71 pointers at 0x00716338, each kept as
    // the index of its list's first point in the one block of 2163 points (x, y, z) from 0x006B4D88 to 0x006BB310.
    uint16_t effectPointLists[71];
    float effectPoints[2163][3];
    // The 20 Shadow Links the game brings itself (0x00694940, 0x40 bytes each; game/app/streetpass.h).
    uint8_t defaultShadowLinks[20][0x40];
    // The actors (docs/actors.md, "The actors' names"), one per id: the names the static initializer 0x005D0FF8 gives
    // them (the SafeStrings at 0x00729028), the group 0x002610A0 loads an actor's models in (the signed bytes at
    // 0x00693A60) and how many model files it has (the bytes at 0x00693CE0). Its model files' names are the
    // initializer's SafeStrings at the word 0x00707C80[id], here from actorModelFirst[id] on in actorModelNames.
    char actorNames[0x280][64];
    int8_t actorGroups[0x280];
    uint8_t actorModelCounts[0x280];
    uint16_t actorModelFirst[0x280];
    char actorModelNames[kActorModelNames][64];
    // How big each kind's model is, as a share of what its entry says: what its profile's +0x14 points at. 0 counts as 1.
    float actorModelSizes[0x280];
    // Which actor a stage file's entry is (docs/stages.md, "How an entry becomes an actor"): the IDs at 0x0069E248, and at
    // the same places the actors' numbers, as 0x003C5604 fills the table at 0x0070C998. The places it gives no actor are 0.
    uint16_t entryIds[kEntryPlaces];
    int32_t entryActors[kEntryPlaces];
    // The rooms shown behind the file select: the rows' flags from code.bin, their rooms as the static initializer
    // 0x005CAAD4 writes them.
    FileRoomRow fileRooms[kFileRooms];
    // The field's areas, which 0x001B9688 lays over the squares of its map.
    MapArea mapAreas[kMapAreas];
    // The rooms picked from as the story goes on.
    FileRoomPicks fileRoomPicks[kFileRoomPicks];
    // Which part of the field each square of its map is in (0x0069E0B8, rows of 8).
    uint8_t fieldParts[64];
    // docs/link-models.md: the names the static initializer 0x005C7318 gives Link's motions (the SafeStrings at 0x0070FC30 + 0x18 * n),
    // and the names of his items' files (the words at 0x006A3288), by item and quality.
    char linkMotionNames[kLinkMotions][64];
    LinkMotionRow linkMotions[kLinkMotions];   // the rest of each row at 0x0070FC30 + 0x18 * n
    char linkItemFiles[kLinkItems][4][64];
};

// Fills the tables from the player's code.bin (the code segment mapped at 0x00100000); false if it is too short.
bool loadGameTables(const uint8_t* code, std::size_t size);
// The tables; with none loaded the program stops (a set-up error, not the game's).
const GameTables& gameTables();
bool gameTablesLoaded();
// Where the size of a kind's model is, before the tables are loaded too: 0 until then.
const float* actorModelSize(uint32_t kind);

}  // namespace albw

#endif
