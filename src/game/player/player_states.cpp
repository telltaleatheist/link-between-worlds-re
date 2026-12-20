// Link's state table and the other statics of the static initializer 0x005C88D4 (player_states.h).
#include "game/player/player_states.h"

namespace albw {
namespace player {

// Each row: kind, the halfword at +2, flags, name; then the state's number and the row's address.
const StateInfo kStates[kStateCount] = {
    { 0,   0, 0x328A5, "State_Wait"},   //   0 0x007111A8
    { 0,  10, 0x3A8BD, "State_Move"},   //   1 0x007111B8
    { 0,  17, 0x000B9, "State_Jump"},   //   2 0x007111C8
    { 0,  17, 0x000B9, "State_KokkoJump"},   //   3 0x007111D8
    { 0,  16, 0x001B8, "State_HammerJump"},   //   4 0x007111E8
    { 0,  39, 0x001B9, "State_HammerJumpBig"},   //   5 0x007111F8
    { 0,  40, 0x001B9, "State_HammerJumpBigLanding"},   //   6 0x00711208
    { 0,  18, 0x028AD, "State_Landing"},   //   7 0x00711218
    { 0,  10, 0x028AD, "State_Flutter"},   //   8 0x00711228
    { 0, 107, 0x228BD, "State_DashStagger"},   //   9 0x00711238
    { 0,  15, 0x228BD, "State_IceStagger"},   //  10 0x00711248
    { 1,  58, 0x20115, "State_DamageNormalF"},   //  11 0x00711258
    { 1,  59, 0x20115, "State_DamageNormalB"},   //  12 0x00711268
    { 1,  60, 0x20115, "State_DamageMiddleF"},   //  13 0x00711278
    { 1,  61, 0x20115, "State_DamageMiddleB"},   //  14 0x00711288
    { 1,  62, 0x20115, "State_DamageBigF"},   //  15 0x00711298
    { 1,  63, 0x20115, "State_DamageBigB"},   //  16 0x007112A8
    { 1,  66, 0x20114, "State_DamageFall"},   //  17 0x007112B8
    { 1,  76, 0x20314, "State_DamageDrown"},   //  18 0x007112C8
    { 1,  77, 0x20314, "State_DamageSandDrown"},   //  19 0x007112D8
    { 1,  78, 0x20314, "State_DamageLavaFall"},   //  20 0x007112E8
    { 1,  67, 0x20114, "State_DamageBiriBiri"},   //  21 0x007112F8
    { 1,  68, 0x20014, "State_DamagePiyori"},   //  22 0x00711308
    { 1,  69, 0x20014, "State_DamageBoyoyon"},   //  23 0x00711318
    { 1,  69, 0x20314, "State_DamageFirePillar"},   //  24 0x00711328
    { 1,   0, 0x20114, "State_DamageHammer"},   //  25 0x00711338
    { 1,   0, 0x20114, "State_DamageTornade"},   //  26 0x00711348
    { 1,  68, 0x20114, "State_DamageTornadeWait"},   //  27 0x00711358
    { 1, 65534, 0x20114, "State_DamageBoomerangPull"},   //  28 0x00711368
    { 1,  70, 0x20114, "State_DamageSwimF"},   //  29 0x00711378
    { 1,  71, 0x20114, "State_DamageSwimB"},   //  30 0x00711388
    { 1,  60, 0x20115, "State_DamageFireF"},   //  31 0x00711398
    { 1,  61, 0x20115, "State_DamageFireB"},   //  32 0x007113A8
    { 1, 65534, 0x20014, "State_DamageIce"},   //  33 0x007113B8
    { 1,  72, 0x00315, "State_DamageGrab"},   //  34 0x007113C8
    { 1,  73, 0x00315, "State_DamageGrabLikeLike"},   //  35 0x007113D8
    { 1,  69, 0x00315, "State_DamageBelchLikeLike"},   //  36 0x007113E8
    { 1,  64, 0x00315, "State_DamageBelchLikeLikeUp"},   //  37 0x007113F8
    { 1,  75, 0x00315, "State_DamageChewUpLikeLike"},   //  38 0x00711408
    { 1,  21, 0x20015, "State_DamageShield"},   //  39 0x00711418
    { 1, 65534, 0x20315, "State_DamageSceneChange"},   //  40 0x00711428
    { 1,   0, 0x20B15, "State_DamageLayerChange"},   //  41 0x00711438
    { 2,  22, 0x73495, "State_CutRF"},   //  42 0x00711448
    { 2,  24, 0x37495, "State_SwordBrace"},   //  43 0x00711458
    { 2,  26, 0x3F495, "State_SwordWalk"},   //  44 0x00711468
    { 2,  28, 0x37495, "State_SwordCompete"},   //  45 0x00711478
    { 2,  30, 0x73495, "State_SwordRolling"},   //  46 0x00711488
    { 2,  32, 0x73595, "State_SwordSpecialRolling"},   //  47 0x00711498
    { 2, 137, 0x11594, "State_SwordDrinkPurple"},   //  48 0x007114A8
    { 3,  19, 0x2F095, "State_ShieldUp"},   //  49 0x007114B8
    { 3,  20, 0x2F095, "State_ShieldWait"},   //  50 0x007114C8
    { 4,  52, 0x2F495, "State_FireShotWait"},   //  51 0x007114D8
    { 4,  53, 0x414D4, "State_FireShot"},   //  52 0x007114E8
    { 5,  34, 0x2F495, "State_BowWait"},   //  53 0x007114F8
    { 5,  35, 0x41494, "State_BowShot"},   //  54 0x00711508
    { 6,  36, 0x2F495, "State_HammerWait"},   //  55 0x00711518
    { 6,  37, 0x41494, "State_HammerAttack"},   //  56 0x00711528
    { 6,  38, 0x41494, "State_HammerMiss"},   //  57 0x00711538
    { 7,  41, 0x2F495, "State_TornadeWait"},   //  58 0x00711548
    { 7,  42, 0x01494, "State_TornadeAttack"},   //  59 0x00711558
    { 7, 65534, 0x01494, "State_TornadeFloat"},   //  60 0x00711568
    { 7,  43, 0x01295, "State_TornadeWinded"},   //  61 0x00711578
    { 7,  18, 0x028AC, "State_TornadeLanding"},   //  62 0x00711588
    { 8,  99, 0x2AA95, "State_SwimWait"},   //  63 0x00711598
    { 8,  98, 0x20A95, "State_SwimAccel"},   //  64 0x007115A8
    { 8, 101, 0x20294, "State_SwimLand"},   //  65 0x007115B8
    { 8, 100, 0x22395, "State_SwimDive"},   //  66 0x007115C8
    { 8, 102, 0x01295, "State_SwimFlowing"},   //  67 0x007115D8
    { 9, 103, 0x228BD, "State_DashWait"},   //  68 0x007115E8
    { 9, 104, 0x2A8BD, "State_DashShot"},   //  69 0x007115F8
    { 9, 105, 0x00115, "State_DashBreak"},   //  70 0x00711608
    { 9,  64, 0x00114, "State_DashBreakUp"},   //  71 0x00711618
    { 9,  47, 0x05294, "State_DashAttachWall"},   //  72 0x00711628
    { 9, 106, 0x228BD, "State_DashBrake"},   //  73 0x00711638
    {10,  50, 0x2F495, "State_BoomerangWait"},   //  74 0x00711648
    {10,  51, 0x41494, "State_BoomerangShot"},   //  75 0x00711658
    {11,  44, 0x2F495, "State_HookShotWait"},   //  76 0x00711668
    {11,  45, 0x41494, "State_HookShotShot"},   //  77 0x00711678
    {11,  46, 0x01594, "State_HookShotHooked"},   //  78 0x00711688
    {11,  94, 0x04A90, "State_HookShotGraspPull"},   //  79 0x00711698
    {11,  97, 0x04210, "State_HookShotWaitPull"},   //  80 0x007116A8
    {11,  47, 0x05294, "State_HookShotAttachWall"},   //  81 0x007116B8
    {11,  48, 0x04210, "State_HookShotWaterSwitchPull"},   //  82 0x007116C8
    {12,  54, 0x2F495, "State_SandRodWait"},   //  83 0x007116D8
    {12,  55, 0x41494, "State_SandRodShot"},   //  84 0x007116E8
    {12,  55, 0x01494, "State_SandRodDestroy"},   //  85 0x007116F8
    {13,  56, 0x2F495, "State_IceRodWait"},   //  86 0x00711708
    {13,  57, 0x41494, "State_IceRodShot"},   //  87 0x00711718
    {14,  10, 0x0015A, "State_StageIn"},   //  88 0x00711728
    {14,  18, 0x0015A, "State_StageInFalling"},   //  89 0x00711738
    {14,  99, 0x0035A, "State_StageInSwim"},   //  90 0x00711748
    {14,  39, 0x00158, "State_StageInTornadeJump"},   //  91 0x00711758
    {14,  10, 0x0015A, "State_StageOut"},   //  92 0x00711768
    {14,  18, 0x0015A, "State_StageOutFalling"},   //  93 0x00711778
    {14, 65534, 0x00158, "State_StageOutTornade"},   //  94 0x00711788
    {14,  10, 0x0015A, "State_ZeldaScroll"},   //  95 0x00711798
    {14, 65534, 0x00158, "State_LayerScroll"},   //  96 0x007117A8
    {14,   0, 0x0015A, "State_UraOmoteIn"},   //  97 0x007117B8
    {14,  10, 0x0015B, "State_UraOmoteOut"},   //  98 0x007117C8
    {14,  10, 0x0015B, "State_StairUpOut"},   //  99 0x007117D8
    {14,  10, 0x0015B, "State_StairDownOut"},   // 100 0x007117E8
    {14,  10, 0x0015A, "State_StairUpIn"},   // 101 0x007117F8
    {14,  10, 0x0015A, "State_StairDownIn"},   // 102 0x00711808
    {15, 130, 0x01350, "State_PreWallIn"},   // 103 0x00711818
    {15, 131, 0x01351, "State_PreWallOut"},   // 104 0x00711828
    {15, 134, 0x01351, "State_PreWallOutForce"},   // 105 0x00711838
    {15, 134, 0x01354, "State_PreWallOutForceDamege"},   // 106 0x00711848
    {16,  86, 0x01294, "State_Grab"},   // 107 0x00711858
    {16,  87, 0x01294, "State_ReverseGrab"},   // 108 0x00711868
    {16,  88, 0x00294, "State_Lift"},   // 109 0x00711878
    {16,  90, 0x00294, "State_Throw"},   // 110 0x00711888
    {16,  91, 0x01294, "State_CantGrab"},   // 111 0x00711898
    {16,  92, 0x04A90, "State_GrabHeavyWait"},   // 112 0x007118A8
    {16,  93, 0x00294, "State_GrabHeavyUp"},   // 113 0x007118B8
    {16,  93, 0x00394, "State_LiftAndThrow"},   // 114 0x007118C8
    {17,  94, 0x04A90, "State_Grasp"},   // 115 0x007118D8
    {17,  96, 0x04210, "State_Push"},   // 116 0x007118E8
    {17,  97, 0x04210, "State_Pull"},   // 117 0x007118F8
    {17,  94, 0x04A90, "State_GraspPull"},   // 118 0x00711908
    {17,  97, 0x04210, "State_WaitPull"},   // 119 0x00711918
    {18, 108, 0x00310, "State_OpenDoorSuccess"},   // 120 0x00711928
    {18, 109, 0x00310, "State_OpenDoorFailure"},   // 121 0x00711938
    {18,  10, 0x00113, "State_DoorMove"},   // 122 0x00711948
    {19, 110, 0x00358, "State_GetDemoBefore"},   // 123 0x00711958
    {19, 111, 0x00350, "State_GetDemoAnm"},   // 124 0x00711968
    {19, 65534, 0x00351, "State_GetDemoMessage"},   // 125 0x00711978
    {20, 65534, 0x00091, "State_OneAnm"},   // 126 0x00711988
    {20,   7, 0x00090, "State_RailWalk"},   // 127 0x00711998
    {20,   0, 0x04390, "State_Pullup"},   // 128 0x007119A8
    {20, 140, 0x04390, "State_TakeAlong"},   // 129 0x007119B8
    {20, 141, 0x04390, "State_TakeAlongBandolero"},   // 130 0x007119C8
    {20, 65534, 0x04193, "State_WarpHoleOut"},   // 131 0x007119D8
    {20, 139, 0x04191, "State_WarpHoleIn"},   // 132 0x007119E8
    {20, 65534, 0x04191, "State_WarpFloorOut"},   // 133 0x007119F8
    {20, 65534, 0x04191, "State_WarpFloorIn"},   // 134 0x00711A08
    {20, 65534, 0x04193, "State_WarpSagesOut"},   // 135 0x00711A18
    {20, 139, 0x04191, "State_WarpSagesIn"},   // 136 0x00711A28
    {20, 123, 0x04393, "State_BroomRide"},   // 137 0x00711A38
    {20, 124, 0x04391, "State_BroomWait"},   // 138 0x00711A48
    {20, 125, 0x04391, "State_BroomTransferOut"},   // 139 0x00711A58
    {20, 125, 0x04391, "State_BroomTransferIn"},   // 140 0x00711A68
    {20, 126, 0x04391, "State_BroomLandA"},   // 141 0x00711A78
    {20, 137, 0x00090, "State_CrossResult"},   // 142 0x00711A88
    {20,   7, 0x04191, "State_DemoWalkToTarget"},   // 143 0x00711A98
    {20,   0, 0x04391, "State_DemoNoMainGame"},   // 144 0x00711AA8
    {21,   0, 0x02158, "State_Talk"},   // 145 0x00711AB8
    {21,   0, 0x02150, "State_Read"},   // 146 0x00711AC8
    {21,   0, 0x02150, "State_Look"},   // 147 0x00711AD8
    {21,   0, 0x02150, "State_Check"},   // 148 0x00711AE8
    {21, 109, 0x02351, "State_Touch"},   // 149 0x00711AF8
    {21, 65534, 0x02092, "State_AnmFromFlow"},   // 150 0x00711B08
    {21, 65534, 0x00093, "State_FlowRailMove"},   // 151 0x00711B18
    {22, 65534, 0x00350, "State_DieBefore"},   // 152 0x00711B28
    {22,  82, 0x00351, "State_DieAnm"},   // 153 0x00711B38
    {22,  84, 0x00351, "State_Resurge"},   // 154 0x00711B48
    {22,  85, 0x00351, "State_DieRental"},   // 155 0x00711B58
    {23, 117, 0x41494, "State_Ignite"},   // 156 0x00711B68
    {23, 118, 0x43494, "State_Insectnet"},   // 157 0x00711B78
    {23, 119, 0x41594, "State_BottleDrink"},   // 158 0x00711B88
    {23, 120, 0x41594, "State_BottleBeeRelease"},   // 159 0x00711B98
    {23, 120, 0x41594, "State_BottleRelease"},   // 160 0x00711BA8
    {23, 121, 0x01590, "State_RingBell"},   // 161 0x00711BB8
    {23, 122, 0x01590, "State_MissBell"},   // 162 0x00711BC8
    {23, 138, 0x01390, "State_BellWait"},   // 163 0x00711BD8
    {23, 127, 0x01595, "State_BombSet"},   // 164 0x00711BE8
    {23, 128, 0x41494, "State_WearHintGlasses"},   // 165 0x00711BF8
    {23, 129, 0x41591, "State_UseFruitDoron"},   // 166 0x00711C08
    {23, 129, 0x41591, "State_UseFruitDahlian"},   // 167 0x00711C18
    {23,   0, 0x41595, "State_EatApple"},   // 168 0x00711C28
    {23, 138, 0x41391, "State_WaitBottleMessage"},   // 169 0x00711C38
    {23, 142, 0x02251, "State_CheckKinsta"},   // 170 0x00711C48
    {23, 65534, 0x02291, "State_BowLightWait"},   // 171 0x00711C58
    {23, 65534, 0x02291, "State_BowLightShot"},   // 172 0x00711C68
    {24, 153, 0x3F4D5, "State_RSStart"},   // 173 0x00711C78
    {24, 153, 0x3F4D5, "State_RSWait"},   // 174 0x00711C88
    {24, 151, 0x114D4, "State_RSSwing"},   // 175 0x00711C98
    {24, 152, 0x114D4, "State_RSSwingInv"},   // 176 0x00711CA8
    {24, 154, 0x3F4D5, "State_RSFollow"},   // 177 0x00711CB8
};

const int32_t kStatics711198[2] = {-1, -1};
const int32_t kStatics7111A0[2] = {0, 0};
const sead::SafeString kArrowPanes[4] = {"N_ArrowT_00", "N_ArrowB_00", "N_ArrowL_00", "N_ArrowR_00"};

}  // namespace player
}  // namespace albw
