// The enemy: the class (vtable 0x006EDB00, 0x8BC bytes on the 3DS) all the kinds of enemies are built on (docs/enemies.md, "The class").
// The binary has no names for its members; they are named for what the code read so far does with them, and by their place where that is
// not known. What a kind adds begins at +0x8BC.
//
// Its functions stand in one file for each part of the work, in the order of the blocks below; one not ported stops at its address.
#ifndef ALBW_GAME_ENEMIES_ENEMY_H
#define ALBW_GAME_ENEMIES_ENEMY_H

#include <cfloat>
#include <cstdint>

#include "game/collision/collision_mgr.h"
#include "game/collision/line.h"
#include "game/common/actors.h"
#include "game/sead/delegate.h"
#include "game/sead/list.h"
#include "game/sead/safe_string.h"

namespace albw {

struct ActorShadow;
class Shape;
namespace display {
class BchResource;
class ModelAnimator;
class ModelInstance;
}  // namespace display

namespace enemies {

class Enemy;
class Reactions;

// A color as the game keeps one in its data: how solid it is first.
struct Color {
    uint8_t a = 0, b = 0, g = 0, r = 0;   // +0x00
};

// What a kind tells the class of itself (0x48 bytes): the second thing the constructor is given.
struct EnemySpec {
    enum Flags : uint32_t { kNoModel = 1, kNoShapes = 2, kNoShadow = 4 };
    // Which of the profile's shapes each of the enemy's is; below 0, none.
    struct Shapes {
        int8_t body = 0;      // +0x00: what others touch, `bodyShape`
        int8_t hitting = 0;   // +0x01: what it finds Link with, `hittingShape`
        int8_t wall = 0;      // +0x02: what of it goes against walls: as big as this one is, `wallMiddle` and `wallRadius`
        int8_t body2 = -1;    // +0x03: `bodyShape2`
        int8_t hitting2 = -1;   // +0x04: `hittingShape2`
    };

    // 0x004FC6FC: its model by its place in the file. 0x004FC5F8: by its name. In enemy_ask.cpp.
    static EnemySpec byIndex(uint32_t flags, uint32_t modelFlags, int32_t file, int32_t model, const Shapes& shapes, uint32_t how);
    static EnemySpec byName(uint32_t flags, uint32_t modelFlags, int32_t file, const sead::SafeString& model, const Shapes& shapes, uint32_t how);

    uint32_t flags = 0;        // +0x00
    uint32_t modelFlags = 0;   // +0x04: its model's (ModelInstanceArg::flags)
    int32_t file = 0;          // +0x08: which of the profile's model files
    int32_t model = 0;         // +0x0C: which model in it; below 0 the one of the name `modelName`
    Shapes shapes;             // +0x10
    sead::FixedSafeString<32> modelName;   // +0x18
    uint32_t how = 0;          // +0x44: what is done with the model (EnemyParts::Model::how); 4 is always added
};

// Something that counts frames up to a limit (0xC bytes): it runs while `now` is below `limit`.
struct Counter {
    uint32_t now = 0;     // +0x00
    uint32_t limit = 0;   // +0x04
    float step = 1.0f;    // +0x08: 1 / limit once one is set

    bool runs() const { return now < limit; }
};

// What hit the enemy, or what is noted of it (0x48 bytes). From +0x20 on it is laid out as a CollisionTarget from there, which is what
// it is copied from.
struct HitRecord {
    static constexpr uint32_t k3dsSize = 0x48;
    HitRecord() = default;   // 0x0034CAA0
    void clear() { *this = HitRecord(); }   // 0x0034CA24
    // 0x0034C8F0, in enemy_hit.cpp: a contact is noted, when `reaction` (null: any does) takes hits of its kind at all: false, it doesn't. Of two in
    // a frame the one with the lower kind of hit stays. A kind the reaction takes as 1 does no damage.
    bool take(const ActorReaction* reaction, const LineAnswer& contact);

    uint32_t m00 = 0;         // +0x00: a bit for each kind of hit that did; 0, nothing hit it
    uint32_t number = 0;      // +0x04: whose it is that hit
    float m08[3] = {};        // +0x08: the way out of what hit
    float place[3] = {};      // +0x14
    HitInfo hit{0, 0x1F, -1, 0, {}, 0, 0xFFFF, 1.0f};   // +0x20
    uint32_t m38 = 0;         // +0x38: LineAnswer::part; bits 26 and 27, and 28 to 31, are numbers of their own
    float m3C[3] = {};        // +0x3C: LineAnswer::at
};

// A shape more that something may hit an enemy at, with a record and a reaction of its own, as far as who is told of a hit asks of it (0x5C bytes;
// 0x004FA95C, which makes one, is not ported).
class HitPart {
public:
    int32_t noteHit(const LineAnswer* contact);   // 0x004F7784, for its listener (+0x38): whether it was hit

    HitRecord* hit = nullptr;                  // +0x34
    const ActorReaction* reaction = nullptr;   // +0x4C: null: nothing is noted, and it counts
};

// What the enemy's sight has touched (0xC bytes; 0x0032493C).
struct SightRecord {
    static constexpr uint32_t k3dsSize = 0xC;
    uint32_t number = 0;       // +0x00: whose it is; 0 for nothing
    float m04 = -FLT_MAX;      // +0x04
    uint32_t m08 = 0xD80;      // +0x08
};

// A blow as a reaction takes it: made from a HitRecord (0x44 bytes).
struct Blow {
    Blow();   // 0x004F5520, in reactions.cpp
    void clear();   // 0x004F5494, in reactions.cpp: as made, but `m2A` and `number`
    // 0x004F5390, in enemy_frame.cpp: from what hit, going `way`.
    void take(float m2C, const HitRecord& hit, const float way[3], uint8_t m27, uint32_t m34);

    float place[3];      // +0x00
    float way[3];        // +0x0C
    float m18[3];        // +0x18: the record's `way`
    uint8_t weapon;      // +0x24
    uint8_t element;     // +0x25
    uint8_t list;        // +0x26
    uint8_t m27;         // +0x27
    uint8_t m28;         // +0x28
    uint8_t m29;         // +0x29
    uint8_t m2A;         // +0x2A
    float m2C;           // +0x2C
    uint32_t number;     // +0x30
    uint32_t m34;        // +0x34
    float m38[3];        // +0x38
};

// All the models, shadows and targets an enemy has, to show, hide, color and shake them together (0xAC bytes; the enemy's +0x5A8). A
// kind with more than one of a sort puts the rest in too. Each list holds each thing once, and no more than 7.
class EnemyParts {
public:
    static constexpr uint32_t k3dsSize = 0xAC;
    static constexpr uint32_t kMost = 7;
    struct Model {   // 0x004FD414
        enum How : uint8_t { kShown = 1, kColored = 2, kLeans = 4, kColoredAlways = 8 };
        display::ModelInstance* model = nullptr;   // +0x00
        uint8_t how = 0xB;                         // +0x04
        float lean = 1.0f;                         // +0x08: how much it leans with the camera, as it was given
    };

    // 0x004FC798: `lean` goes in the model's own +0x134, unless it is below 0; its materials are written anew. False without a model or
    // with no room; true when it is there already.
    bool addModel(display::ModelInstance* model, uint8_t how, float lean);
    bool addShadow(ActorShadow* shadow);       // 0x004FC8D8
    bool addTarget(CollisionTarget* target);   // inlined in 0x004F9A2C, twice
    void showModels(uint32_t shown);           // 0x004FCD5C: those with kShown
    void showShadows(uint32_t shown);          // 0x004FCDF4
    void turnTargets(uint8_t on);              // 0x004FD038
    void turnTargets2(uint8_t on);             // 0x004FD238

    // 0x0058ADE0, in enemy_draw.cpp: the word `word` past +0x24 of the first material any of the models has, as a color; with none, grey.
    Color firstColor(int32_t word) const;

    // In enemy_ask.cpp.
    void shake(float by);                       // 0x004FC994
    void setLean(float lean);                   // 0x004FCEDC: of those with kLeans
    bool addTarget2(CollisionTarget* target);   // 0x004FCF20
    void writeAnew();                           // 0x004FD068: each model's +0x164: bit 14 set, bit 19 cleared
    // In enemy_die.cpp. Of the models colored as they stand, or with `always` only of those always colored.
    void uncolor(int32_t always);                    // 0x004FD130
    void color(const Color& to, int32_t always);     // 0x004FD348

    Model models[kMost];                      // +0x00
    ActorShadow* shadows[kMost] = {};         // +0x54
    CollisionTarget* targets[kMost] = {};     // +0x70: 0x004FC988, as the next
    CollisionTarget* targets2[kMost] = {};    // +0x8C
    uint8_t modelCount = 0;                   // +0xA8
    uint8_t shadowCount = 0;                  // +0xA9
    uint8_t targetCount = 0;                  // +0xAA
    uint8_t targetCount2 = 0;                 // +0xAB
};

// Two values with a place each, by which bit of the enemy's +0x768 is set (0x10 bytes; 0x004F7DFC). point_slots.h fills one.
struct PointSlot {
    float value = 0.5f;     // +0x00
    float place[3] = {};    // +0x04
};

class Enemy : public Actor006F64F4 {
public:
    static constexpr uint32_t k3dsBaseSize = 0x8BC;
    using Found = LineDelegate<Enemy>;   // vtable 0x006F4C98

    // --- made and set up (enemy.cpp) ---
    Enemy(const Placement& record_, const EnemySpec& spec);   // 0x004FD464
    ~Enemy() override = default;                              // 0x004FDDB4
    void setUp() override;                                    // +0x14, 0x004F500C

    void makeShapes(const EnemySpec::Shapes& which);   // 0x004F9A2C
    // 0x004F93D8: how big the profile's shape `index` is for this enemy.
    void shapeSize(float out[3], int32_t index) const;
    // 0x004F5174: its models, shadows and targets shown and on as `m59C` says, with `on` 0 or without bit 12 of `m5A0` none.
    void show(uint32_t on);
    void scaleAttack(CollisionTarget* target);         // 0x0058A6B0: how much it hurts, times what `attackScale` says
    void hitAs(const ActorReaction* reaction);         // 0x004F88A0: its targets hurt as `reaction` says from now on
    // 0x004FA000: the color the kinds' models are given: the first of the two, or the second.
    static const Color& modelColor(int32_t second);
    static Color sModelColor;                          // 0x0070A574: the one asked for last
    static Color sModelColors[2];                      // 0x0070A5A4
    static Color sFlashColor;                          // 0x0070A5AC

    // --- the virtuals of the class (enemy.cpp, but where another file is named) ---
    // +0x4C, 0x004FB158, in enemy_ask.cpp: it came down on the ground: the sound of that.
    virtual void landed();
    // +0x50, 0x0058A45C: how much more than its reaction says it hurts, with its first target or its second. 0: not at all.
    virtual float attackScale(bool first);
    // +0x54, 0x004F81E4: how much more than it says a hit takes of its life.
    virtual float damageScale();
    // +0x58, 0x0058A7E8: which way the blow for the reaction `reaction` sends it.
    virtual void blowWay(float out[3], uint32_t reaction, const Blow& blow);
    // +0x5C, 0x004FC204: the reaction it has in place of `reaction`; bit 7 of `m5A0` says it was asked.
    virtual uint32_t reactionFor(uint32_t reaction, const Blow& blow);
    // These do nothing. +0x60 (0x004FB204) is called as a reaction starts, +0x64 (0x004FB060) as it changes; who calls the others was not
    // seen.
    virtual void slot60(uint32_t reaction, const Blow& blow);
    virtual void slot64(uint32_t reaction, const Blow& blow);
    // +0x68, 0x0058AB68: a share a reaction's speed is multiplied by; `out` holds a word of the caller's that may be changed.
    virtual float slot68(uint32_t reaction, const Blow& blow, uint32_t* out);
    virtual void slot6C();                    // +0x6C, 0x004FC164
    virtual void slot70();                    // +0x70, 0x004FB404
    virtual void slot74();                    // +0x74, 0x004FB05C
    // +0x78, 0x004FD434, in enemy_ask.cpp: it dies the way `how` when bit 20 of `m59C` is set; whether it does.
    virtual bool dieNow(uint32_t a, uint8_t how);

    // --- it moves, stands on ground and against walls (enemy_move.cpp) ---
    void moveBySpeed();     // 0x004F48F0: by its speed (+0x3DC) and turn, or its reactions', and by `m7A8`
    // 0x004F5588: pushed out of others when `m59C` says so (bit 5), then the ground and the walls (bit 4). It goes away below the world.
    void standOnGround();
    void standOn();         // of it: the ground and the walls
    void easeWall();        // 0x004F7D3C: `wallRadius` a step nearer to `wallRadiusWanted`

    // --- it is drawn, and its frame ends (enemy_draw.cpp) ---
    void afterCalc(int32_t how) override;                       // +0x20, 0x004F68AC
    // 0x004F5BD8: its models, shapes and shadow where it is now, turned by `yaw` or, with none, as it is; with `always` when not shown too.
    void poseModel(const uint32_t* yaw, int32_t always);
    // 0x004F95A0: its models' materials colored as `m824`, or, with `which` 0, those with kColored by modelColor.
    void colorModels(int32_t which);

    // --- what may hit it, and what is noted of a hit (enemy_hit.cpp) ---
    int32_t metGround(const LineAnswer* answer);                // 0x004F4A68, for `onGround`: the ground or a wall it comes against
    // 0x004F8254, for `onWeapon`, asked first: whether what touched it may hit it now, noted in `lastHit`. Not one that it was hit by the like of
    // a moment ago.
    int32_t mayBeHit(const LineAnswer* contact);
    int32_t noteHit(const LineAnswer* contact);        // 0x004F7E8C, for `onFound`: `lastHit` is what hit it; what hit may break or stop. Always 0

    // --- it sees Link (enemy_sight.cpp) ---
    int32_t touchedBody(const LineAnswer* contact);    // 0x004F7A60, for `onTouched`
    int32_t foundOther(const LineAnswer* contact);     // 0x004F7BB8, for `onOther`
    static bool byNet(const LineAnswer& contact);       // 0x004FA8A0: a hit of the weapon 9 that 0x0018E508 lets through

    // --- its frame begins: hit, held or dead (enemy_frame.cpp) ---
    uint32_t beginFrame();                                              // 0x004F70A8: whether it may act
    uint32_t react(int32_t only, uint8_t* started);                     // 0x004F8998: the reaction to what hit it started
    void stepCounters();                                                // 0x004F6B28
    int32_t start4F8DF4(int32_t reaction);                              // 0x004F8DF4
    uint32_t startReaction(uint32_t reaction, const float place[3]);    // 0x004F8EA8
    void take4FBD44(HitRecord& hit, int32_t a, int32_t b);              // 0x004FBD44

    // --- which reaction a hit gives, and which way (enemy_react.cpp) ---
    // 0x004F9880: the sound of `weapon` coming back: with `a` the hookshot's and the boomerang's, else the sword's, the hammer's and the net's.
    static void reflectSound(int32_t weapon, Actor006F64F4* actor, const float place[3], int32_t a);
    // 0x004FA174: which way `reaction` throws what stands at `place`, one long and level, or none: from Link or from `from`, where it was
    // hit, with the way he looks or the way the hit went (`hit`, read for the lists 3 and 12 alone). `part`: which swing of his sword.
    static void wayOf(float out[3], const float place[3], const HitRecord* hit, uint32_t reaction, uint32_t list, const float from[3],
                      int32_t weapon, uint32_t part);
    uint32_t reactionTo(const HitRecord& hit, int32_t a);               // 0x004FB4FC: which one the hit gives, 0 for none; `a` isn't read
    void waitAfter(int32_t weapon, int32_t element);                    // 0x004FBA3C: how long it isn't hit by the same again
    void call4FBF58();                                                  // 0x004FBF58: its hit taken, for 12 frames, and it hurts no one
    // 0x004FC244: hit by `by` without a reaction of its own started: the blow is shown, with `always` 0 whatever it gives, else only for
    // one that knocks it back, freezes it in place or stops it; it can't be hit for `frames` (at least 1) if it was hurt.
    void takeHit(HitRecord& by, uint32_t frames, uint32_t m34, int32_t always);

    // --- it dies and leaves something (enemy_die.cpp) ---
    // 0x004F499C: with `drop` what it leaves; it is gone.
    void dyingFrame(int32_t drop);
    // 0x004F8660: its effect and sound unless it has died already (or `again`), and with `leave` its dyingFrame(`drop`); 1 when the
    // first part ran.
    uint32_t die(int32_t leave, int32_t drop, int32_t again);
    void dieLeaving(uint8_t what);        // 0x004F8638: `leaves`, and it dies
    void dieAgainLeaving(uint8_t what);   // 0x004F864C: the same though it has died already
    void deathEffect(uint32_t how, uint32_t sub);        // 0x004F9728
    void tint();                                         // 0x004FD268: its models tinted; bit 21 of `m5A0` set
    void untint();                                       // 0x004FD0B4: its models' colors as they were; bit 21 cleared

    // --- what the kinds ask of the class (enemy_ask.cpp) ---
    bool inView() override;                              // +0x34, 0x004FA0B8
    void poseNow();                                      // 0x004F7CE4: `m804` called, or else poseModel
    static bool inDungeon();                             // 0x004F7D10: the kind of room is 7
    void setNear(float past, uint8_t how);               // 0x004F86FC: `m84C` from `wallRadiusWanted` and `past`, `m850`
    void setTouched(TouchListener* listener);   // 0x004F871C: for both targets
    void makeModelLater(uint32_t flags, int32_t file, int32_t model, uint8_t how);       // 0x004F8774
    void setMode(int32_t to);                            // 0x004F87F8: `mode`
    void setAttackWay(const float way[3]);               // 0x004F9458: both targets' +0x24
    void push(const float way[3]);                       // 0x004F9F40
    void reflectSoundOf(int32_t weapon, int32_t a);      // 0x004FA124
    void clear4FA890();                                  // 0x004FA890: bits 5 and 6 of `m58C` cleared
    void setWallRadius(float radius);                    // 0x004FAB0C
    void setFlashTimes(int32_t a, int32_t b, int32_t c);    // 0x004FAB30: `m87C`; 0 for the usual
    uint32_t playMaterials(int32_t which, int32_t always);  // 0x004FAB60
    uint32_t play(int32_t which, int32_t frames, int32_t always);   // 0x004FABDC
    void loadMaterials(int32_t which, uint32_t name);    // 0x004FAC70
    void loadMotion(int32_t which, uint32_t name);       // 0x004FACA4
    void stepMaterials(int32_t a);                       // 0x004FACD4
    void stepMotion();                                   // 0x004FAD10
    void stopHurting();                                  // 0x004FAD90: its targets hurt no one
    void notice(float within, const float* place);       // 0x004FAE78
    void notice(float within, uint16_t a, const float* place);   // 0x004FAF00
    void setFlashColor(const Color& color);              // 0x004FAFA0
    void setTimes87F(int32_t a, int32_t b, int32_t c);   // 0x004FAFAC; 0 for the usual
    void set798(float to);                               // 0x004FAFDC
    void set4CC4FB024();                                 // 0x004FB024: `m4CC` 0
    void set4CC4FC178();                                 // 0x004FC178: `m4CC` 1
    void set657();                                       // 0x004FB064
    void setMaterialSpeed(float speed);                  // 0x004FB070
    void setMotionSpeed(float speed);                    // 0x004FB0A4
    uint32_t call4FB0D8(float* out);                     // 0x004FB0D8
    // 0x0058A77C, in reactions_shared.cpp: where the weapon `weapon` meets it: `m798` above it, or above Link for seven of the weapons.
    float heightFor(int32_t weapon) const;
    void set4FB148(uint8_t a, uint8_t b);                // 0x004FB148: its reactions' +0x264
    void fellInWater();                                  // 0x004FB19C
    void call4FB208(uint32_t a, const float* way, uint32_t b, uint32_t c);   // 0x004FB208: its reactions' 0x002AD0E4
    uint32_t call4FB220(int32_t a, int32_t b);           // 0x004FB220
    void hurtNoOne();                                    // 0x004FB2F0: bit 17 of `m5A0` set, and stopHurting, unless it is
    void hurtAgain();                                    // 0x004FBCC0: that taken back
    void setReactions();                                 // 0x004FC570: its targets as its reaction and bit 17 say
    void makeMaterials(uint32_t count);                  // 0x004FB30C: `materials`
    void makeMotions(uint32_t count);                    // 0x004FB344: `motions`
    void bindMaterials();                                // 0x004FB35C
    void bindMotions();                                  // 0x004FB370
    void startMaterials();                               // 0x004FB408
    void startMotions();                                 // 0x004FB468
    void setMaterialFrame(float frame);                  // 0x004FB4C4
    void setMotionFrame(float frame);                    // 0x004FB4E0
    void call4FBA18();                                   // 0x004FBA18: its reactions' 0x002B06B8
    uint32_t playMaterialsOnce(int32_t which, int32_t always);           // 0x004FBFBC: unless it plays already
    uint32_t playOnce(int32_t which, int32_t frames, int32_t always);    // 0x004FC07C: the same
    void set4FC168(float to);                            // 0x004FC168: its reactions' +0x164
    void setWait6D0(uint32_t frames);                    // 0x004FC18C: `m6D0`
    void setWait6B8(uint32_t frames);                    // 0x004FC510: `m6B8`
    void addModel(display::ModelInstance* model, uint8_t how, float lean);   // 0x004FC1CC
    void call4FC218(int8_t a, uint32_t b, uint32_t c);   // 0x004FC218
    void setBlend(uint8_t frames);                       // 0x004FC5EC: `m654`
    void setLife(int16_t to);                            // 0x004FC78C

    // --- the fields ---
    display::ModelInstance* model = nullptr;       // +0x40C
    display::ModelAnimator* motions = nullptr;     // +0x410: what moves its joints
    uint32_t m414 = 0;                             // +0x414: 0 again as a motion starts
    display::ModelAnimator* materials = nullptr;   // +0x418: what changes its materials
    ActorShadow* shadow = nullptr;                 // +0x41C
    CollisionTarget* body = nullptr;               // +0x420: what of it others touch, and what it hurts them with
    Shape* bodyShape = nullptr;                    // +0x424
    CollisionTarget* body2 = nullptr;              // +0x428: a second, when the kind has one
    Shape* bodyShape2 = nullptr;                   // +0x42C
    Shape* hittingShape = nullptr;                 // +0x430: what it looks for what hits it with
    Shape* hittingShape2 = nullptr;                // +0x434
    SightRecord* sight = nullptr;                  // +0x438
    HitRecord* hit = nullptr;                      // +0x43C: what hit it this frame
    Found* m440 = &onFound;                        // +0x440: what the query with `hittingShape` tells
    Found* m444 = &onWeapon;                       // +0x444
    LineListener* m448 = &onOther;                 // +0x448: told of others it stands in (0x004F5588)
    // Where the middle of each shape is from the enemy, and how big it is.
    float bodyMiddle[3] = {0.0f, 0.0f, 0.0f};        // +0x44C
    float bodySize[3] = {1.0f, 1.0f, 1.0f};          // +0x458
    float hittingMiddle[3] = {0.0f, 0.0f, 0.0f};     // +0x464
    float hittingSize[3] = {1.0f, 1.0f, 1.0f};       // +0x470
    float bodyMiddle2[3] = {0.0f, 0.0f, 0.0f};       // +0x47C
    float bodySize2[3] = {1.0f, 1.0f, 1.0f};         // +0x488
    float hittingMiddle2[3] = {0.0f, 0.0f, 0.0f};    // +0x494
    float hittingSize2[3] = {1.0f, 1.0f, 1.0f};      // +0x4A0
    const ActorReaction* m4AC = nullptr;             // +0x4AC: what the second shape is hit by in place of its reaction
    const ActorReaction* m4B0 = nullptr;             // +0x4B0: the reaction of the shape that is asked now
    uint8_t m4B4 = 0;                                // +0x4B4: 1 while the second shape is asked
    uint8_t m4B5 = 0;                                // +0x4B5: which of the two was hit
    float wallMiddle[3] = {0.0f, 0.0f, 0.0f};        // +0x4B8: of the ball that goes against walls
    float wallRadiusWanted = 1.0f;                   // +0x4C4
    float wallRadius = 1.0f;                         // +0x4C8
    float m4CC = 1.0f;                               // +0x4CC: how much of a push by others it takes
    float m4D0[3] = {0.0f, 0.0f, 0.0f};              // +0x4D0: where its speed took it, before anything stopped it
    uint8_t m4DC = 8;                                // +0x4DC: how it dies
    display::BchResource* modelFile = nullptr;       // +0x4E0
    float m4E4[3] = {1.0f, 1.0f, 1.0f};              // +0x4E4: how big its model is
    // How high its model is when the camera looks straight down, and how high it is now: between 1 and that, as the camera is pitched.
    float heightFromAbove = 1.0f;                    // +0x4F0
    float height = 1.0f;                             // +0x4F4
    float m4F8 = 1.0f;                               // +0x4F8
    int32_t turnSpeed = 0;                           // +0x4FC: how fast its angle about y changes
    int32_t m500 = 0;                                // +0x500: a second angle
    int32_t m504 = 0;                                // +0x504: how fast that changes
    int16_t life = 4;                                // +0x508
    int16_t lifeMost = 4;                            // +0x50A
    int16_t lifeBefore = 4;                          // +0x50C: as this frame began
    int16_t m50E = 4;                                // +0x50E
    Reactions* reactions = nullptr;                  // +0x510: what a hit does to it
    Found onTouched;                                 // +0x514: told of each thing that touches one of its targets
    Found onFound;                                   // +0x524
    Found onWeapon;                                  // +0x534
    Found onOther;                                   // +0x544
    LineDelegate<Enemy> onGround;                    // +0x554 (vtable 0x006F4C98 too): told of what it comes against as it moves
    float m564[3] = {0.0f, 0.0f, 0.0f};              // +0x564
    float m570[3] = {0.0f, 0.0f, 0.0f};              // +0x570: added to where its model is
    float m57C = 0.0f;                               // +0x57C: goes to `m580` by a tenth a frame, with bit 24 of `m59C`
    float m580 = 0.0f;                               // +0x580: -0.25 with bit 15 of `m5A0`, else 0
    uint32_t hitLists = 0x1F08;                      // +0x584: a bit for each list of targets that can hit it
    uint32_t m588 = 0x36;                            // +0x588: the layers of colliders it goes against, a bit each
    uint32_t m58C = 0xDDF;                           // +0x58C: a bit for each type of face it does not go through
    float m590[3] = {0.0f, 0.0f, 0.0f};              // +0x590
    // Bits 0 to 3 the models, shadows, targets and second targets shown and on; 4 it goes against the ground and walls; 5 others push it;
    // 10 it has a model; 12 and 13 it is dying; 15 it falls.
    uint32_t m59C = 0x1F390003;                      // +0x59C
    uint32_t m5A0 = 0x3000;                          // +0x5A0: bits 12 and 13 let the above be shown; 17 it hurts no one
    uint32_t m5A4 = 0x3000;                          // +0x5A4: `m5A0` as it was before this frame's ground was asked for
    EnemyParts parts;                                // +0x5A8
    uint8_t m654 = 0xA;                              // +0x654: how many frames a motion takes to go over into the next
    uint8_t m655 = 0xA;                              // +0x655: the same, of those started with no number of their own
    uint8_t m656 = 0;                                // +0x656: `m657` as this frame began
    uint8_t m657 = 0;                                // +0x657
    Counter m658;                                    // +0x658: as it ends its reactions are told
    Counter m664;                                    // +0x664: bit 26 of `m5A0` is set while it runs
    // From here to +0x72C each says how long it isn't hit by one kind of thing again (mayBeHit).
    Counter m670;                                    // +0x670: by anything
    Counter m67C;                                    // +0x67C: the sword: the blows 2 and 4
    Counter m688;                                    // +0x688: its blow 0
    Counter m694;                                    // +0x694: its blow 1
    Counter m6A0;                                    // +0x6A0: its blow 3
    Counter m6AC;                                    // +0x6AC: the sword's beam
    Counter m6B8;                                    // +0x6B8: fire
    Counter m6C4;                                    // +0x6C4: ice
    Counter m6D0;                                    // +0x6D0: a whirlwind
    Counter m6DC;                                    // +0x6DC
    Counter m6E8;                                    // +0x6E8: a shock wave
    Counter m6F4;                                    // +0x6F4: the hammer
    Counter m700;                                    // +0x700: the hook of the Hookshot
    Counter m70C;                                    // +0x70C: the boomerang: 10 frames, once it was hit
    Counter m718;                                    // +0x718: the net
    Counter m724;                                    // +0x724: the Sand Rod's magic
    Counter m730;                                    // +0x730
    Counter m73C;                                    // +0x73C
    PointSlot points[2];                             // +0x748: balls it is kept out of walls with, too: how wide, and over it where
    uint8_t pointsSet = 0;                           // +0x768: a bit for each
    uint8_t m76C = 0;                                // +0x76C: for how many frames it has stood on the Sand Rod's sand (bit 8 of `m5A0`), 0x80 at most
    float m770[3] = {0.0f, 0.0f, 0.0f};              // +0x770: where the piece of that sand stands
    uint8_t m77C = 1;                                // +0x77C: colorModels's
    uint8_t m77D = 0xFF;                             // +0x77D
    uint8_t m77E = 0xFF;                             // +0x77E
    uint8_t m77F = 0;                                // +0x77F
    uint8_t leaves = 0xFF;                           // +0x780: what it may leave behind
    int16_t m782 = 0x5A;                             // +0x782
    int16_t m784 = 0;                                // +0x784: counts down while no reaction runs
    int16_t m786 = -1;                               // +0x786
    int16_t m788 = -1;                               // +0x788
    float m78C[3] = {0.0f, 0.0f, 0.0f};              // +0x78C: written by push() before it is read
    float m798 = 1.2f;                               // +0x798
    uint32_t m79C = 0;                               // +0x79C: the number of the hook of the Hookshot that caught in it
    uint32_t m7A0 = 0;                               // +0x7A0: the same
    uint32_t hitBy = 0;                              // +0x7A4: the number of what hit it this frame
    float m7A8[3] = {0.0f, 0.0f, 0.0f};              // +0x7A8: moved by this too, once: by a belt it stands on
    HitRecord lastHit;                               // +0x7B4: what may hit it, until noteHit takes it for `hit`
    uint8_t mode = 0;                                // +0x7FC: 0 to 5
    // Called in place of the class's own: `m804` as it is posed, `m81C` as a motion is to start, the others in 0x004F5BD8 and `m800` in
    // 0x004F68AC.
    sead::IDelegate* m800 = nullptr;                 // +0x800
    sead::IDelegate* m804 = nullptr;                 // +0x804
    sead::IDelegate1<float*>* m808 = nullptr;        // +0x808
    sead::IDelegate* m80C = nullptr;                 // +0x80C: for `hittingShape`
    sead::IDelegate* m810 = nullptr;                 // +0x810: for `hittingShape2`
    sead::IDelegate* m814 = nullptr;                 // +0x814
    sead::IDelegate* m818 = nullptr;                 // +0x818
    sead::IDelegate2<int32_t, int32_t>* m81C = nullptr;   // +0x81C: which motion, over how many frames
    sead::IDelegate* m820 = nullptr;                 // +0x820
    Color m824 = {0xFF, 0xFF, 0xFF, 0xFF};           // +0x824
    uint8_t m828 = 0;                                // +0x828
    uint8_t m829 = 0;                                // +0x829
    uint8_t m82A = 0;                                // +0x82A: a motion has started
    float m82C[3] = {0.0f, 0.0f, 0.0f};              // +0x82C
    uint16_t m838 = 0;                               // +0x838
    float noticed[3] = {0.0f, 0.0f, 0.0f};           // +0x83C: notice()'s place
    uint8_t m848 = 0;                                // +0x848
    uint8_t m849 = 0;                                // +0x849: 1 while the balls of `points` are asked
    uint8_t isSetUp = 0;                             // +0x84A: setUp was called
    float m84C = 0.0f;                               // +0x84C: a distance, squared (setNear)
    uint8_t m850 = 2;                                // +0x850
    uint8_t m851 = 0;                                // +0x851: how solid modelColor is
    uint8_t m852 = 0;                                // +0x852: 1, its own kind doesn't hit it
    uint8_t m853 = 0;                                // +0x853
    float m854 = 0.0f;                               // +0x854
    uint8_t m858 = 1;                                // +0x858
    uint8_t m859 = 0;                                // +0x859
    uint8_t m85A = 0;                                // +0x85A
    uint8_t m85B = 0;                                // +0x85B
    Counter m85C;                                    // +0x85C
    Counter m868;                                    // +0x868
    uint8_t m874[4] = {0x80, 0x80, 0x80, 0x80};      // +0x874
    Color flashColor;                                // +0x878
    uint8_t m87C[3] = {0xA, 0x14, 0x28};             // +0x87C
    uint8_t m87F[3] = {0xA, 0xF, 5};                 // +0x87F
    uint8_t m882 = 0;                                // +0x882
    sead::OffsetList m884;                           // +0x884: what is in it has its node at +0x28
    uint8_t m894 = 0;                                // +0x894
    uint8_t m895 = 0;                                // +0x895
    uint8_t m896 = 1;                                // +0x896
    uint8_t m897 = 0;                                // +0x897
    float m898 = 0.0f;                               // +0x898
    uint8_t m89C = 0;                                // +0x89C
    uint8_t m89D = 0;                                // +0x89D
    uint8_t m89E = 0;                                // +0x89E
    uint8_t m89F = 0;                                // +0x89F
    uint32_t m8A0 = 0;                               // +0x8A0: the number of a shock wave that doesn't hit it again
    uint32_t m8A4 = 0;                               // +0x8A4: the number of a whirlwind that doesn't
    float m8A8[3] = {0.0f, 0.0f, 0.0f};              // +0x8A8: how far it came, with all that pushed it
    uint8_t m8B4 = 0;                                // +0x8B4: 1 from when the ball of its walls is asked
    uint8_t m8B5 = 0;                                // +0x8B5: made in a room of the kind 0x14
    uint8_t m8B6 = 0;                                // +0x8B6: set up in a room of the kinds 0 to 5 or 0x16 to 0x1A
    uint8_t m8B7 = 1;                                // +0x8B7
    uint8_t m8B8 = 0;                                // +0x8B8: made in a room of the kind 0xB
};

}  // namespace enemies
}  // namespace albw

#endif
