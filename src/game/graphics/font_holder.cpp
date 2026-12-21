// The font holder (font_holder.h), decompiled by hand.
#include "game/graphics/font_holder.h"

#include <new>

#include "game/app/engine_singleton.h"
#include "game/app/resource_root.h"
#include "game/common/not_ported.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"

namespace albw {

FontHolder* FontHolder::sInstance;
sead::SingletonDisposer<FontHolder>* FontHolder::sSingletonDisposer_;

// 0x0076F090, filled by 0x0013B054 to 0x0013B084: the folders are the text at 0x0013B3D0 (empty), the names those at
// 0x0013B3D4 and 0x0013B3E8.
const FontFileEntry kFontFiles[2] = {{"", "MessageFont.bffnt"}, {"", "HyliaFont.bffnt"}};

// 0x0013B418
FontHolder* FontHolder::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(FontHolder));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        FontHolder* h = new (block) FontHolder(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &h->singletonDisposer;
        sInstance = h;
    }
    return sInstance;
}

// 0x0013B47C
void FontHolder::deleteSingleton_() { sInstance = nullptr; }

// 0x0013B020. A name or folder is empty when it is the empty text itself or compares equal to it (the compare, as
// sead's SafeString == does, stops at 0x40000 characters).
void FontHolder::loadFonts(FontHolder* holder, sead::Heap* heap) {
    for (int32_t i = 0; i < 2; ++i) {
        const FontFileEntry& e = kFontFiles[i];
        if (sead::SafeString(e.name).isEqual(sead::SafeString("")))
            continue;
        sead::FixedSafeString<64> folder;   // a BufferedSafeString over 0x40 bytes of the stack
        if (sead::SafeString(e.folder).isEqual(sead::SafeString(""))) {
            if (!EngineSingleton::sInstance)   // FIX (A): the original reads the region's text through null
                originalFaults(0x0013B204, "no engine singleton at 0x00712468");
            sead::BufferedSafeString(folder).format("%s/Font",
                                                    EngineSingleton::sInstance->locale.region.cstr());   // 0x004994B0
        } else {
            folder.copy(sead::SafeString(e.folder));
        }
        sead::ResourceLoadArg arg;   // built on the stack from 0x0013B2B4 to 0x0013B33C
        arg.path = sead::SafeString(e.name);
        arg.heap2 = heap;
        arg.loadAlignment = 0x80;
        arg.archiveName = sead::SafeString(folder.cstr());
        arg.b34 = 7;
        arg.b35 = 0;
        arg.b36 = 0xE;
        arg.b37 = 1;
        arg.b38 = 1;
        if (!ResourceRoot::sInstance)   // FIX (A): the original calls the load on a null root
            originalFaults(0x0013B348, "no resource root at 0x00712538");
        const sead::NamedResource* file = ResourceRoot::sInstance->load(arg);
        if (!file)   // FIX (A): the original reads the resource's bytes through null
            originalFaults(0x0013B34C, "a font file not loaded");
        if (!file->data)
            continue;
        void* block = sead::allocFromHeap(GameFont::k3dsSize, heap, 4, sizeof(GameFont));   // 0x0010CF28
        GameFont* font = nullptr;
        if (block) {
            font = new (block) GameFont;   // 0x00421244
            font->name = sead::SafeString("");   // 0x006C57E0
        }
        if (!holder)   // FIX (A): the original stores the font through a null holder
            originalFaults(0x0013B39C, "no font holder at 0x0070D780");
        holder->fonts[i] = font;
        if (!font)   // FIX (A): the original sets the resource of a null font, reading its +0x08
            originalFaults(0x00420F18, "no room for a font");
        nw::font::FontFile f;
        f.bytes = file->data;
        f.size = file->dataSize;
        f.address3ds = sead::Heap::address3dsOf(file->data);
        font->setResource(f);   // 0x00420F0C
        font->name = sead::SafeString(e.name);
    }
}

}  // namespace albw
