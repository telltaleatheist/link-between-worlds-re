// A layout archive resource (layout_resource.h), decompiled by hand.
#include "game/layout/layout_resource.h"

#include "game/common/not_ported.h"
#include "game/graphics/font_holder.h"
#include "game/sead/heap.h"

namespace albw {

namespace {

// 0x00232A10 to 0x00232AEC: whether `text` holds "timg" anywhere, as sead's SafeString::findIndex compares (the texts'
// lengths capped at 0x40000, a longer one taken as empty).
bool holdsTimg(const char* text) {
    static const char kTimg[] = "timg";   // 0x00232BB0
    auto length = [](const char* s) {
        int32_t n = 0;
        while (n <= 0x40000 && s[n] != 0)
            ++n;
        return n > 0x40000 ? 0 : n;
    };
    const int32_t n = length(text);
    const int32_t m = length(kTimg);
    for (int32_t i = 0; n - m >= i; ++i) {
        const char* at = text + i;
        bool same = true;
        if (at != kTimg) {
            for (int32_t j = 0; j < (m > 0x40000 ? 0x40000 : m); ++j) {
                const int8_t c = int8_t(at[j]);
                if (c == 0 && kTimg[j] == 0)
                    break;
                if (c == 0 || kTimg[j] == 0 || c != int8_t(kTimg[j])) {
                    same = false;
                    break;
                }
            }
        }
        if (same)
            return true;
    }
    return false;
}

const GameFont* fontOf(const FontHolder* holder, int32_t i) {
    const GameFont* f = holder->fonts[i];
    if (!f)   // FIX (A): the original reads the font's name through null
        originalFaults(i == 0 ? 0x002328E0 : 0x0023290C, "no font in the font holder: its name read through null");
    return f;
}

}  // namespace

// 0x0023288C. FIX (A): with no font holder the original reads its fonts through null.
void LayoutArchiveResource::create_(uint8_t* bytes, uint32_t size, sead::Heap* heap) {
    sead::ScopedCurrentHeapSetter current(heap);   // 0x0010983C, and again at the end
    accessor.attach(bytes, size, ".");             // 0x003FF1AC
    const FontHolder* holder = FontHolder::sInstance;
    if (!holder)
        originalFaults(0x002328D8, "no font holder: its fonts read through null");
    for (int32_t i = 0; i < 2; ++i) {
        const GameFont* f = fontOf(holder, i);
        accessor.registerFont(f->name.cstr(), f, 0);   // 0x003FDE0C
    }
    nw::lyt::ArcExtractor walk;   // 0x003FDD44, on the stack
    walk.prepare(bytes, size);    // 0x003FD9B4: its answer is not looked at
    int32_t handle = 0;
    nw::lyt::EntryName names[1];
    names[0][0] = 0;
    while (walk.readEntries(&handle, names, 1) != 0) {   // 0x003FDC34
        if (!holdsTimg(names[0]))
            continue;
        int32_t n = 0;
        while (n <= 0x40000 && names[0][n] != 0)
            ++n;
        const char* name = n <= 0x40000 && n >= 5 ? names[0] + 5 : "";   // "" is 0x006C57E0
        accessor.addTexture(name);   // 0x0026E810
    }
    walk.clearEntries();   // 0x003FDD6C
}

}  // namespace albw
