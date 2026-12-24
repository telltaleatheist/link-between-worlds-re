// What a scene asks of Link and of all he has (action_scene.h; docs/link.md, "What a scene does with him"), decompiled by hand: hidden
// and shown again, his materials' colors, the thing he holds let go, and the effect of a warp's floor.
#include "game/actor/actor_shadow.h"
#include "game/common/met_actors.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_links.h"
#include "game/graphics/model_instance.h"
#include "game/player/action_scene.h"
#include "game/player/effect_slots.h"
#include "game/player/player.h"
#include "game/player/player_model.h"

namespace albw {

namespace {

// FIX (A), here and at each originalFaults below: a use through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something of Link's that a scene asks of is not there: used through null");
    return *object;
}

}  // namespace

// 0x001E4A5C, which is the class's own in two of the fifteen built on it.
int32_t Actor007260D0::letGo(uint32_t, const float*) { notPorted(0x001E4A5C); }

namespace player {

// 0x001DC844
void Player::hideForScene(EffectSlotHost& host, bool hide) {
    m6BB = hide;
    LinkModel& body = there(model, 0x0028C034);
    body.setShown(!hide);
    body.setShown(0);
    there(m604, 0x002D16D0).showPainting(0);
    for (EffectSlot* const slot : m630)
        if (slot)
            slot->show(host, 0);
    there(m60C, 0x00151148).setShown(!hide);
    showSecond(!hide);
}

// 0x002D4210
void EffectSlot::setLit(bool on) { there(set, 0x002D421C).setLit(on, 0x002D4220); }

// 0x001DE2B0
void Player::setLit(bool on) {
    there(model, 0x0028C78C).setLit(on);
    for (EffectSlot* const slot : m630)
        there(slot, 0x002D4214).setLit(on);
}

// 0x001DE330
void Player::plainColor(EffectSlotHost& host, int32_t word) {
    there(model, 0x0028C8AC).plainColor(word);
    for (EffectSlot* const slot : m630)
        there(slot, 0x001DE350).restoreWord(host, word);
}

// 0x001DC3C4
int32_t Player::letGo(const float v[3], int32_t mark) {
    if (m620 == 0)
        return 0;
    auto* const held = dynamic_cast<Actor007260D0*>(Object00706E20::find(Object00706E20::sInstance, m620));
    if (held && held->m4F1 != 0) {
        if (held->letGo(m2CC, v) == 0)
            return 0;
        if (mark != 0)
            held->m2E0 |= 2;   // 0x001E48E4
        m620 = 0;
        return 1;
    }
    m620 = 0;
    return 0;
}

// 0x0019C330
void startGo(Actor006F64F4& actor) {
    if (actor.effects.m20)
        startEffect(*actor.effects.m20, "Go");
}

}  // namespace player
}  // namespace albw
