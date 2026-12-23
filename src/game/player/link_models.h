// Link's models and motions, with those of what he holds (docs/link-models.md): the object of 0x434 bytes that the one at
// 0x00711010 keeps at +0x10, in memory as long as the world is. The binary has no type names; these names are ours.
#ifndef ALBW_GAME_PLAYER_LINK_MODELS_H
#define ALBW_GAME_PLAYER_LINK_MODELS_H

#include <cstdint>

#include "game/common/game_tables.h"
#include "game/sead/disposer.h"
#include "game/sead/safe_string.h"

namespace albw {

struct Room;
namespace display {
class BchAnimation;
class BchModel;
class BchResource;
}  // namespace display

// A row of GetItem.byaml (0xEC bytes; 0x003A56A8): how a thing Link gets is shown as he holds it up. FIX (A): a number the file
// doesn't have is 0; the original leaves what its heap's memory held.
struct GetItemRow {
    static constexpr uint32_t k3dsSize = 0xEC;
    sead::FixedSafeString<32> m00, m2C, m58, m84;   // the file's 1, 12, 13 and 14
    float mB0[6] = {};    // +0xB0: its 3 to 8
    float mC8 = 0.0f;     // +0xC8: its 2
    float mCC[3] = {};    // +0xCC: its 9 to 11
    int32_t mD8[3] = {};  // +0xD8: its 15 to 17
    int32_t mE4 = 0;      // +0xE4: its 18
    uint8_t mE8 = 0;      // +0xE8: its 19, when that is 0 to 3
};

struct GetItemTable {
    static constexpr int32_t kRows = 0x61;
    static constexpr uint32_t k3dsSize = kRows * GetItemRow::k3dsSize;
    // 0x003A56A8: the rows of the file at `file`; all empty when it has not exactly as many.
    GetItemTable(const uint8_t* file, uint32_t size);   // of `size` bytes
    GetItemRow rows[kRows];
};

class LinkModels : public sead::IDisposer {   // vtable 0x006E3024
public:
    static constexpr uint32_t k3dsSize = 0x434;
    static constexpr int32_t kModels = 0x20;
    static constexpr int32_t kFirstStageMotion = 0x97;   // those from here on are read with the stage they belong to

    // 0x00346538: Link's profile's model files taken apart into models and motions, and GetItem.byaml read. FIX (A): a file that is
    // not there is read through null.
    explicit LinkModels(uint32_t address3ds);

    // 0x00345F20 (its vtable's +0x08): the models of the items Link has, each of its quality, read anew into "Res:PlayerItem"
    // when he has another quality of any, or another item 0x1F, than at the last reading. Whether they were.
    bool readItems();
    // 0x003459C8: the stage's own motions read into "Res:LinkAnm2", the others' places cleared. Whether there was one.
    bool readStageMotions();

    // 0x00345C54: whether motion `n` is read for the stage `room` alone; with no room, whether it is for any.
    static bool ofStage(int32_t n, const Room* room);
    // 0x0028E064: the name of motion `n`; "???" (the SafeString at 0x0070FC28) for any number the table doesn't have, one below 0 too.
    static sead::SafeString motionName(int32_t n);

    display::BchModel* models[kModels] = {};      // +0x10: docs/link-models.md, "The models"
    display::BchModel* seconds[kModels] = {};     // +0x90: only the first is used
    display::BchAnimation* motions[kLinkMotions] = {};   // +0x110: by number (the game's tables have their names)
    // +0x3D0: GetItem.byaml's bytes, given back to their heap right after the table is made: nothing is there to read.
    const uint8_t* m3D0 = nullptr;
    GetItemTable* getItems = nullptr;             // +0x3D4
    int32_t itemLevels[kLinkItems];               // +0x3D8: the quality each item's model was read for; 6 before the first time
    display::BchResource* itemFiles[kLinkItems];  // +0x404
    int8_t m430 = -1;                             // +0x430: Link's item 0x1F's level less 2, at least 0; -1 before the first time
};

}  // namespace albw

#endif
