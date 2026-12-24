// What Link's own step (player_step.cpp; docs/link.md, "His step, as ported") gives to what it calls, and what of that is not ported.
#ifndef ALBW_GAME_PLAYER_PLAYER_STEP_H
#define ALBW_GAME_PLAYER_PLAYER_STEP_H

#include <cstdint>

#include "game/player/player.h"

namespace albw {
namespace player {

class FlatLink;

// What the search for a wall is given (0xA4 bytes on the 3DS).
struct WallSearch {
    static constexpr int32_t kMost = 4;

    float at[3] = {};                // +0x00: where he is, a little above; flat, his place on the wall
    float axes[3][3] = {};           // +0x0C: his model's three axes; flat, the wall's
    float moves[2] = {};             // +0x30: flat, how he moves along the wall and up it
    float m38[3] = {};               // +0x38
    float m44 = 0.95f;               // +0x44
    float m48 = 0.0f;                // +0x48
    float m4C = 1.94f;               // +0x4C
    float m50[2] = {0.85f, 0.85f};   // +0x50
    float m58[2] = {1.0f, 1.0f};     // +0x58
    float m60 = 0.98f;               // +0x60
    uint32_t m64[2] = {};            // +0x64
    float m6C = 0.8f;                // +0x6C
    float m70 = 1.0f;                // +0x70
    int32_t count = 0;               // +0x74: of a list whose room is its own
    int32_t room = kMost;            // +0x78
    uint32_t list[kMost] = {};       // +0x80 (+0x7C points to it); the 3DS leaves it as the stack had it (FIX (A))
    uint32_t m90 = 0;                // +0x90: PlayerPart604's +0x30
    uint8_t m94 = 0;                 // +0x94: flat, he is in the state 0x5F
    uint8_t m95 = 0;                 // +0x95: flat, the fissure's crossing
    uint8_t flat = 0;                // +0x96
    uint8_t free = 0;                // +0x97: PlayerPart604's +0x16C
    const float* moved = nullptr;    // +0x98: free, how far he came in this step
    uint32_t* m9C = nullptr;         // +0x9C: flat, the contacts' +0x3BA4
    int32_t* mA0 = nullptr;          // +0xA0: flat, their +0x3BA8
};

// What the faces about him are gathered by (0x3C bytes).
struct FacesQuestion {
    uint32_t number = 0;                          // +0x0C: his: what is his own is left out
    uint32_t kinds = 0x5BF;                       // +0x14
    const float* to = nullptr;                    // +0x1C
    const float* from = nullptr;                  // +0x20
    float m2C[4] = {2.0f, 0.0f, 0.85f, 0.0f};     // +0x2C
};

// The line down to the floor (0x3C bytes).
struct FloorQuestion {
    PlayerPart604::Asked* asked = nullptr;   // +0x04
    const float* to = nullptr;               // +0x1C
    const float* from = nullptr;             // +0x20
    uint8_t m28 = 1;                         // +0x28
};

// What the step calls that is not ported: each stops at its address, but for the search (`search`, below). The tests put their own
// answers in their place.
struct StepParts {
    void (*gatherFaces)(const FacesQuestion& question);                                   // 0x004A8564, with 0xFF and 0
    bool (*line)(const FloorQuestion& question);                                          // 0x004A8030, with the layers 0xF
    void (*stand)(PlayerPart604::Ground& ground, const TouchContact& on, int32_t below);  // 0x0038ADC0
    void (*balls)(PlayerPart604& moves, int32_t a, int32_t b);                            // 0x00341D28
    void (*ballsAndEdge)(PlayerPart604& moves);                                           // 0x0034097C
    void (*corner)(PlayerPart604& moves);                                                 // 0x00341458
    void (*groundSound)(uint8_t kind);                                                    // 0x004EAA74, on the sound system
    // 0x001EA96C. A stand-in until it is ported, and no fix: while the save's flag 0xFA is off he can't go into walls, so none is looked
    // for and there is none; with it on, it stops. docs/link.md, "The wall he can't enter yet".
    void (*search)(PlayerContacts& found, WallSearch& search);
    // Flat on a wall
    void (*flatMove)(PlayerPart604& moves);                                                     // 0x003408B4
    void (*flatPlace)(PlayerPart604& moves);                                                    // 0x00341C30
    void (*flatTurn)(const WallWay& wall, float out[3], const float at[3], const WallWay& to);   // 0x001E44C4
    void (*flatSize)(FlatLink& flat, WallSearch& search, int32_t state, int32_t side, float speed, uint16_t kind);   // 0x002D3194
    void (*flatMade)(FlatLink& flat);                                                           // 0x002D18BC
    bool (*flatAhead)(PlayerContacts& found, float out[3], int32_t side, float far);            // 0x001E9098
};
extern StepParts gStepParts;

}  // namespace player
}  // namespace albw

#endif
