// The play screen's row of hearts (heart_row.h), decompiled by hand.
#include "game/common/heart_row.h"

#include <new>

#include "game/common/not_ported.h"
#include "game/common/world_objects.h"
#include "game/layout/layout.h"
#include "game/layout/pane.h"
#include "game/sead/heap.h"
#include "game/sound/sound_system.h"

namespace albw {

namespace {

constexpr uint32_t kGameParts = 0x0070B884;   // the game's part's type information

LayoutPlay playOf(LayoutHolder* layout, int16_t index, LayoutPlay::Mode mode = LayoutPlay::Forward) {
    LayoutPlay p;
    p.layout = layout;
    p.index = index;
    p.mode = mode;
    return p;
}

// A heart's holder over the part `name` of the screen's layout. FIX (A): with no room the original fills it through null.
LayoutHolder* partLayout(UiNode232540& node, LayoutHolder* screen, const sead::SafeString& name, nw::lyt::Parts** part) {
    LayoutHolder* const holder = game_new<LayoutHolder>();   // 0x00168434
    if (!holder)
        originalFaults(0x00168110, "a heart given no layout holder");
    nw::lyt::Parts* const found = holder->attach(screen, name);   // 0x00168100
    if (part)
        *part = found;
    node.m1C = holder;
    node.m18 |= 0x10;
    return holder;
}

nw::lyt::Pane* rootOf(const UiNode232540& node) { return node.m1C->layout->rootPane; }

// Where a heart's layout has its root. FIX (A): with no root pane the original reads it through null at `reader`.
void readPlace(float (&out)[3], const UiNode232540& node, uint32_t reader) {
    const nw::lyt::Pane* const root = rootOf(node);
    if (!root)
        originalFaults(reader, "a heart's layout with no root pane");
    for (int i = 0; i < 3; ++i)
        out[i] = root->translate[i];
}

// Its root pane put at `place`. FIX (A): with no root pane the original writes through null at `writer`.
void moveTo(const UiNode232540& node, const float* place, uint32_t writer) {
    if (!rootOf(node))
        originalFaults(writer, "a heart with no root pane moved");
    nw::lyt::Pane& root = *rootOf(node);
    for (int i = 0; i < 3; ++i)
        root.translate[i] = place[i];
    root.flags = uint8_t((root.flags & ~0x10) | 0x10);
}

bool inPlace(const UiNode& n) { return n.state == UiNode::kShown && n.next == UiNode::kShown; }

// The node's slot +0x34, and it is hidden from then on.
void putAway(UiNode& n) {
    n.hide();
    n.next = UiNode::kHidden;
    n.state = UiNode::kHidden;
}

struct Row {
    const char* name;
    StateMgr<FillingHeart>::Func enter, execute;
};
#define ALBW_STATE_ROW(name, entryAt, frameAt) {"cState_" #name, &FillingHeart::enter##name, &FillingHeart::execute##name},
constexpr Row kRows[FillingHeart::kStates] = {ALBW_FILLING_HEART_STATES(ALBW_STATE_ROW)};
#undef ALBW_STATE_ROW

}  // namespace

// 0x004A523C
void showRoot(const UiNode232540& node, bool on) {
    if (node.m1C)
        node.m1C->setVisible(rootOf(node), on);
}

// --- parts drawn together ---

// 0x00232818
PartsBatch::PartsBatch(int32_t room) {
    others.allocBuffer(room, nullptr, 4);   // 0x0010B380
    if (room > 0) {
        void* const block = sead::allocFromHeap(uint32_t(room) * 12u, nullptr, 4, uint32_t(room) * sizeof(Drawn));   // 0x0010CEE0
        if (block) {
            drawn = static_cast<Drawn*>(block);
            drawnMax = room;
            drawnNum = 0;
        }
    }
}

namespace {

nw::lyt::GameParts& gamePart(nw::lyt::Pane* part, uint32_t at) {
    if (!part || !nw::lyt::isDerivedFrom(part->typeInfo3ds(), kGameParts))
        originalFaults(at, "a part drawn with others that is none of the game's own");
    return *static_cast<nw::lyt::GameParts*>(part);
}

}  // namespace

// 0x002327BC
void PartsBatch::setFirst(nw::lyt::Pane* part) {
    nw::lyt::GameParts& p = gamePart(part, 0x00232804);
    first = &p;
    p.batch = this;
    p.drawsForOthers = 1;
    p.drawnByFirst = 0;
}

// 0x002326C0
void PartsBatch::add(nw::lyt::Pane* part) {
    nw::lyt::GameParts& p = gamePart(part, 0x00232700);
    if (p.drawnByFirst && p.batch == this)
        return;
    p.batch = this;
    p.drawnByFirst = 1;
    p.drawsForOthers = 0;
    others.pushBack(&p);
}

// 0x00232750
void PartsBatch::clear() {
    if (first) {
        first->batch = nullptr;
        first->drawsForOthers = 0;
        first = nullptr;
    }
    for (int32_t i = 0; i < others.ptrNum; ++i) {
        nw::lyt::GameParts& p = *static_cast<nw::lyt::GameParts*>(others.ptrs[i]);
        p.batch = nullptr;
        p.drawnByFirst = 0;
    }
    others.ptrNum = 0;
}

// --- the filling heart ---

// 0x004A4BD4
FillingHeart::FillingHeart(LayoutHolder* screen, const sead::SafeString& name) {
    heartState.owner = this;
    heartState.allocTables(kStates, nullptr, nullptr, 0x004A4CC0, 0x004A4CFC);   // 0x0010BA78
    heartState.allocNames(kStates);                                              // 0x0010CEE0, 0x00100118
    for (int32_t i = 0; i < kStates; ++i) {
        heartState.setStateName(i, sead::SafeString(kRows[i].name), 0x004A4DA8);   // 0x0010BEC4 inline
        heartState.enter[i] = kRows[i].enter;
        heartState.execute[i] = kRows[i].execute;
    }
    LayoutHolder* const holder = partLayout(*this, screen, name, nullptr);
    holder->flags |= 8;
    holder->allocAnims(kAnims);
    // The static initializer 0x005B90D8 makes these at 0x0079C8DC.
    static const char* const kNames[kAnims] = {"Life0-1", "Life1-0", "Life1-2", "Life2-1", "Life2-3",     "Life3-2",
                                               "Life3-4", "Life4-3", "In",      "SetInactive", "SetActive", "WaitActive"};
    for (int32_t i = 0; i < kAnims; ++i)
        holder->bindAnim(i, sead::SafeString(kNames[i]), nullptr);   // 0x00166C20
    in = playOf(holder, kComeIn);
    in.holdAtStart();   // 0x002313DC
    beat = playOf(holder, kWaitActive);
}

// 0x004A4AC4
void FillingHeart::startIn() {
    UiNode1B6E04::startIn();
    heartState.changeState(Wait);   // 0x0066F7C8
}

// 0x001B6AAC
bool FillingHeart::inEnded() {
    if ((flags & kIsNew) && in.frame() < 16 && (in.frame() & 3) == 0)
        sound();   // slot +0x3C
    return UiNode1B6E04::inEnded();
}

// 0x004A4A0C
void FillingHeart::startShown() {
    UiNode232540::startShown();
    flags &= uint8_t(~(kIsNew | kFlag4));
    if (flags & kActive) {
        change = playOf(m1C, kSetActive);
        change.play(1.0f);
        change.finish();   // 0x00231340
        beat.play(0.0f);
        return;
    }
    change.layout = m1C;
    change.index = kSetInactive;
    change.mode = LayoutPlay::Forward;
    beat.play(0.0f);
    change.play(1.0f);
    flags |= kActive;
}

void FillingHeart::shown() { heartState.executeState(0x004A4948); }
void FillingHeart::sound() { sound::SoundSystem::heartFills(sound::SoundSystem::sInstance); }

// 0x004A4860
void FillingHeart::reset(uint32_t filled, bool active, bool isNew) {
    heartState.changeState(Wait);
    flags = uint8_t((flags & ~(kActive | kIsNew)) | (active ? kActive : 0) | (isNew ? kIsNew : 0));
    life.stop();   // 0x00231448
    life.layout = m1C;
    life.index = filled < 4 ? int16_t(2 * filled) : kFull;
    life.mode = filled < 4 ? LayoutPlay::Backward : LayoutPlay::Forward;
    life.play(0.0f);
    quarters = uint8_t(filled);
}

// 0x004A4980
void FillingHeart::setBeating(bool on, float rate) {
    if (((flags & kActive) != 0) == on)
        return;
    change.layout = m1C;
    change.index = on ? kSetActive : kSetInactive;
    change.mode = LayoutPlay::Forward;
    beat.play(0.0f);
    change.play(rate);
    flags |= kActive;
}

void FillingHeart::enterWait() {}   // 0x004A4B38
// 0x004A4BA4: it beats once it has been told to and that is over.
void FillingHeart::executeWait() { beat.setSpeed(change.ended() ? 1.0f : 0.0f); }   // 0x00231488
// 0x00231774, which runs on into 0x002317C0
void FillingHeart::enterDown() {
    flags &= uint8_t(~kFlag4);
    life.stop();
    life.layout = m1C;
    life.index = int16_t(2 * quarters - 1);
    life.mode = LayoutPlay::Forward;
    life.play(speed);
}
// 0x004A4B70
void FillingHeart::executeDown() {
    if (!life.ended())
        return;
    --quarters;
    heartState.changeState(Wait);
}
// 0x004A4AE0
void FillingHeart::enterUp() {
    flags &= uint8_t(~kFlag4);
    life.stop();
    life.layout = m1C;
    life.index = int16_t(2 * quarters);
    life.mode = LayoutPlay::Backward;
    life.play(speed);
    sound();   // slot +0x3C
}
// 0x004A4B3C
void FillingHeart::executeUp() {
    if (!life.ended())
        return;
    ++quarters;
    heartState.changeState(Wait);
}

// --- the flash ---

// 0x004A50E8
void FullHeartEffect::setUp(LayoutHolder* screen, const sead::SafeString& name) {
    if (m1C)
        return;
    LayoutHolder* const holder = partLayout(*this, screen, name, nullptr);
    holder->allocAnims(1);
    holder->bindAnim(0, sead::SafeString("FullEffects"), nullptr);
    flash.layout = holder;
    flash.index = 0;
    flash.mode = LayoutPlay::Forward;
}

// 0x004A519C. FIX (A): with no layout the original reads it through null.
void FullHeartEffect::startIn() {
    UiNode232540::startIn();
    if (!m1C)
        originalFaults(0x004A51AC, "a flash with no layout brought in");
    showRoot(*this, false);
}

// 0x004A51D0
void FullHeartEffect::hide() {
    UiNode232540::hide();
    if (flash.playing())
        flash.finish();
}

// --- the row ---

// 0x0038AAF4. FIX (A): with no room for a heart the original reads its layout through null.
HeartRow::HeartRow(LayoutHolder* screen, const Name (&names)[kHearts]) {
    fullOnes = game_new<PartsBatch>(kHearts);
    emptyOnes = game_new<PartsBatch>(kHearts);
    for (int32_t i = 0; i < kHearts; ++i) {
        if (still.array.ptrNum >= still.array.ptrNumMax) {   // the last
            filling = game_new<FillingHeart>(screen, sead::SafeString(names[i].cstr()));
            if (!filling)
                originalFaults(0x0038AC14, "no room for the heart that fills");
            readPlace(places[i], *filling, 0x0038AC30);
            continue;
        }
        StillHeart* const h = game_new<StillHeart>();
        if (h) {
            LayoutHolder* const holder = partLayout(*h, screen, sead::SafeString(names[i].cstr()), &h->part);
            holder->flags |= 8;
            gamePart(h->part, 0x0026E6EC).roomForShown();   // 0x0026E6DC
            holder->allocAnims(1);
            holder->bindAnim(0, sead::SafeString("State"), nullptr);
            h->look = playOf(holder, 0, LayoutPlay::Mode(5));   // held at a frame, never played
        }
        still.array.pushBack(h);
        if (!h)
            originalFaults(0x0038AD68, "no room for a heart");
        readPlace(places[i], *h, 0x0038AD74);
    }
}

StillHeart* HeartRow::stillAt(int32_t i) const {
    return uint32_t(i) < uint32_t(still.array.ptrNum) ? static_cast<StillHeart*>(still.array.ptrs[i]) : nullptr;
}

// 0x0038A5C0
void HeartRow::update() {
    if (!visible())
        return;
    for (int32_t i = 0; i < still.array.ptrNum; ++i)
        stillAt(i)->update();   // slot +0x08
    filling->update();
}

// 0x0038A948. FIX (A): with no room for a batch the original empties it through null.
void HeartRow::step() {
    if (filling->visible())
        filling->step();   // slot +0x0C
    UiNode::step();
    if (!fullOnes || !emptyOnes)
        originalFaults(0x00232750, "no room was there for the hearts drawn together");
    const nw::lyt::Parts* firsts[2] = {};
    fullOnes->clear();
    emptyOnes->clear();
    for (int32_t i = 0; i < still.array.ptrNum; ++i) {
        StillHeart& h = *stillAt(i);
        if (h.visible())
            h.step();
        if ((h.state == kHidden && h.next == kHidden) || !h.m1C || !rootOf(h) || !(rootOf(h)->flags & 1))
            continue;
        PartsBatch& batch = h.full ? *fullOnes : *emptyOnes;
        const nw::lyt::Parts*& first = firsts[h.full ? 0 : 1];
        if (first) {
            batch.add(h.part);
        } else {
            first = h.part;
            batch.setFirst(h.part);
        }
    }
}

// 0x001B692C, which runs on into 0x001B6A48
void HeartRow::startIn() {
    if (readsLife())   // slot +0x48
        setAll();
    placeRow();        // slot +0x40
    flags = uint8_t((flags & ~kMovedUp) | (shownMax > kOneRow ? kMovedUp : 0));
    int32_t left = shownMax;
    for (int32_t i = 0; i < still.array.ptrNum; ++i, left -= 4) {   // one heart less than there are: the filling one is the other
        StillHeart& h = *stillAt(i);
        h.next = kIn;
        showRoot(h, left > 4);
    }
    flags &= uint8_t(~kGoing);
    filling->next = kIn;
    filling->arrive();   // 0x001B6A48
}

// 0x0038A61C: nothing changes while the row moves up. A speed that is no number counts as moving.
void HeartRow::shown() {
    if (!(move.speed() == 0.0f) && move.playing())
        return;
    if (flags & kGoing)
        arrive();
    else
        follow();
}

// 0x0038A88C
void HeartRow::startOut() {
    for (int32_t i = 0; i < still.array.ptrNum; ++i) {
        StillHeart& h = *stillAt(i);
        if (h.state == kIn || inPlace(h))
            h.leave();   // 0x0012C718
    }
    filling->leave();
}

// 0x0038AA68
void HeartRow::hide() {
    setAll();
    for (int32_t i = 0; i < still.array.ptrNum; ++i) {
        stillAt(i)->update();
        putAway(*stillAt(i));
    }
    filling->update();
    putAway(*filling);
}

// 0x0038A8EC
void HeartRow::placeRow() {
    if (!move.layout || move.index < 0)
        return;
    if (shownMax > kOneRow)
        move.holdAtEnd();     // 0x00231524
    else
        move.holdAtStart();   // 0x002313DC
}

// 0x0038A85C (the play screen's slot is 0x0038A858, which runs on into it)
void HeartRow::goTo(int32_t heart) {
    to = heart;
    if (at == heart)
        return;
    flags |= kGoing;
    filling->setBeating(false, speed);
}

// 0x0038A928
void HeartRow::setMove(LayoutHolder* screen, int16_t anim) {
    if (!screen)
        return;
    move.layout = screen;
    move.index = anim;
    move.mode = LayoutPlay::Forward;
}

// 0x0038A674. FIX (A): with more than 80 quarters of life none of the 20 is the one that fills, and the original goes on into the
// word after its 19 still hearts, the filling heart, and writes over it as if it were one of them.
void HeartRow::setAll() {
    at = 0;
    shownMax = maxLife();   // slot +0x3C
    const int32_t now = life();   // slot +0x38
    shownLife = now < shownMax ? now : shownMax;
    int32_t left = shownLife, leftMax = shownMax;
    int32_t next = 0;
    for (int32_t i = 0; i < kHearts; ++i, left -= 4, leftMax -= 4) {
        if (leftMax <= 0)
            continue;
        if (uint32_t(left - 1) <= 3 || (shownLife | i) == 0) {
            filling->reset(uint32_t(left) < 4u ? uint32_t(left) : 4u, true, false);
            at = i;
            moveTo(*filling, place(i), 0x0038A820);
            continue;
        }
        StillHeart* const h = stillAt(next++);
        if (!h)
            originalFaults(0x001672F8, "more than twenty hearts of life: the filling heart taken for one that stays");
        h->full = left > 0;
        h->look.holdAt(left > 0 ? 1.0f : 0.0f);   // 0x002316CC
        moveTo(*h, place(i), 0x0038A744);
        h->m1C->flags |= 2;
    }
}

// 0x0038A2D4
void HeartRow::follow() {
    if (uint32_t(at) >= uint32_t(kHearts) || !inPlace(*filling) || filling->heartState.current != FillingHeart::Wait)
        return;
    int32_t now = life();              // slot +0x38
    const int32_t most = maxLife();    // slot +0x3C
    if (shownMax > most) {
        setAll();
        return;
    }
    if (shownMax < most)   // a heart was just got: full first
        now = most;
    FillingHeart& h = *filling;
    if (shownLife == now) {
        if (h.quarters == 0)
            goTo(at - 1);   // slot +0x44
        speed = 1.0f;
    } else if (shownLife < now) {
        if (shownLife + 4 < now)
            speed = 2.0f;
        if (h.quarters >= 4) {
            if (!(flags & kMovedUp) && at == 9 && move.layout && move.index >= 0) {   // the eleventh is in the second row
                flags |= kMovedUp;
                move.play(1.0f);   // 0x002317C0
                return;
            }
            goTo(at + 1);
            return;
        }
        h.speed = speed;
        h.setBeating(true, 1.0f);
        h.heartState.changeState(FillingHeart::Up);
        ++shownLife;
    } else {
        if (h.quarters == 0) {
            goTo(at - 1);
            return;
        }
        h.speed = 1.0f;
        h.setBeating(true, 1.0f);
        h.heartState.changeState(FillingHeart::Down);
        --shownLife;
    }
}

// 0x00389F74. FIX (A): a heart it has not (past the twentieth) is read through null.
void HeartRow::arrive() {
    FillingHeart& f = *filling;
    if (!f.change.ended())
        return;
    if (to > at) {
        StillHeart* const h = stillAt(at);
        if (!h)
            originalFaults(0x00389FCC, "a heart to be left full that the row has not");
        moveTo(*h, place(at), 0x00389FE4);
        h->m1C->flags |= 2;
        h->full = 1;
        h->look.holdAt(1.0f);
        showRoot(*h, true);
        moveTo(f, place(to), 0x0038A080);
        at = to;
        if (at >= shownMax / 4) {   // one that was not there before
            putAway(f);
            f.reset(4, true, true);
            f.next = kIn;
            shownLife += 4;
            shownMax += 4;
            flash(at);
        } else {
            f.reset(0, false, false);
            f.setBeating(true, speed);
            if (shownMax < maxLife())   // slot +0x3C
                flash(at);
        }
    } else if (to < at) {
        if (to < 0) {   // before the first: it stays, once there is life again
            if (life() == 0)   // slot +0x38
                return;
            f.setBeating(true, speed);
            to = 0;
        } else {
            StillHeart* const h = stillAt(to);
            if (!h)
                originalFaults(0x0038A1C8, "a heart to be left empty that the row has not");
            moveTo(*h, place(at), 0x0038A1E0);
            h->m1C->flags |= 2;
            h->full = 0;
            h->look.holdAt(0.0f);
            showRoot(*h, true);
            moveTo(f, place(to), 0x0038A27C);
            f.reset(4, false, false);
            f.setBeating(true, speed);
            at = to;
        }
    }
    flags &= uint8_t(~kGoing);
}

// 0x0038A4C8
void HeartRow::flash(int32_t heart) {
    if (!flashes)
        return;
    int32_t i = 0;
    while (i < kFlashes && flashes[i].flash.playing())
        ++i;
    if (i == kFlashes)
        return;
    FullHeartEffect& e = flashes[i];
    if (e.m1C) {
        moveTo(e, place(heart), 0x0038A54C);
        showRoot(e, true);
    }
    e.flash.play(1.0f);
}

// --- the play screen's ---

// 0x00273ADC
void PlayHeartRow::startIn() {
    HeartRow::startIn();
    reads = 0;
}

// 0x00273ABC. FIX (A): under no node, the original reads one through null.
bool PlayHeartRow::inEnded() {
    if (!m10)
        originalFaults(0x00273AC0, "a row of hearts under no screen");
    return inPlace(*m10);
}

// 0x00273AF8
void PlayHeartRow::hide() {
    HeartRow::hide();
    reads = 0;
}

// 0x0053AE18, which runs on into 0x005568B0, and 0x0053ADFC into 0x005568A4
int32_t PlayHeartRow::life() const {
    return Object0070FB60::sInstance ? Object0070FB60::sInstance->part10Byte598() : 0;
}
int32_t PlayHeartRow::maxLife() const {
    return Object0070FB60::sInstance ? Object0070FB60::maxLife(Object0070FB60::sInstance) : 0;
}

}  // namespace albw
