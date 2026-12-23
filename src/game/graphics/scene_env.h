// A scene's environment as World/Byaml/SceneEnv.byaml gives it (docs/render-task.md, "The asset singleton"): the
// model files of its characters and backgrounds, its fog, ambient light, post effect and their colors, read from one
// of the file's entries. Three kinds of object share the reader: the base (0x588 bytes, vtable 0x006CEF1C), one with a
// name of its own (0x5D4, vtable 0x006E6300) and one with a list of 32 numbers (0x620, vtable 0x006DE878). The binary
// has no type names: these names are ours.
#ifndef ALBW_GAME_GRAPHICS_SCENE_ENV_H
#define ALBW_GAME_GRAPHICS_SCENE_ENV_H

#include <cstdint>

#include "game/sead/safe_string.h"

namespace albw {

class ByamlIter;

namespace display {

// 0x0016A878's color block (0xB8 bytes): four lists of colors, each its count and its words, the words packed after
// the lists' 0x20 bytes in counts of 26, 5, 2 and 5 (the table at 0x0069C634).
struct EnvColors {
    static constexpr uint32_t k3dsSize = 0xB8;
    static constexpr int32_t kCounts[4] = {26, 5, 2, 5};
    static constexpr uint32_t kOffsets[4] = {0x20, 0x88, 0x9C, 0xA4};   // each list's words in the block

    // 0x0016A878: the lists made (each word -1, 0x0016A7DC) and filled (0x0016A65C).
    EnvColors();
    // 0x0016A65C: the first and last lists black (0xFF000000), the second 0xFF808080, the third 0xFFB39999: the
    // constants 0x808080FF and 0x9999B3FF with their bytes turned around.
    void fill();
    // 0x0016A508: filled (0x0016A65C), then each list the color-set file's root has ("mat", "shd", "sdw", "damb", the
    // words at 0x0070B908) read over it: each color its four ints at 4k to 4k + 3, the low byte of each, and a part
    // the list lacks left as it was.
    void read(const ByamlIter& root);

    uint32_t* list(int i) { return words + (kOffsets[i] - 0x20) / 4; }
    const uint32_t* list(int i) const { return words + (kOffsets[i] - 0x20) / 4; }

    int32_t counts[4] = {};   // +0x00, +0x08, +0x10, +0x18 (each list's words at +0x04, +0x0C, ...)
    uint32_t words[38] = {};  // +0x20
};

// The base environment (0x001B8C78). Slot +0x00 resets it (0x001B8B1C), slot +0x04 reads an entry of the file into
// it (0x001B8290).
class SceneEnv {
public:
    static constexpr uint32_t k3dsSize = 0x588;

    // 0x001B8C78
    explicit SceneEnv(uint32_t address3ds_);
    virtual ~SceneEnv() = default;
    SceneEnv(const SceneEnv&) = delete;
    SceneEnv& operator=(const SceneEnv&) = delete;

    virtual void reset();                       // slot +0x00: 0x001B8B1C
    virtual void read(const ByamlIter& entry);  // slot +0x04: 0x001B8290

    // 0x001B8114: the color set the entry names ("clr", at +0x2B0): World's Byaml/ColorSet/<name> loaded into a
    // 0x2800-byte frame heap ("tmp") made at the end of the resource root's heap, read into the color block (0x0016A508)
    // and the heap destroyed. Nothing when the name is empty.
    void loadColorSet();

    uint32_t address3ds;                        // where the original's object is
    sead::FixedSafeString<64> name;             // +0x04 (vtable 0x006F5C98, as each string here)
    sead::FixedSafeString<64> characters[3];    // +0x50: "ch0" to "ch2", model files
    sead::FixedSafeString<64> backgrounds[3];   // +0x134: "bg0" to "bg2"
    sead::FixedSafeString<64> fogs[2];          // +0x218: "fog0", "fog1"
    sead::FixedSafeString<64> colorSet;         // +0x2B0: "clr"
    sead::FixedSafeString<64> postEffect;       // +0x2FC: "pe"
    float postEffectColor[4] = {0.0f, 0.0f, 0.0f, 1.0f};   // +0x348: "peclr"
    float ambient[4] = {0.0f, 0.0f, 0.0f, 1.0f};           // +0x358: "amb", each part held to 0..1
    float fixed[2][3] = {};                     // +0x368: "isfixed_ch", "isfixed" (left as the heap's memory until reset)
    EnvColors colors;                           // +0x380
    float effect[3] = {};                       // +0x568: "eft", kept only when its third part is not 0
    uint16_t m574 = 0;                          // +0x574: "sw"'s third int
    uint16_t m576 = 0;                          // +0x576: "sw"'s second int
    int8_t m578 = 0;                            // +0x578: "sw"'s first int, held to -1..5
    uint8_t m579 = 0;                           // +0x579: "sw"'s bool
    uint8_t postEffectFlags = 0;                // +0x57A: 1 "no_pe", 2 "peclr"
    uint8_t fixedFlags = 0;                     // +0x57B: a bit for each "isfixed" key there was
    uint8_t m57C = 0;                           // +0x57C: "isdark"
    uint8_t changed = 0;                        // +0x57D: set by every key the reader took
    uint8_t m57E = 1;                           // +0x57E
    uint8_t m57F = 0;                           // +0x57F: "darkbgsp"
    uint8_t follow = 0;                         // +0x580: "follow"
    int8_t kind = 0;                            // +0x581: 0 "cmn", 1 "crs", 2 "stg", 3 "obj"; below 0, found by the reader
    uint16_t m582 = 0;                          // +0x582
    uint8_t m584 = 0;                           // +0x584

    // Ours: whether reset has run (the fields it sets are the heap's memory until then) and whether the original's
    // +0x581 was set (only its owner sets it).
    bool wasReset = false;
    bool kindSet = false;
};

// The environment with a name of its own (made inline in 0x002738F4 and 0x00300BE4 over the base): its name at
// +0x588. Its slots (0x00387E0C, 0x00387D10) also take the entry's darkness: "isdark", "darkbgsp" and the name of a light
// set, "dlgt".
class NamedSceneEnv : public SceneEnv {
public:
    static constexpr uint32_t k3dsSize = 0x5D4;
    explicit NamedSceneEnv(uint32_t address3ds_) : SceneEnv(address3ds_) {}
    void reset() override;
    void read(const ByamlIter& entry) override;

    sead::FixedSafeString<64> envName;   // +0x588: "dlgt", "cmn_darkness.bch" until then
};

// 0x00300BE4: the environment the "_SW" lists fill (0x620 bytes): 32 halfwords at +0x5E0, counted at +0x5D4. Its slots
// (0x00300780, 0x0030059C) take the entry's list "areaId" into them, then the named one's.
class SwitchSceneEnv : public NamedSceneEnv {
public:
    static constexpr uint32_t k3dsSize = 0x620;
    explicit SwitchSceneEnv(uint32_t address3ds_) : NamedSceneEnv(address3ds_) {}
    void reset() override;
    void read(const ByamlIter& entry) override;

    // Whether it is for the room of that "UNQ" (inline in 0x00272E30, 0x00272FA4 and 0x00273210).
    bool isFor(int16_t unique) const {
        for (int32_t k = 0; k < count; ++k)
            if (numbers[k] == unique)
                return true;
        return false;
    }

    int32_t count = 0;            // +0x5D4
    int32_t capacity = 0x20;      // +0x5D8 (+0x5DC points at +0x5E0)
    int16_t numbers[32] = {};     // +0x5E0: for kind 3, the AssetSingleton::m7CB0s it is for
};

}  // namespace display
}  // namespace albw

#endif
