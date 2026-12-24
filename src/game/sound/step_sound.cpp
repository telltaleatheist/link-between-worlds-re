// A footstep's sound started, a little softer and lower each time by chance (link_steps.h).
#include "crt/arm_float.h"
#include "game/app/game_input.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/player/player.h"
#include "game/sound/link_steps.h"
#include "game/sound/sound_library.h"
#include "game/sound/sound_system.h"

namespace albw {
namespace sound {

namespace {

constexpr uint32_t kShadowPlayer = 0x04000008;   // the sound player of Shadow Link's steps

// From 0 to 1, by the game's own random numbers.
float chance() {
    if (!GameInput::sInstance)
        originalFaults(0x00111A64, "no game input");   // FIX (A): docs/fixes.md
    return float(GameInput::sInstance->random.getU32()) * 0x1p-32f;
}

}  // namespace

// 0x001E05E8
void Entry109A64::setPitch(float pitch) {
    m118 = pitch;
    if (!handle)
        originalFaults(0x0057D86C, "an entry with no handle");
    if (handle->attached())
        soundLibrary().setSoundCC(*handle->sound, pitch);
}

// 0x0025B824
void Part10A464::setPitch(float pitch) {
    if (entry)
        entry->setPitch(pitch);
}

// 0x0025B7D8
void Part10A464::setPlayer(uint32_t player) {
    if (player <= 0x04000001u || player >= 0x0400000Bu)
        return;
    m14 |= 2;
    m20 = player;
    if (entry)
        entry->setPlayer(player);
}

// 0x004EA868
bool startStep(SoundSystem& sound, const sead::SafeString& name, Part10A464* record, bool shadow, float rate) {
    Part10A464 own(0x00000000);   // sp: let go of at the end
    if (!record)
        record = &own;
    Actor006F64F4* const from = shadow ? sound.shadowLink : sound.player;
    if (!from)
        return false;
    if (shadow)
        record->setPlayer(kShadowPlayer);
    if (!from->playSound(name, record))
        return false;
    const float pace = rate * 0.5f;
    const float softer = 1.0f - chance() * 0.2f;
    record->setVolume(softer * (pace > 1.0f ? 1.0f : pace), 0);
    const float higher = chance() * 0.1f + 0.9f;
    record->setPitch(higher + pace * 0.1f);
    return true;
}

}  // namespace sound
}  // namespace albw
