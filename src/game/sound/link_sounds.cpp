// Link's own sounds (link_sounds.h).
#include "game/sound/link_sounds.h"

#include "game/common/not_ported.h"
#include "game/player/effect_slots.h"
#include "game/player/player.h"
#include "game/sound/link_steps.h"
#include "game/sound/sound_system.h"

namespace albw {
namespace sound {

// 0x004EB5E8
void landing(SoundSystem& sound) {
    if (!sound.player)
        return;
    sead::FixedSafeString<64> name;
    name.copy(sead::SafeString("SE_PL_LANDING"));   // 0x00688F58
    namedByGround(sound, name);
    name.assureTermination();
    sound.player->playSound(sead::SafeString(name.cstr()), nullptr);
}

// 0x004EAF8C
void speak(SoundSystem& sound, const sead::SafeString& name, Part10A464* record) {
    name.assureTermination();
    const uint32_t first = sound.itemId(sead::SafeString(name.cstr()));
    sead::FixedSafeString<32> said;
    sead::BufferedSafeString(said).format("%s_1", name.cstr());
    said.assureTermination();
    if (sound.itemId(sead::SafeString(said.cstr())) == 0xFFFFFFFFu) {
        said.copy(name);
        sound.m6C = int32_t(first);
    } else {
        sound.m6C = anotherVersion(first, sound.m6C);
        const char* const label = sound.itemLabel(uint32_t(sound.m6C));
        if (!label)
            originalFaults(0x004994BC, "a voice the archive has no label for");   // FIX (A): docs/fixes.md
        sead::BufferedSafeString(said).format(label);
    }
    if (sound.player)
        sound.player->playFollowingSound(sead::SafeString(said.cstr()), record);
}

// 0x004EB418
void thrown(SoundSystem& sound, Actor006F64F4* by, bool speaks) {
    if (!by)
        by = sound.player;
    if (by)
        by->playSound(sead::SafeString("SE_OBJ_PL_THROW"), nullptr);
    if (speaks)
        speak(sound, sead::SafeString("SE_PV_THROW_S"), nullptr);
}

// 0x004EBA34
void swordPutAway(SoundSystem& sound) {
    if (sound.player && sound.m78[8])   // +0x80
        sound.player->playSound(sead::SafeString("SE_PL_SWORD_PUT_IN"), nullptr);
}

// 0x004EBA98
void swordSwung(SoundSystem& sound) {
    if (!sound.player)
        return;
    const uint32_t first = sound.itemId(sead::SafeString("SE_PL_Sword_SWING"));
    sound.player->playNumberedSound(first + uint32_t(player::gameSlotHost().stateLevel(&sound.player->part40C)), nullptr);
}

}  // namespace sound
}  // namespace albw
