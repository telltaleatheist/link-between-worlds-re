// What a hit does to an enemy: a machine of 33 states, the same for every kind (docs/enemies.md, "What they share"). Its states' names
// are the binary's. Each state has a function that starts it, one for its frames and one that ends it, which is told the state that comes next.
//
// Its functions stand in one file for each part of the work, in the order of the blocks below; one not ported stops at its address.
#ifndef ALBW_GAME_ENEMIES_REACTIONS_H
#define ALBW_GAME_ENEMIES_REACTIONS_H

#include <cstdint>

#include "game/common/state_mgr.h"
#include "game/effect/effect_links.h"
#include "game/enemies/enemy.h"

namespace albw {

namespace display {
class LightCtrl;
}

namespace enemies {

// The states by their numbers: each one's name, the functions it has, and the addresses of the three, for the tests.
#define ALBW_REACTIONS(X) \
    X(None, None, 0x002ABD44, 0x002AB3DC, 0x002AB92C) \
    X(SandPillarLiftUp, SandPillarLiftUp, 0x002AF688, 0x002AEB10, 0x002AF644) \
    X(Comeback, Comeback, 0x002ACF44, 0x002AB61C, 0x002ACE74) \
    X(AttackBack, AttackBack, 0x002ADF60, 0x002AC3FC, 0x002ADF54) \
    X(Boyoyon, Boyoyon, 0x002ACBAC, 0x002AB2B4, 0x002B05E4) \
    X(HammerShockFreeze, HammerShockFreeze, 0x002AF894, 0x002AEEB4, 0x002AF84C) \
    X(TornadoFreeze, TornadoFreeze, 0x002AF168, 0x002AD8FC, 0x002AEDC0) \
    X(BoomerangHookshotFreeze, BoomerangHookshotFreeze, 0x002B1710, 0x002B0514, 0x002B1704) \
    X(SandRodFaint, SandRodFaint, 0x002AEA9C, 0x002AD088, 0x002AE9EC) \
    X(ShadowLinkFaint, ShadowLinkFaint, 0x002AF624, 0x002AE550, 0x002AF618) \
    X(DalianFaint, DalianFaint, 0x002AE1BC, 0x002AC924, 0x002AE0B0) \
    X(Launch, Launch, 0x002AC514, 0x002AAD94, 0x002AC420) \
    X(LaunchLava, Launch, 0x002AC514, 0x002AAD94, 0x002AC420) \
    X(SinkingSand, SinkingSand, 0x002AE460, 0x002ACBC4, 0x002AE14C) \
    X(ZeroKnockBack, ZeroKnockBack, 0x002AF4DC, 0x002ADDA0, 0x002AEE8C) \
    X(SmallKnockBack, SmallKnockBack, 0x002AF59C, 0x002ADF78, 0x002AF570) \
    X(KnockBack, KnockBack, 0x002AD8A0, 0x002AC268, 0x002AD730) \
    X(BigKnockBack, BigKnockBack, 0x002AE9F8, 0x002ACE08, 0x002AE9B8) \
    X(IceKnockBack, IceKnockBack, 0x002AEA54, 0x002ACF20, 0x002AE9E0) \
    X(IceFreeze, IceFreeze, 0x002AD758, 0x002ABFDC, 0x002AD6C0) \
    X(HammerFlatDie, HammerFlatDie, 0x002AF108, 0x002B074C, 0x002AED7C) \
    X(Fall, Fall, 0x002AB978, 0x002B20B0, 0x002AB828) \
    X(FallNoStruggle, Fall, 0x002AB978, 0x002B20B0, 0x002AB828) \
    X(FallToWater, Fall, 0x002AB978, 0x002B20B0, 0x002AB828) \
    X(FallToWaterNoStruggle, Fall, 0x002AB978, 0x002B20B0, 0x002AB828) \
    X(FallToLava, Fall, 0x002AB978, 0x002B20B0, 0x002AB828) \
    X(FallToLavaNoStruggle, Fall, 0x002AB978, 0x002B20B0, 0x002AB828) \
    X(FallToSinkingSand, Fall, 0x002AB978, 0x002B20B0, 0x002AB828) \
    X(FallToSinkingSandNoStruggle, Fall, 0x002AB978, 0x002B20B0, 0x002AB828) \
    X(DrinkPurple, DrinkPurple, 0x002AE214, 0x002AC998, 0x002AE0BC) \
    X(SpecialDieKnockBack, SpecialDieKnockBack, 0x002B0584, 0x002AF63C, 0x002B1638) \
    X(IceBreak, IceBreak, 0x004FB274, 0x002AB948, 0x002ACEE4) \
    X(HammerBreak, HammerBreak, 0x002AE274, 0x002ACA04, 0x002AE0E8)

class Reactions {
public:
    using EffectHandle = EffectPlayed;   // an effect it has going
    static constexpr uint32_t k3dsSize = 0x2C4;
    // --- it is made (reactions.cpp) ---
    enum State : int8_t {
#define ALBW_NUMBERED(name, functions, startAt, runAt, endAt) k##name,
        ALBW_REACTIONS(ALBW_NUMBERED)
#undef ALBW_NUMBERED
        kStates
    };

    explicit Reactions(Enemy& enemy);   // 0x002B2590: in the state None, which is told to the enemy (slot60)

    // What only sets its fields.
    void set2AED70(uint16_t to) { m1E2 = to; }   // 0x002AED70
    void set2AF604(uint16_t a, int32_t b);       // 0x002AF604: `m18C`, and `m18E` unless `b` is below 0
    void set2AFECC(int32_t a, int32_t b);        // 0x002AFECC: `m2A4` and `m2A6`; below 0 for the usual, as in the next three
    void set2B1448(int32_t a, uint16_t b, uint8_t c);   // 0x002B1448: of the part at +0x1F4: `m54`, bits more of `m60`, `m56`
    void set2B1FBC(int32_t a, uint16_t b);       // 0x002B1FBC: `m158`, and bits more of `m160`
    void set2B1FFC(int32_t a);                   // 0x002B1FFC: `m159`
    static float number2B04E8() { return 0.2f; }    // 0x002B04E8
    static uint32_t number2B2010() { return 2; }    // 0x002B2010

    // --- it is knocked back (reactions_blow.cpp) ---
    void startAttackBack();   // 0x002ADF60
    void runAttackBack();     // 0x002AC3FC
    void endAttackBack(int32_t next);     // 0x002ADF54
    void startBoyoyon();   // 0x002ACBAC
    void runBoyoyon();     // 0x002AB2B4
    void endBoyoyon(int32_t next);     // 0x002B05E4
    void startZeroKnockBack();   // 0x002AF4DC
    void runZeroKnockBack();     // 0x002ADDA0
    void endZeroKnockBack(int32_t next);     // 0x002AEE8C
    void startSmallKnockBack();   // 0x002AF59C
    void runSmallKnockBack();     // 0x002ADF78
    void endSmallKnockBack(int32_t next);     // 0x002AF570
    void startKnockBack();   // 0x002AD8A0
    void runKnockBack();     // 0x002AC268
    void endKnockBack(int32_t next);     // 0x002AD730
    void startBigKnockBack();   // 0x002AE9F8
    void runBigKnockBack();     // 0x002ACE08
    void endBigKnockBack(int32_t next);     // 0x002AE9B8
    void startIceKnockBack();   // 0x002AEA54
    void runIceKnockBack();     // 0x002ACF20
    void endIceKnockBack(int32_t next);     // 0x002AE9E0
    void startSpecialDieKnockBack();   // 0x002B0584
    void runSpecialDieKnockBack();     // 0x002AF63C
    void endSpecialDieKnockBack(int32_t next);     // 0x002B1638
    void takeBlow(const Blow& blow, int32_t a, int32_t b);   // 0x002AFA70: what is seen and heard of a blow
    void flyBack(float a, float b, uint32_t c, uint32_t d, int32_t e);   // 0x002AFEF0: a frame of being knocked back
    void startFlyBack(int32_t reaction);   // 0x002B0754

    // --- it is frozen, stunned, flattened or broken (reactions_held.cpp) ---
    void startHammerShockFreeze();   // 0x002AF894
    void runHammerShockFreeze();     // 0x002AEEB4
    void endHammerShockFreeze(int32_t next);     // 0x002AF84C
    void startTornadoFreeze();   // 0x002AF168
    void runTornadoFreeze();     // 0x002AD8FC
    void endTornadoFreeze(int32_t next);     // 0x002AEDC0
    void startBoomerangHookshotFreeze();   // 0x002B1710
    void runBoomerangHookshotFreeze();     // 0x002B0514
    void endBoomerangHookshotFreeze(int32_t next);     // 0x002B1704
    void startSandRodFaint();   // 0x002AEA9C
    void runSandRodFaint();     // 0x002AD088
    void endSandRodFaint(int32_t next);     // 0x002AE9EC
    void startShadowLinkFaint();   // 0x002AF624
    void runShadowLinkFaint();     // 0x002AE550
    void endShadowLinkFaint(int32_t next);     // 0x002AF618
    void startDalianFaint();   // 0x002AE1BC
    void runDalianFaint();     // 0x002AC924
    void endDalianFaint(int32_t next);     // 0x002AE0B0
    void startIceFreeze();   // 0x002AD758
    void runIceFreeze();     // 0x002ABFDC
    void endIceFreeze(int32_t next);     // 0x002AD6C0
    void startHammerFlatDie();   // 0x002AF108
    void runHammerFlatDie();     // 0x002B074C
    void endHammerFlatDie(int32_t next);     // 0x002AED7C
    void startDrinkPurple();   // 0x002AE214
    void runDrinkPurple();     // 0x002AC998
    void endDrinkPurple(int32_t next);     // 0x002AE0BC
    void startIceBreak();   // 0x004FB274
    void runIceBreak();     // 0x002AB948
    void endIceBreak(int32_t next);     // 0x002ACEE4
    void startHammerBreak();   // 0x002AE274
    void runHammerBreak();     // 0x002ACA04
    void endHammerBreak(int32_t next);     // 0x002AE0E8

    // --- it falls or sinks (reactions_fall.cpp) ---
    void startSinkingSand();   // 0x002AE460
    void runSinkingSand();     // 0x002ACBC4
    void endSinkingSand(int32_t next);     // 0x002AE14C
    void startFall();   // 0x002AB978, and the seven other falls
    void runFall();     // 0x002B20B0
    void endFall(int32_t next);     // 0x002AB828
    uint32_t startFall(int32_t a, const float place[3], uint32_t b, int32_t c);   // 0x002AD0E4: whether it falls, and how

    // --- it is thrown up and comes back (reactions_thrown.cpp) ---
    void startSandPillarLiftUp();   // 0x002AF688
    void runSandPillarLiftUp();     // 0x002AEB10
    void endSandPillarLiftUp(int32_t next);     // 0x002AF644
    void startComeback();   // 0x002ACF44
    void runComeback();     // 0x002AB61C
    void endComeback(int32_t next);     // 0x002ACE74
    void startLaunch();   // 0x002AC514, and LaunchLava
    void runLaunch();     // 0x002AAD94
    void endLaunch(int32_t next);     // 0x002AC420
    void throwUp(float a, int32_t b, uint32_t c, int32_t d);   // 0x002B0D7C
    void flyUp(float a, int32_t b);   // 0x002B193C

    // --- what they share (reactions_shared.cpp) ---
    void startNone();   // 0x002ABD44: nothing happens to it: told to the enemy, whose next reaction may be asked for anew
    void runNone() { call2AB3E0(); }   // 0x002AB3DC: runs on into that
    void endNone(int32_t next);     // 0x002AB92C: told to the enemy (slot64)
    static uint32_t call2AB248(const float place[3], float* deep, uint32_t a);   // 0x002AB248: what water, lava or sand there is, 0 to 3, and how deep; 4 for none
    static uint32_t isHeldOff(const uint16_t& weapons, int32_t weapon);   // 0x002AB2D8: whether the bit of a weapon is set, by a table of its own
    void call2AB3E0();   // 0x002AB3E0: a frame of being stunned, when it is
    void call2ABDB0(int32_t a);   // 0x002ABDB0: the stun ended; with `a` it may hurt again
    // 0x002ABDE8: the reaction started for what hit, going `way`; with `now` 0 the one that runs may keep it out, and 0 ends it.
    bool start(uint32_t reaction, const HitRecord* hit, const float* way, uint8_t a, uint32_t b, int32_t now);
    static void playDamageSounds(Enemy& enemy, const Blow& blow);   // 0x002ABEC8
    void stopEffects();   // 0x002AC2D4: its three effects told to go
    void call2AC858(float a);   // 0x002AC858: less of its push into the wall it is against, down to `a` of it
    static bool isInWater(const float place[3]);   // 0x002ACC68: 0x002AB248 but 4
    static void showBlow(const Blow& blow);   // 0x002ACC88: the flash of light some blows give
    void call2ACD14(int32_t a, int32_t b);   // 0x002ACD14: the end of a frame; once `m28` is full, a fall (`a`), None or Comeback (`b`)
    static uint32_t call2ACDFC();   // 0x002ACDFC: 0xB4
    static uint32_t call2ACE00();   // 0x002ACE00: 0xB4
    void startStun(int32_t frames, int32_t a);   // 0x002AD550: stunned for `frames`; with `a` the enemy's `m73C` runs as long
    void tellEnd(uint32_t reaction, uint32_t a, uint8_t weapon, uint8_t element, int32_t b);   // 0x002AD658: slot64 with its blow
    void takeLife(int32_t weapon);   // 0x002ADE0C
    void tellStart(uint32_t reaction, uint8_t weapon, uint8_t element, uint32_t a);   // 0x002ADFE4: slot60 with its blow
    static void showHit(Enemy& enemy, const Blow& blow);   // 0x002AE594: "ReactStab", turned the way the blow came
    // 0x002AE620: "ReactCut" where the blow was, or over `place`, turned toward Link.
    static void showHitAt(Enemy& enemy, const Blow& blow, const float* place);
    static void showGuard(Enemy& enemy, const float place[3]);   // 0x002AE72C: "ReactInvalid"
    void begin();   // 0x002AE780: what the starts of the states share
    void call2AED24();   // 0x002AED24
    static void set2AED68(Enemy& enemy, uint16_t to);   // 0x002AED68
    static void showGuarded(Enemy& enemy, const float place[3], int32_t weapon);   // 0x002AF530: showGuard at the weapon's height
    static void set2AF5FC(Enemy& enemy, uint16_t a, int32_t b);   // 0x002AF5FC
    static const Color& tintFirst();    // 0x002AF82C, 0x002AF830: what an enemy's models are tinted with while it is hit so
    static const Color& tintSecond();   // 0x002AF83C, 0x002AF840
    static void set2AFEC4(Enemy& enemy, int32_t a, int32_t b);   // 0x002AFEC4
    void startAsBlow(int32_t reaction, int32_t weapon);   // 0x002B05F0
    void set2B06B8(float a, float b, uint8_t c, uint8_t d, int32_t e, int32_t f, uint8_t g, uint16_t h);   // 0x002B06B8
    static void set2B1440(Enemy& enemy, int32_t a, uint16_t b, uint8_t c);   // 0x002B1440
    uint32_t call2B1470();   // 0x002B1470: whether it has begun to fall, looked for when due
    // 0x002B1514: "ReactCut" over `place`, `by` of the way toward Link. Its other entry, 0x002B1510, falls into it.
    static void showCut(Enemy& enemy, const float place[3], float by);
    void endAsBlow(uint32_t a, uint32_t weapon);   // 0x002B1644
    static void set2B1FB4(Enemy& enemy, int32_t a, uint16_t b);   // 0x002B1FB4
    static void set2B1FDC(Enemy& enemy, int32_t a);   // 0x002B1FDC
    void set2B1FE4(int32_t a);   // 0x002B1FE4
    static void set2B1FF4(Enemy& enemy, int32_t a);   // 0x002B1FF4
    static uint32_t call2B200C();   // 0x002B200C: 2
    bool runState();   // 0x002B2018

    // --- the fields ---
    // The part flyUp and throwUp work on (0x64 bytes; 0x002AC790).
    struct Part1F4 {
        Counter m00;               // +0x00
        Counter m0C;               // +0x0C
        float m18 = 0.0f;          // +0x18
        float m1C = 0.0f;          // +0x1C
        float m20 = 0.0f;          // +0x20
        uint32_t m24 = 0;          // +0x24: an angle
        Counter m28;               // +0x28
        uint8_t m34 = 0;           // +0x34
        Counter m38;               // +0x38
        float m44[3] = {};         // +0x44
        uint8_t m50 = 0xFF;        // +0x50
        uint8_t m51 = 0xFF;        // +0x51
        uint8_t m52 = 0xFF;        // +0x52
        uint8_t m53 = 0xC;         // +0x53
        uint8_t m54 = 4;           // +0x54
        uint8_t m55 = 2;           // +0x55
        uint8_t m56 = 0;           // +0x56
        uint8_t m57 = 1;           // +0x57
        float m58 = 0.3f;          // +0x58
        float m5C = 0.0f;          // +0x5C
        uint16_t m60 = 0;          // +0x60: flags
    };

    StateMgr<Reactions> state;     // +0x00: which runs, and since how many frames
    uint8_t m24 = 0;               // +0x24
    Counter m28{0, 0xFFFF, 1.0f / 65535.0f};   // +0x28: of the state's frames
    Enemy* enemy = nullptr;        // +0x34
    uint16_t m38 = 0;              // +0x38: flags
    uint8_t m3A = 0;               // +0x3A: flags; bit 0: the state's frames are run (runState)
    float m3C[3] = {};             // +0x3C: how it moves, a frame, while a state runs, in place of its own speed
    float m48[3] = {1.0f, 1.0f, 1.0f};   // +0x48: how big its model is
    uint32_t m54 = 0;              // +0x54: an angle
    float m58[3] = {1.0f, 1.0f, 1.0f};   // +0x58: how its model is stretched
    uint8_t m64 = 0;               // +0x64
    int32_t m68 = 0;               // +0x68
    int32_t m6C = 0;               // +0x6C
    float m70[3] = {};             // +0x70
    Counter m7C;                   // +0x7C
    float m88 = 1.0f;              // +0x88: the enemy's `m4CC`, kept
    uint32_t m8C = 0;              // +0x8C: its `m58C`, kept
    uint32_t m90 = 0;              // +0x90: its angle (+0x3E8), kept
    float m94[3] = {};             // +0x94
    float mA0 = 1.0f;              // +0xA0: its `heightFromAbove`, kept
    uint8_t mA4 = 0;               // +0xA4: left unset, as are +0x1B4 to +0x1BF and +0x2C0 (docs/fixes.md)
    Blow blowNow;                  // +0xA8: the last blow it was given
    Blow blow;                     // +0xEC: that, as it was when the state began
    Counter m130;                  // +0x130
    Counter m13C;                  // +0x13C
    Counter m148;                  // +0x148
    uint32_t m154 = 0;             // +0x154: an angle
    uint8_t m158 = 4;              // +0x158
    uint8_t m159 = 2;              // +0x159
    int32_t m15C = -1;             // +0x15C
    uint16_t m160 = 0;             // +0x160: flags
    float m164 = 1.0f;             // +0x164
    Counter m168;                  // +0x168
    int32_t m174 = 0;              // +0x174: the enemy's `m500`, kept as it is launched
    float m178 = 0.0f;             // +0x178: its height (+0x3D4) then
    float m17C = 0.0f;             // +0x17C
    Counter m180;                  // +0x180
    uint16_t m18C = 0xFFFF;        // +0x18C
    uint8_t m18E = 0xFF;           // +0x18E
    float m190 = 0.0f;             // +0x190
    Counter m194;                  // +0x194
    uint16_t m1A0 = 0;             // +0x1A0
    uint16_t m1A2 = 0;             // +0x1A2
    uint8_t m1A4 = 0;              // +0x1A4
    float m1A8 = 0.0f;             // +0x1A8
    int32_t m1AC = 0;              // +0x1AC: its `m500`, kept as it falls
    float m1B0 = 0.0f;             // +0x1B0: its height then
    float m1B4[3] = {};            // +0x1B4
    float m1C0 = 0.0f;             // +0x1C0
    uint8_t m1C4 = 0;              // +0x1C4
    Counter m1C8;                  // +0x1C8
    Counter m1D4;                  // +0x1D4
    uint16_t m1E0 = 0;             // +0x1E0
    uint16_t m1E2 = 0xFFFF;        // +0x1E2
    float m1E4 = 0.0f;             // +0x1E4
    uint8_t m1E8 = 0;              // +0x1E8
    uint32_t m1EC = 0;             // +0x1EC: an angle
    float m1F0 = 1.0f;             // +0x1F0
    Part1F4 m1F4;                  // +0x1F4
    float m258[3] = {};            // +0x258
    uint8_t m264 = 0xFF;           // +0x264
    uint8_t m265 = 0xFF;           // +0x265
    uint8_t m266 = 0;              // +0x266
    Counter m268;                  // +0x268: of being stunned
    float m274 = 1.0f;             // +0x274
    int32_t m278 = 0;              // +0x278
    int32_t m27C = 0;              // +0x27C
    Counter m280;                  // +0x280
    Counter m28C;                  // +0x28C
    Counter m298;                  // +0x298
    uint16_t m2A4 = 0xB4;          // +0x2A4
    uint16_t m2A6 = 0x3C;          // +0x2A6
    EffectHandle effects[3];       // +0x2A8
    uint16_t m2C0 = 0;             // +0x2C0
};

// What the reactions ask of code that is not ported, or of the sound and effect systems: the game's by default, the
// tests' while they run.
struct ReactionParts {
    uint32_t (*waterAt)(const float place[3], float* height, uint32_t a);                    // 0x00392E48
    bool (*effectAlive)(const Reactions::EffectHandle& handle);                              // 0x005811E8
    void (*playKept)(ActorEffects& effects, Reactions::EffectHandle& handle, const char* name);   // 0x00352128
    void (*placeEffect)(PoolEntry40& effect, const float matrix[12]);                        // 0x004A2D1C
    void (*placeEffectAt)(PoolEntry40& effect, const float place[3]);                        // 0x004A2F38
    void (*sound)(Enemy& enemy, const char* name);                                           // 0x001507D8
    void (*soundOfBlow)(Enemy& enemy, const char* name, const Blow& blow);                   // 0x0014DBF4
    void (*takeHit)(Blow& blow, float height, const HitRecord& hit, const float* way, uint8_t a, uint32_t b);   // 0x004F5390
    void (*flash)(display::LightCtrl* light, uint32_t kind, const float place[3]);           // 0x0026F4EC
    void (*flashRebound)(const float place[3], uint8_t which);                               // 0x0014FF58
    uint32_t (*fall)(Reactions& reactions);                                                  // 0x002AD0E4, of its own accord
    void (*takeBlow)(Reactions& reactions, const Blow& blow, int32_t a, int32_t b);          // 0x002AFA70
    void (*hurtNoOne)(Enemy& enemy);                                                         // 0x004FB2F0
    void (*hurtAgain)(Enemy& enemy);                                                         // 0x004FBCC0
    void (*playOnce)(Enemy& enemy, int32_t which, int32_t frames, int32_t always);           // 0x004FC07C
    void (*poseNow)(Enemy& enemy);                                                           // 0x004F7CE4
    void (*colorModels)(Enemy& enemy, int32_t which);                                        // 0x004F95A0
    void (*fallSpeed)(Enemy& enemy, float* speed);                                           // 0x004FB0D8
};
extern ReactionParts gReactionParts;

}  // namespace enemies
}  // namespace albw

#endif
