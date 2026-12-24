// What a hit does to an enemy: a machine of 33 states, the same for every kind (docs/enemies.md, "What they share"). Its states' names
// are the binary's. Each state has a function that starts it, one for its frames and one that ends it.
//
// Its functions stand in one file for each part of the work, in the order of the blocks below; one not ported stops at its address.
#ifndef ALBW_GAME_ENEMIES_REACTIONS_H
#define ALBW_GAME_ENEMIES_REACTIONS_H

#include <cstdint>

namespace albw {
namespace enemies {

struct Blow;
class Enemy;

class Reactions {
public:
    static constexpr uint32_t k3dsSize = 0x2C4;
    // --- it is made (reactions.cpp) ---
    explicit Reactions(Enemy& enemy);   // 0x002B2590
    // One the tests make, with nothing set.
    Reactions() = default;

    // --- it is knocked back (reactions_blow.cpp) ---
    void startAttackBack();   // 0x002ADF60
    void runAttackBack();     // 0x002AC3FC
    void endAttackBack();     // 0x002ADF54
    void startBoyoyon();   // 0x002ACBAC
    void runBoyoyon();     // 0x002AB2B4
    void endBoyoyon();     // 0x002B05E4
    void startZeroKnockBack();   // 0x002AF4DC
    void runZeroKnockBack();     // 0x002ADDA0
    void endZeroKnockBack();     // 0x002AEE8C
    void startSmallKnockBack();   // 0x002AF59C
    void runSmallKnockBack();     // 0x002ADF78
    void endSmallKnockBack();     // 0x002AF570
    void startKnockBack();   // 0x002AD8A0
    void runKnockBack();     // 0x002AC268
    void endKnockBack();     // 0x002AD730
    void startBigKnockBack();   // 0x002AE9F8
    void runBigKnockBack();     // 0x002ACE08
    void endBigKnockBack();     // 0x002AE9B8
    void startIceKnockBack();   // 0x002AEA54
    void runIceKnockBack();     // 0x002ACF20
    void endIceKnockBack();     // 0x002AE9E0
    void startSpecialDieKnockBack();   // 0x002B0584
    void runSpecialDieKnockBack();     // 0x002AF63C
    void endSpecialDieKnockBack();     // 0x002B1638
    void takeBlow(const Blow& blow, int32_t a, int32_t b);   // 0x002AFA70: what is seen and heard of a blow
    void flyBack(float a, float b, uint32_t c, uint32_t d, int32_t e);   // 0x002AFEF0: a frame of being knocked back
    void startFlyBack(int32_t reaction);   // 0x002B0754

    // --- it is frozen, stunned, flattened or broken (reactions_held.cpp) ---
    void startHammerShockFreeze();   // 0x002AF894
    void runHammerShockFreeze();     // 0x002AEEB4
    void endHammerShockFreeze();     // 0x002AF84C
    void startTornadoFreeze();   // 0x002AF168
    void runTornadoFreeze();     // 0x002AD8FC
    void endTornadoFreeze();     // 0x002AEDC0
    void startBoomerangHookshotFreeze();   // 0x002B1710
    void runBoomerangHookshotFreeze();     // 0x002B0514
    void endBoomerangHookshotFreeze();     // 0x002B1704
    void startSandRodFaint();   // 0x002AEA9C
    void runSandRodFaint();     // 0x002AD088
    void endSandRodFaint();     // 0x002AE9EC
    void startShadowLinkFaint();   // 0x002AF624
    void runShadowLinkFaint();     // 0x002AE550
    void endShadowLinkFaint();     // 0x002AF618
    void startDalianFaint();   // 0x002AE1BC
    void runDalianFaint();     // 0x002AC924
    void endDalianFaint();     // 0x002AE0B0
    void startIceFreeze();   // 0x002AD758
    void runIceFreeze();     // 0x002ABFDC
    void endIceFreeze();     // 0x002AD6C0
    void startHammerFlatDie();   // 0x002AF108
    void runHammerFlatDie();     // 0x002B074C
    void endHammerFlatDie();     // 0x002AED7C
    void startDrinkPurple();   // 0x002AE214
    void runDrinkPurple();     // 0x002AC998
    void endDrinkPurple();     // 0x002AE0BC
    void startIceBreak();   // 0x004FB274
    void runIceBreak();     // 0x002AB948
    void endIceBreak();     // 0x002ACEE4
    void startHammerBreak();   // 0x002AE274
    void runHammerBreak();     // 0x002ACA04
    void endHammerBreak();     // 0x002AE0E8

    // --- it falls or sinks (reactions_fall.cpp) ---
    void startSinkingSand();   // 0x002AE460
    void runSinkingSand();     // 0x002ACBC4
    void endSinkingSand();     // 0x002AE14C
    void startFall();   // 0x002AB978, and the seven other falls
    void runFall();     // 0x002B20B0
    void endFall();     // 0x002AB828
    uint32_t startFall(int32_t a, const float place[3], uint32_t b, int32_t c);   // 0x002AD0E4: whether it falls, and how

    // --- it is thrown up and comes back (reactions_thrown.cpp) ---
    void startSandPillarLiftUp();   // 0x002AF688
    void runSandPillarLiftUp();     // 0x002AEB10
    void endSandPillarLiftUp();     // 0x002AF644
    void startComeback();   // 0x002ACF44
    void runComeback();     // 0x002AB61C
    void endComeback();     // 0x002ACE74
    void startLaunch();   // 0x002AC514, and LaunchLava
    void runLaunch();     // 0x002AAD94
    void endLaunch();     // 0x002AC420
    void throwUp(float a, int32_t b, uint32_t c, int32_t d);   // 0x002B0D7C
    void flyUp(float a, int32_t b);   // 0x002B193C

    // --- what they share (reactions_shared.cpp) ---
    void startNone();   // 0x002ABD44
    void runNone();     // 0x002AB3DC
    void endNone();     // 0x002AB92C
    static uint32_t call2AB248(const float place[3], float* deep, uint32_t a);   // 0x002AB248: what water, lava or sand there is, 0 to 3, and how deep; 4 for none
    static uint32_t isHeldOff(const uint16_t& weapons, int32_t weapon);   // 0x002AB2D8: whether the bit of a weapon is set, by a table of its own
    void call2AB3E0();   // 0x002AB3E0
    void call2ABDB0(int32_t a);   // 0x002ABDB0
    bool start(uint32_t reaction, int32_t a, uint32_t b, uint32_t c, uint32_t d, int32_t now);   // 0x002ABDE8: a reaction started, unless the one that runs keeps it out
    static void playDamageSounds(Enemy& enemy, const Blow& blow);   // 0x002ABEC8
    void stopEffects();   // 0x002AC2D4
    void call2AC858(float a);   // 0x002AC858
    static bool isInWater(const float place[3]);   // 0x002ACC68: 0x002AB248 but 4
    static void showBlow(const Blow& blow);   // 0x002ACC88
    void call2ACD14(int32_t a, int32_t b);   // 0x002ACD14
    static uint32_t call2ACDFC();   // 0x002ACDFC: 0xB4
    static uint32_t call2ACE00();   // 0x002ACE00: 0xB4
    void startStun(int32_t frames, int32_t a);   // 0x002AD550
    void tellEnd(uint32_t reaction, uint32_t a, uint8_t weapon, uint8_t element, int32_t b);   // 0x002AD658: slot64 with its blow
    void takeLife(int32_t weapon);   // 0x002ADE0C
    void tellStart(uint32_t reaction, uint8_t weapon, uint8_t element, uint32_t a);   // 0x002ADFE4: slot60 with its blow
    static void showHit(Enemy& enemy, int32_t weapon);   // 0x002AE594
    static void showHitAt(Enemy& enemy, uint32_t a, const float* place);   // 0x002AE620
    static void showGuard(Enemy& enemy, const float place[3]);   // 0x002AE72C
    void step();   // 0x002AE780: its frame
    void call2AED24();   // 0x002AED24
    static void set2AED68(Enemy& enemy, uint16_t to);   // 0x002AED68
    static void showGuarded(Enemy& enemy, const float place[3], int32_t weapon);   // 0x002AF530
    static void set2AF5FC(Enemy& enemy, uint16_t a, int32_t b);   // 0x002AF5FC
    static uint32_t call2AF82C();   // 0x002AF82C
    static uint32_t call2AF830();   // 0x002AF830
    static uint32_t call2AF83C();   // 0x002AF83C
    static uint32_t call2AF840();   // 0x002AF840
    static void set2AFEC4(Enemy& enemy, int32_t a, int32_t b);   // 0x002AFEC4
    void startAsBlow(int32_t reaction, int32_t weapon);   // 0x002B05F0
    void set2B06B8(float a, float b, uint8_t c, uint8_t d, int32_t e, int32_t f, uint8_t g, uint16_t h);   // 0x002B06B8
    static void set2B1440(Enemy& enemy, int32_t a, uint16_t b, uint8_t c);   // 0x002B1440
    uint32_t call2B1470() const;   // 0x002B1470
    static void showCut(float out[3], Enemy& enemy, const float place[3]);   // 0x002B1514: its other entry, 0x002B1510, falls into it
    void endAsBlow(uint32_t a, uint32_t weapon);   // 0x002B1644
    static void set2B1FB4(Enemy& enemy, int32_t a, uint16_t b);   // 0x002B1FB4
    static void set2B1FDC(Enemy& enemy, int32_t a);   // 0x002B1FDC
    void set2B1FE4(int32_t a);   // 0x002B1FE4
    static void set2B1FF4(Enemy& enemy, int32_t a);   // 0x002B1FF4
    static uint32_t call2B200C();   // 0x002B200C: 2
    bool runState();   // 0x002B2018

    // --- the fields: reactions.cpp's, as far as others have read them ---
    uint8_t now = 0;         // +0x04: the state that runs; 0 none
    Enemy* enemy = nullptr;  // +0x34
    uint16_t m38 = 0;        // +0x38
};

}  // namespace enemies
}  // namespace albw

#endif
