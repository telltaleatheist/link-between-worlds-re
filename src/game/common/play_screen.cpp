// The play screen (play_screen.h), decompiled by hand.
#include "game/common/play_screen.h"

#include <new>

#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/layout/layout.h"
#include "game/layout/pane.h"
#include "game/sead/heap.h"
#include "game/sound/sound_system.h"

namespace albw {

PlayScreenParts gPlayScreenParts = {
    [](LayoutHolder*, const sead::SafeString&) -> EnergyGauge* { notPorted(0x0031C7D4); },
    [](EnergyGauge*, bool) { notPorted(0x0031C064); },
    [](EnergyGauge*) { notPorted(0x0031C3A4); },
    [](LayoutHolder*, const sead::SafeString&) -> ActionPrompt* { notPorted(0x00199554); },
    [](ActionPrompt*) { notPorted(0x00199500); },
    [](ActionPrompt*) { notPorted(0x001994AC); },
};

namespace {

void setPlay(LayoutPlay& p, LayoutHolder* layout, int16_t index, LayoutPlay::Mode mode = LayoutPlay::Forward) {
    p.layout = layout;
    p.index = index;
    p.mode = mode;
}

// FIX (A), here and at each originalFaults below: a read or a write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something the play screen needs is not there: used through null");
    return *object;
}

void toFront(SmallKey& key) {
    key.row->removeChild(key.part);    // 0x003FF904
    key.row->prependChild(key.part);   // 0x003FFE34
}

constexpr uint32_t kMoreEnergy = 0x26;     // the item: the larger gauge
constexpr uint32_t kGaugeFlag = 0xEC;      // the event flag: Link has the gauge

// The two rooms with no gauge.
bool gaugeInRoom(uint32_t reader) {
    const Room& room = there(Object00709DF8::sInstance, reader).room;
    return !((room.kind == 0 && room.number == 0x2A) || (room.kind == 5 && room.number == 9));
}

}  // namespace

// --- a small key ---

SmallKey::SmallKey(LayoutHolder* screen, const sead::SafeString& name) {
    LayoutHolder* const holder = game_new<LayoutHolder>();   // 0x00168434
    there(holder, 0x00168110).attach(screen, name);          // 0x00168100
    m1C = holder;
    m18 |= 0x10;
    holder->allocAnims(kAnims);
    holder->bindAnim(kComeIn, sead::SafeString("In"), nullptr);
    holder->bindAnim(kSwitch, sead::SafeString("Switch"), nullptr);
    holder->bindAnim(kGoOut, sead::SafeString("Out"), nullptr);
    part = there(holder->layout->rootPane, 0x00440B38).parent;
    if (part)
        row = part->parent;
    setPlay(look, holder, kSwitch);
}

void SmallKey::put(Kind look_, bool atOnce) {
    if (look_ == kFirst)
        look.holdAtEnd();     // 0x00231524
    else
        look.holdAtStart();   // 0x002313DC
    kind = look_;
    setPlay(inOut, m1C, kComeIn);
    if (atOnce)
        inOut.holdAtEnd();
    else
        inOut.play(1.0f);     // 0x002317C0
    toFront(*this);
}

void SmallKey::take(bool atOnce) {
    kind = kNone;
    setPlay(inOut, m1C, kGoOut);
    if (atOnce) {
        inOut.holdAtEnd();
        return;
    }
    inOut.play(1.0f);
    row->removeChild(part);
    row->appendChild(part);   // 0x003FF898
}

// --- the screen ---

// 0x00440404
PlayScreen::PlayScreen(uint32_t address3ds) : UiNode4B9A10(0, address3ds) {
    LayoutHolder* const holder = loadNodeLayout(*this, sead::SafeString("Gm_MainGameSceneT"), nullptr);   // slot +0x38
    holder->allocAnims(kAnims);
    static const char* const kNames[kAnims] = {"AppearHangonGauge", "Position",  "Up",         "Down",
                                               "InOut",             "InOutMask", "InOutArrow", "LoopArrow"};
    for (int32_t i = 0; i < kAnims; ++i)
        holder->bindAnim(i, sead::SafeString(kNames[i]), nullptr);   // 0x00166C20
    setPlay(in, holder, kInOut, LayoutPlay::Backward);
    in.holdAtStart();   // 0x002313DC
    setPlay(out, holder, kInOut);
    setPlay(arrowLoop, holder, kLoopArrow);
    update();   // 0x004B9288 inline

    HeartRow::Name names[HeartRow::kHearts];
    for (int32_t i = 0; i < HeartRow::kHearts; ++i)
        names[i].format("L_Heart_%02d", int(i));   // 0x004994B0
    hearts = game_new<PlayHeartRow>(holder, names);
    if (!hearts)   // with a layout, as there always is here, the next call writes its Position
        originalFaults(0x0038A938, "no room for the row of hearts");
    hearts->setMove(holder, kPosition);
    addChild(hearts);   // 0x004B948C
    for (int32_t i = 0; i < HeartRow::kFlashes; ++i) {
        const sead::FormatFixedSafeString<32> name("L_Effects_%02d", int(i));   // 0x006896BC
        flashes[i].setUp(holder, sead::SafeString(name.cstr()));
        addChild(&flashes[i]);
    }
    hearts->flashes = flashes;

    static const char* const kGaugeParts[kGauges] = {"L_HangonGauge_00", "L_HangonGaugeL_00"};
    for (const char* const name : kGaugeParts) {
        EnergyGauge* const g = gPlayScreenParts.makeGauge(m1C, sead::SafeString(name));
        gPlayScreenParts.showGauge(g, false);
        gauges.array.pushBack(g);
    }
    prompt = gPlayScreenParts.makePrompt(m1C, sead::SafeString("L_DoButton_00"));
    addChild(prompt);

    for (int32_t i = 0; i < kKeys; ++i) {
        const sead::FormatFixedSafeString<16> name("L_Key_%02d", int(i));   // 0x004994B0
        keys[i] = game_new<SmallKey>(m1C, sead::SafeString(name.cstr()));
        addChild(keys[i]);
    }
    position = holder->findPane(sead::SafeString("N_Position_00"));   // 0x005229AC
    m18 |= 0x40;
}

// 0x0043F904
void PlayScreen::setUp() {
    const Object0070FB60* const link = Object0070FB60::sInstance;
    flags &= uint8_t(~kScreenUp);
    if (Object0070FB60::maxLife(link) > HeartRow::kOneRow) {
        setPlay(rowMove, m1C, kPosition);
        rowMove.holdAtEnd();   // 0x00231524
        flags |= kRowMoved;
    } else {
        flags &= uint8_t(~kRowMoved);
        setPlay(rowMove, m1C, kAppearHangonGauge);
        if (Object0070B728::sInstance && Object0070B728::sInstance->flag(kGaugeFlag)) {   // 0x00584B94
            rowMove.holdAtEnd();
            flags |= kGaugeThere;
        } else {
            rowMove.holdAtStart();   // 0x002313DC
            flags &= uint8_t(~(kGaugeThere | kFlag2));
        }
    }

    int32_t i = 0;
    firstKeys = Object0070FB60::firstKeys(link);
    if (firstKeys > kKeys)   // the original's own: more than five show as one
        firstKeys = 1;
    for (; i < firstKeys; ++i)
        keyAt(i).put(SmallKey::kFirst, true);
    otherKeys = Object0070FB60::otherKeys(link);
    const int32_t all = firstKeys + otherKeys;
    if (all > kKeys)
        otherKeys = uint8_t(kKeys - firstKeys);
    for (; i < all; ++i)   // past the fifth it is the first key again, which then shows as one of these
        keyAt(i).put(SmallKey::kOther, true);
    for (; i < kKeys; ++i)
        keyAt(i).take(true);
}

// 0x0043FC74. A key that comes goes after all that are there, one that goes leaves a gap, and the next frame the one after it takes
// its place at once.
void PlayScreen::followKeys() {
    const Object0070FB60* const link = Object0070FB60::sInstance;
    for (int32_t i = 1; i < kKeys; ++i) {
        SmallKey& gap = keyAt(i - 1);
        if (gap.kind != SmallKey::kNone || (gap.inOut.index >= 0 && gap.m1C->at(gap.inOut.index, 0x0043FCDC).playing))
            continue;
        SmallKey& after = keyAt(i);
        if (after.kind == SmallKey::kOther || after.kind == SmallKey::kFirst) {
            gap.put(SmallKey::Kind(after.kind), true);
            after.take(true);
        }
    }

    const auto follow = [&](SmallKey::Kind kind, uint8_t& shown, const uint8_t& rest, int32_t has) {
        if (shown < has) {
            for (int32_t i = shown + rest; shown < has && i < kKeys; ++i) {
                keyAt(i).put(kind, false);
                ++shown;
            }
        } else if (shown > has) {
            for (int32_t i = kKeys - 1; i >= 0; --i) {
                if (keyAt(i).kind != kind)
                    continue;
                keyAt(i).take(false);
                --shown;
                if (shown <= has)
                    break;
            }
        }
    };
    follow(SmallKey::kFirst, firstKeys, otherKeys, Object0070FB60::firstKeys(link));
    follow(SmallKey::kOther, otherKeys, firstKeys, Object0070FB60::otherKeys(link));
}

// 0x0043F5C4
void PlayScreen::shown() {
    if (powerUp != -1) {
        stepPowerUp();
        m1C->flags |= 2;
        return;
    }
    followKeys();
    if (!(flags & kRowMoved) && (flags & kGaugeThere) && (flags & kFlag8) && !rowMove.playing())
        flags = uint8_t((flags & ~kFlag8) | kRowMoved);
    if (flags & kPromptAside)
        gPlayScreenParts.asidePrompt(prompt);
    else
        gPlayScreenParts.backPrompt(prompt);

    const UiNode* const guide = there(Object007142C8::sInstance, 0x0043F668).itemGuide;
    const bool up = guide && ((guide->state == kIn && guide->next == kIn) || (guide->state == kShown && guide->next == kShown));
    if (up != ((flags & kScreenUp) != 0)) {
        if (upDown.playing()) {   // back the way it came
            upDown.setSpeed(-upDown.speed());   // 0x00231488
        } else {
            setPlay(upDown, m1C, up ? kUp : kDown);
            upDown.play(1.0f);
        }
        flags ^= kScreenUp;
        ActionPrompt& p = there(prompt, 0x0043F6F8);
        p.flags = uint8_t((p.flags & ~ActionPrompt::kScreenUp) | (up ? ActionPrompt::kScreenUp : 0));
    }
    m1C->flags |= 2;
}

// 0x0043F768
void PlayScreen::startIn() {
    UiNode1B6E04::startIn();
    setUp();
    powerUp = -1;
    there(prompt, 0x0043F794).next = kIn;
    const auto gaugeAt = [&](int32_t i) {
        return i < gauges.array.ptrNum ? static_cast<EnergyGauge*>(gauges.array.ptrs[i]) : nullptr;
    };
    if (Object0070FB60::sInstance && Object0070FB60::itemLevel(Object0070FB60::sInstance, kMoreEnergy) != 0) {   // 0x0055696C
        gauge = gaugeAt(1);
        if (!(flags & kLargeGauge)) {   // for the first time
            there(gauge, 0x0043F7EC).powersUp = 1;
            powerUp = 0;
            flags |= kLargeGauge;
        }
    } else {
        gauge = gaugeAt(0);
        flags &= uint8_t(~kLargeGauge);
    }
    addChild(gauge);   // 0x004B948C
    gauge->next = kIn;
    for (SmallKey* key : keys)
        key->next = kIn;
    for (FullHeartEffect& f : flashes)
        f.next = kIn;
    hearts->next = kIn;
    const bool on = gaugeInRoom(0x0043F870);
    gPlayScreenParts.showGauge(gauge, on);
    m1C->setVisible(position, on);   // 0x00167E04 inline
}

// 0x0043FB44
void PlayScreen::showForRoom() {
    const bool on = gaugeInRoom(0x0043FB58);
    gPlayScreenParts.showGauge(gauge, on);
    m1C->setVisible(position, on);
}

// 0x0043FBE8
void PlayScreen::gaugeFails() {
    if (!gauge)
        return;
    setPlay(gauge->color, gauge->m1C, EnergyGauge::kFailedColor);
    setPlay(gauge->action, gauge->m1C, EnergyGauge::kFailed);
    gauge->color.play(1.0f);
    gauge->action.play(1.0f);
}

// 0x0043FC58
void PlayScreen::placeMade() {
    setUp();
    static_cast<PlayHeartRow&>(there(hearts, 0x0043FC6C)).reads = 1;
}

// 0x00440358
void PlayScreen::readHeartsAgain() {
    if (hearts)
        static_cast<PlayHeartRow*>(hearts)->reads = 1;
}

// 0x00440388
void PlayScreen::hide() {
    for (sead::ListNode* l = m48.front(); l != m48.end(); l = l->next) {
        UiNode& child = *static_cast<UiNodeLink*>(l)->owner;
        child.hide();   // slot +0x34
        child.next = kHidden;
        child.state = kHidden;
    }
    removeChild(gauge);   // 0x004B9528
    gPlayScreenParts.showGauge(gauge, false);
    gauge = nullptr;
    UiNode1B6E04::hide();
}

void PlayScreen::playMask(LayoutPlay::Mode mode) {
    setPlay(mask, m1C, kInOutMask, mode);
    mask.play(1.0f);
}

void PlayScreen::playArrow(LayoutPlay::Mode mode) {
    setPlay(arrow, m1C, kInOutArrow, mode);
    arrow.play(1.0f);
}

// 0x0044036C
void PlayScreen::bringGauge() {
    flags |= kGaugeThere;
    rowMove.play(1.0f);
}

// 0x004400A4
void PlayScreen::pointAtGauge() {
    toFront(*keys[0]);
    playMask(LayoutPlay::Forward);
    playArrow(LayoutPlay::Forward);
}

// 0x00440124
void PlayScreen::startGauge() {
    EnergyGauge& g = there(gauge, 0x0044012C);
    if (g.follows)
        return;
    gPlayScreenParts.setGauge(&g);
    g.comeIn.play(1.0f);
    g.follows = 1;
}

// 0x0044015C
void PlayScreen::leaveGauge() {
    playMask(LayoutPlay::Backward);
    playArrow(LayoutPlay::Backward);
    arrowLoop.stop();   // 0x00231448
}

// 0x004401C8
void PlayScreen::stepPowerUp() {
    switch (powerUp) {
    case 0:   // once the gauge waits for it, all but the gauge goes dark
        if (there(gauge, 0x00440244).state50 != EnergyGauge::kMaskWait)
            return;
        toFront(*keys[0]);
        playMask(LayoutPlay::Forward);
        powerUp = 1;
        break;
    case 1:   // the gauge comes in
        if (!mask.ended())   // 0x00532BA0
            return;
        there(gauge, 0x002317D0).comeIn.play(1.0f);
        sound::SoundSystem::startChecked(sound::SoundSystem::sInstance, sead::SafeString("SE_S_GAUGE_POWER_UP"), nullptr);   // 0x00587F74
        powerUp = 2;
        break;
    case 2:   // light again
        if (!there(gauge, 0x00532BA0).comeIn.ended())
            return;
        playMask(LayoutPlay::Backward);
        powerUp = 3;
        break;
    case 3: {   // over: its event ends, and what stood still is set up anew
        if (!mask.ended())
            return;
        Object0070B728Part44& event = there(gauge, 0x004CDB40).event;
        there(Object0070B728::sInstance, 0x004CD6C0).endOrWithdraw(&event);
        gPlayScreenParts.setGauge(gauge);
        setUp();
        powerUp = -1;
        break;
    }
    default:
        break;
    }
}

}  // namespace albw
