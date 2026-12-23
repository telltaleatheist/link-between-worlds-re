// Link himself: the actor "PlayerObject" (0x728 bytes on the 3DS), made by 0x001DEA54, with the small parts of his that are
// structures of their own (docs/link.md, "How he is made"). The binary has no type names; these names are ours, and mXX is a
// member at +0xXX whose meaning is not known.
#ifndef ALBW_GAME_PLAYER_PLAYER_H
#define ALBW_GAME_PLAYER_PLAYER_H

#include <cfloat>
#include <cstdint>

#include "crt/arm_float.h"
#include "game/common/actors.h"
#include "game/sead/obj_array.h"
#include "game/sead/ptr_array.h"

namespace albw {

class LinkModel;
struct ActorShadow;
namespace display {
class ModelInstance;
}

namespace player {

class EffectSlot;
class HitReceiver;
class PlayerPart5F8;
class PlayerPart5FC;
class PlayerPart610;
class PlayerPart618;
class SlitImage;
class StateMachine;
class Player;

// What he has, and how good (at his +0x40C, 0x18C bytes): every effect slot's owner. On the 3DS +0x04 to +0x1C, +0xFE and +0x100
// are left as the heap had them.
struct PlayerItems {
    static constexpr int32_t kItems = 0x2D;
    PlayerItems() = default;     // the tests' own
    void setUp(Player* owner);   // 0x00255D48

    // 0x002557A0, when a kind of place is made ready: the kind's two bytes, and with `own` what dropKind kept.
    void prepareKind(bool own);
    // 0x00255070, when a kind of place is dropped: two of its bytes kept by the kind and cleared, and what it has at +0x04 to
    // +0x1C let go of when there is something (+0x20).
    void dropKind();

    Player* m00 = nullptr;      // +0x00: whose it is
    uint32_t m04[5] = {};       // +0x04
    uint32_t m18 = 0;           // +0x18
    int8_t m1C = -1;            // +0x1C: which of his button slots, -1 for none
    uint8_t m20 = 0;            // +0x20
    uint8_t m21 = 0;            // +0x21
    uint8_t m24 = 0;            // +0x24: keys the play screen shows after those of the next
    uint8_t m25 = 0;            // +0x25: keys it shows first
    int32_t m28[kItems] = {};   // +0x28: how good each item of his is, by its number (0x0055696C)
    uint32_t mDC[5] = {};       // +0xDC: +0x04 on, as it was let go of
    uint16_t mF0 = 0;           // +0xF0
    uint32_t mF4 = 0;           // +0xF4
    uint8_t mF8[6] = {};        // +0xF8
    uint16_t m102 = 0;          // +0x102
    uint32_t m104 = 0;          // +0x104
    uint32_t m108 = 0;          // +0x108
    uint8_t m10C[0x40] = {};    // +0x10C: +0x24, by the kind of place left (below 0x20)
    uint8_t m14C[0x40] = {};    // +0x14C: +0x25, the same
};

// His way on a wall (at his +0x5AC, 0x48 bytes). On the 3DS what follows +0x14 is left as the heap had it.
struct WallWay {
    void reset();   // 0x001E45E0
    // Whether +0x04 is not exactly 1.0 (its bits compared): he is flat on a wall.
    bool flat() const { return albw_f32_bits(m04) != 0x3F800000u; }

    uint8_t m00[4] = {};                 // +0x00
    float m04 = 1.0f;                    // +0x04: not 1 while Link is flat on a wall (not checked in play)
    float m08[3] = {0.0f, 0.0f, 1.0f};   // +0x08: a way; the camera takes its own from its x and z then
    uint32_t m14 = 0;                    // +0x14
    float m18[3] = {};                   // +0x18
    // Two more, the wall's to either side of him by how the camera uses them (0x0034CE10): not checked in play.
    float m24[3] = {};                   // +0x24
    float m30[3] = {};                   // +0x30
    float m3C[3] = {};                   // +0x3C
};

// One thing he touches (0x9C bytes). Only what the making writes (0x001FE4E0) is here.
struct PlayerContact {
    float m6C[5] = {};   // +0x6C
    uint8_t m90 = 1;     // +0x90
    uint8_t m91 = 0;     // +0x91
    uint8_t m92 = 0;     // +0x92
};

// What he touches as he moves (his +0x5F4, 0x3DC8 bytes, no vtable).
struct PlayerContacts {
    static constexpr uint32_t k3dsSize = 0x3DC8;
    static constexpr int32_t kMost = 0x30;
    struct List {
        int32_t count = 0;            // +0x00
        int32_t room = kMost;         // +0x04
        PlayerContact* data = items;  // +0x08
        PlayerContact items[kMost];   // +0x0C
    };
    PlayerContacts() { m3BB4.ptrs = m3BC0; m3BB4.ptrNumMax = 0x80; }   // 0x001FE6C8
    PlayerContacts(const PlayerContacts&) = delete;
    PlayerContacts& operator=(const PlayerContacts&) = delete;

    sead::OffsetList lists08[2];                     // +0x08: their nodes are at +0x70 and +0x78 of what they hold
    float m30[3] = {};                               // +0x30: the place 0x001E97D8 turns about
    float m54[3] = {};                               // +0x54: the axis it turns about
    float m7C[3] = {FLT_MAX, FLT_MAX, FLT_MAX};      // +0x7C: a box with nothing in it
    float m88[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};   // +0x88
    float m94[3] = {0.0f, 0.0f, 0.0f};               // +0x94
    float mA0 = 0.0f;                                // +0xA0
    List mA4;                                        // +0xA4
    List m1DF0;                                      // +0x1DF0
    uint32_t m3B3C = 0;                              // +0x3B3C
    float m3B40[3] = {};                             // +0x3B40: the fissure's place (UraOmoteIn sets it)
    float m3B4C[3] = {};                             // +0x3B4C: kind 14's +0x18 turns it round, with +0x3B64
    float m3B58[3] = {};                             // +0x3B58
    float m3B64[3] = {};                             // +0x3B64: a way the action button reads
    uint32_t m3BA4 = 0;                              // +0x3BA4
    uint16_t m3BAC = 0x1F;                           // +0x3BAC
    sead::PtrArrayImpl m3BB4 = {0, 0, nullptr};      // +0x3BB4
    void* m3BC0[0x80] = {};                          // +0x3BC0: its room
    uint8_t m3DC0 = 1;                               // +0x3DC0
    uint8_t m3DC1 = 0;                               // +0x3DC1
};

// What stands for him while he is a painting, and the ground he is on (his +0x604, 0x53C bytes): its maker 0x003441F0 is not
// ported. Only what is read by what is ported is here.
class PlayerPart604 {
public:
    static constexpr uint32_t k3dsSize = 0x53C;
    // A matrix past a model instance's own members, which the fissure's crossing writes.
    struct Matrix1F0 {
        float m1F0[12] = {};   // +0x1F0
    };
    struct Part28 {
        display::ModelInstance* m08 = nullptr;   // +0x08: his flat model
        Matrix1F0* more = nullptr;               // the same object's +0x1F0
    };
    Part28* m28 = nullptr;   // +0x28
    float m54 = 0.0f;        // +0x54: half of how far in front of a painting what can hit it stands (HitReceiver::step)
    uint32_t m5C = 0;        // +0x5C: an angle, for the camera
    uint8_t m166 = 0;        // +0x166: kind 14 clears it each frame and sets it when it ends
    uint8_t m168 = 0;        // +0x168: with +0x324's bits 1 and 8 clear and this 0, BoomerangWait ends
    uint8_t m16B = 0;        // +0x16B: nonzero, Link stands where he burns (0x0028FA44)
    float m170[3] = {};      // +0x170: a vector, compared with the way Link faces
    uint8_t m324 = 0;        // +0x324: flags (bits 1 and 8: BoomerangWait goes on)
    uint32_t m328 = 0;       // +0x328: flags (0x80: with +0x33C, Link is in deep water)
    uint8_t m33C = 0;        // +0x33C
    uint8_t m4B8 = 0;        // +0x4B8: nonzero, Link falls (state 0x11)
    float m4E4[3] = {};      // +0x4E4: what the camera is told (0x00556A80)
    float m4F4 = 0;          // +0x4F4: with +0x4F8, set by 0x003408A4 at the end of kind 0's frame
    uint32_t m4F8 = 0;       // +0x4F8
    float m510[3] = {};      // +0x510: a push kind 0's KokkoJump sets
    uint8_t m528 = 0;        // +0x528
    uint8_t m52A = 0;        // +0x52A: the fissure's crossing sets it
    uint8_t m52B = 0;        // +0x52B: kind 0 sets it when Link jumps (0x00347FE8) and clears it when he leaves
    uint8_t m52C = 0;        // +0x52C: ZeldaScroll sets it each frame
};

// A thing he has on a button (12 bytes; 0x002D4678): the three at his +0x694.
struct ButtonSlot {
    // 0x002D4404: his slot number `i`. Of a number that is none of the three, +0x05 is left as it is.
    void setUp(Player* owner, int8_t i);

    Player* player = nullptr;   // +0x00
    int8_t number = -1;         // +0x04
    int8_t m05 = -1;            // +0x05: the item's number
    uint8_t m06 = 0xFE;         // +0x06
    uint8_t m07 = 0;            // +0x07: usable this frame
    uint8_t m08 = 0;            // +0x08
    uint8_t m09 = 0;            // +0x09
};

// A point of a rail (kind 21's 0x001E6720 reads its place).
struct RailPoint {
    float m18[3] = {};   // +0x18
};
// A rail: its points and their count.
struct Rail {
    uint32_t m20 = 0;            // +0x20: how many points (none: 0)
    RailPoint** m28 = nullptr;   // +0x28: the points
};
// The rail he follows (at his +0x6E4, 0x28 bytes; 0x001E6898): kind 21's FlowRailMove.
struct PlayerRail {
    Rail* m00 = nullptr;                 // +0x00
    float m04[3] = {0.0f, 0.0f, 0.0f};   // +0x04
    uint32_t m10[3] = {};                // +0x10
    float m1C = 0.0f;                    // +0x1C
    int8_t m20 = 0;                      // +0x20: negative, no point
    uint8_t m21[6] = {};                 // +0x21
    uint8_t m27 = 1;                     // +0x27
};

class Player final : public Actor006F64F4 {   // vtables 0x006D1A88 and, at +0x320, 0x006D1AE4
public:
    static constexpr uint32_t k3dsSize = 0x728;
    static constexpr int32_t kSlots = 25;

    // 0x001DEA54. FIX (A): what is not there, or has no room, is used through null where the original uses it.
    explicit Player(const Placement& record_);
    // One the tests make outside any heap, with nothing made.
    Player() = default;
    ~Player() override;   // 0x001DF43C: the sound system lets go of him

    // 0x0060456C, his kind's maker: he is made in the current heap; null without room.
    static Actor* make(const Placement& record);

    void startEffects() override;   // 0x001DBEE4: his effects and sounds, on his model
    void calc() override;                                 // 0x001DE420, not ported
    void goAway(int32_t how, uint32_t number) override;   // 0x001DB544, not ported
    void told(Object0070B728Part44* event) override;      // 0x001DD334, not ported
    void slot44(int32_t a, int32_t b) override;           // 0x001DC804, not ported

    // 0x001DBD7C, when a kind of place is made ready. FIX (A): what is not there is used through null.
    static void prepareKind(Player* self);
    // 0x00292770, which runs on into 0x002927A0, as his world ends: the state 0 asked for, and a frame of his state machine.
    static void stand(Player* self);
    // 0x0052EB40: which of his button slots has the item `item`, or -1.
    int8_t slotWith(int8_t item) const;
    // 0x0052E5E4: whether one of the three has it.
    static bool hasItem(const Player* player, int32_t item);

    PlayerItems part40C;                 // +0x40C
    uint8_t m598 = 0;                    // +0x598: how many quarters of a heart he has left; zero, a hit is not taken
    uint8_t m599 = 0;                    // +0x599: how many he can have
    uint8_t m59A = 0;                    // +0x59A
    float m59C[4] = {};                  // +0x59C: a speed (each state action keeps a pointer to it)
    WallWay m5AC;                        // +0x5AC
    PlayerContacts* m5F4 = nullptr;      // +0x5F4
    PlayerPart5F8* m5F8 = nullptr;       // +0x5F8: what kind 0's item checks are given (its +0x10)
    PlayerPart5FC* m5FC = nullptr;       // +0x5FC
    LinkModel* model = nullptr;          // +0x600
    PlayerPart604* m604 = nullptr;       // +0x604
    HitReceiver* m608 = nullptr;         // +0x608
    ActorShadow* m60C = nullptr;         // +0x60C
    PlayerPart610* m610 = nullptr;       // +0x610
    StateMachine* m614 = nullptr;        // +0x614
    PlayerPart618* m618 = nullptr;       // +0x618: kind 14's stairs keep its +0x30 at least 1
    SlitImage* m61C = nullptr;           // +0x61C
    uint32_t m620 = 0;                   // +0x620: an actor's number (what it is in play is not traced)
    uint32_t m624 = 0;                   // +0x624: another's (the Sand Rod's sand)
    uint32_t m628 = 0;                   // +0x628: the Ice Rod's shot's number
    uint32_t m62C = 0;                   // +0x62C: the boomerang's number
    EffectSlot* m630[kSlots] = {};       // +0x630 to +0x690 (effect_slots.h)
    ButtonSlot m694[3];                  // +0x694
    uint8_t m6B9 = 0, m6BA = 0, m6BB = 0, m6BC = 1, m6BD = 0, m6BE = 0;   // +0x6B9
    uint8_t m6BF = 0;                    // +0x6BF: set, kind 21 leaves his look as it is when he has nothing to look at
    uint8_t m6C0 = 0, m6C1 = 0, m6C2 = 0, m6C3 = 0, m6C4 = 0, m6C5 = 0, m6C6 = 0, m6C7 = 0, m6C8 = 0;   // +0x6C0
    float m6CC = FLT_MAX;                // +0x6CC
    float m6D0 = 1.0f;                   // +0x6D0
    uint32_t m6D4 = 0;                   // +0x6D4
    uint32_t m6DC = 0;                   // +0x6DC
    PlayerRail m6E4;                     // +0x6E4
    float m70C[3] = {0.0f, 0.0f, 0.0f};  // +0x70C
    float m718 = 0.07f;                  // +0x718
    uint32_t m71C = 0;                   // +0x71C: the angle he looked at as he was made
    float m720 = -9999.0f;               // +0x720
    float m724 = 0.0f;                   // +0x724

    // The slot at +`at`.
    EffectSlot*& slotAt(uint32_t at) { return m630[(at - 0x630) / 4]; }

private:
    void makeSlots();
};

// What the making of Link and his taking out call that is not ported: each stops at its address. The tests put their own answers in their place.
struct PlayerParts {
    PlayerPart604* (*makePart604)(void* block, Player* player);   // 0x003441F0, in 0x53C bytes
    void (*stepMachine)(StateMachine& machine, HitReceiver* hits);   // 0x002927A0 with 1, a frame of his machine: ported, but
                                                                  // what it calls is not (gameHost)
};
extern PlayerParts gPlayerParts;

class StateMachineHost;
class EffectSlotHost;
// What the game gives Link's state machine and his effect slots for what they call.
StateMachineHost& gameHost();
EffectSlotHost& gameSlotHost();

}  // namespace player
}  // namespace albw

#endif
