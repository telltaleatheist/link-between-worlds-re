// A layout archive as the layout singleton's factory makes it (0x006892D0; vtable 0x006D3B80, 0x9744 bytes): a named
// resource with the archive's accessor at +0xB4, which create_ (0x0023288C) attaches to the file's bytes, gives the two
// fonts of the font holder and fills with every texture under "timg/" (docs/startup-world.md, "Start-up F2"). The
// binary has no type names; this one is ours.
#ifndef ALBW_GAME_LAYOUT_LAYOUT_RESOURCE_H
#define ALBW_GAME_LAYOUT_LAYOUT_RESOURCE_H

#include <cstdint>

#include "game/layout/resource_accessor.h"
#include "game/sead/resource_mgr.h"

namespace albw {

class LayoutArchiveResource : public sead::NamedResource {
public:
    static constexpr uint32_t k3dsSize = 0x9744;
    static constexpr uint32_t kAccessorAt = 0xB4;

    // 0x006892D0 from 0x006892F0, after the block's clear: the named resource, then the accessor.
    LayoutArchiveResource() = default;

    // 0x0023288C: in `heap` when given (made current while it runs), the accessor attached to the archive with the root
    // ".", the font holder's two fonts registered by their names, then each file whose name holds "timg" added as a
    // texture under the name past its first five characters ("" for a shorter one).
    void create_(uint8_t* bytes, uint32_t size, sead::Heap* heap) override;

    nw::lyt::LayoutResourceAccessor accessor;   // +0xB4
};

}  // namespace albw

#endif
