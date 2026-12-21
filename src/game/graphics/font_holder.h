// The 0x18-byte singleton the render task's prepare makes at 0x0070D780 (0x0013B418) and fills with the game's two
// fonts (0x0013B020): "MessageFont.bffnt" and "HyliaFont.bffnt" from the region's "Font" folder, each an nw::font
// ResFont (docs/fonts.md, "The game's own reader"). The binary has no type names; these names are ours.
#ifndef ALBW_GAME_GRAPHICS_FONT_HOLDER_H
#define ALBW_GAME_GRAPHICS_FONT_HOLDER_H

#include <cstdint>

#include "game/graphics/res_font.h"
#include "game/sead/safe_string.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {

// A font as the holder makes it (0x50 bytes): the ResFont, then its file's name.
struct GameFont : nw::font::ResFont {
    static constexpr uint32_t k3dsSize = 0x50;
    sead::SafeString name;   // +0x48: the file's name, the table's own text
};

// A row of the table at 0x0076F090 (two SafeStrings, 0x10 bytes), which 0x0013B020 fills the first time it runs
// (behind the guard at 0x0070D788): a folder ("": the region's "Font" folder) and a file name ("": none).
struct FontFileEntry {
    const char* folder;
    const char* name;
};
extern const FontFileEntry kFontFiles[2];

class FontHolder {
public:
    static constexpr uint32_t k3dsSize = 0x18;

    static FontHolder* sInstance;                                    // 0x0070D780
    static sead::SingletonDisposer<FontHolder>* sSingletonDisposer_;   // 0x0070D784
    // 0x0013B418: made once in `heap` (the current heap when null); with no room, null.
    static FontHolder* createInstance(sead::Heap* heap);
    // 0x0013B47C, the disposer's destructor (vtable 0x006EF5B8) past its check: the instance let go.
    static void deleteSingleton_();

    FontHolder(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {}

    // 0x0013B020: each row of the table with a name loaded from its folder (the region's "Font" folder when it has
    // none) through the resource root, the file read into `heap` at 0x80; a file with bytes made a font in `heap`
    // and kept in its place (+0x10, +0x14) of `holder` (the prepare gives the instance, null when it was not made).
    // The prepare gives a third argument, 0, which it never reads.
    static void loadFonts(FontHolder* holder, sead::Heap* heap);

    sead::SingletonDisposer<FontHolder> singletonDisposer;   // +0x00
    GameFont* fonts[2] = {};                                 // +0x10: left as the heap's memory was until loaded
};

}  // namespace albw

#endif
