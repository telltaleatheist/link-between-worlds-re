// Link's footsteps (link_steps.h).
#include "game/sound/link_steps.h"

#include <cstdint>

#include "game/app/game_input.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070a500.h"
#include "game/common/world_objects.h"
#include "game/player/player.h"
#include "game/sound/sound_system.h"

namespace albw {
namespace sound {

void (*g_startStep)(SoundSystem&, const sead::FixedSafeString<64>&, float) =
    [](SoundSystem&, const sead::FixedSafeString<64>&, float) { notPorted(0x004EA868); };

// 0x004EBC10
bool namedByGround(SoundSystem& sound, sead::FixedSafeString<64>& name) {
    if (!sound.player)
        return false;
    const Object0070FB60* const link = Object0070FB60::sInstance;
    if (!link)
        originalFaults(0x005569EC, "no object at 0x0070FB60");   // FIX (A): docs/fixes.md
    if (!link->m18)
        originalFaults(0x004EBC38, "Link has nothing to stand with");   // FIX (A): docs/fixes.md
    const uint8_t kind = link->m18->ground.kind;   // 0x005569EC
    if (kind >= 25)
        originalFaults(0x004B0710, "a ground kind past the 25 names");   // FIX (A): docs/fixes.md
    const char* const ground = groundMaterialName(kind);
    if (!ground)
        return false;
    name.assureTermination();
    sead::FixedSafeString<64> with;
    sead::BufferedSafeString(with).format("%s_%s", name.cstr(), ground);
    with.assureTermination();
    if (sound.itemId(sead::SafeString(with.cstr())) == 0xFFFFFFFFu)
        return false;
    name.append(sead::SafeString("_"), -1);
    name.append(sead::SafeString(ground), -1);
    return true;
}

// 0x004EB78C
void footstep(SoundSystem& sound, float rate) {
    if (!sound.player)
        return;
    sead::FixedSafeString<64> name;
    name.copy(sead::SafeString("SE_PL_FOOTSTEP"));   // 0x00688F58 of the text the word at 0x00711F70 points to
    namedByGround(sound, name);
    name.assureTermination();
    const uint32_t first = sound.itemId(sead::SafeString(name.cstr()));
    GameInput* const input = GameInput::sInstance;
    if (!input)
        originalFaults(0x00111A64, "no game input");   // FIX (A): docs/fixes.md
    const auto version = [input] { return uint32_t((uint64_t(input->random.getU32()) * 3) >> 32); };
    uint32_t id = first + version();
    while (id == uint32_t(sound.m70))
        id = first + version();
    sound.m70 = int32_t(id);
    const char* const label = sound.itemLabel(id);
    if (!label)
        originalFaults(0x004994BC, "a footstep the archive has no label for");   // FIX (A): docs/fixes.md
    sead::BufferedSafeString(name).format(label);
    g_startStep(sound, name, rate);
}

}  // namespace sound
}  // namespace albw
