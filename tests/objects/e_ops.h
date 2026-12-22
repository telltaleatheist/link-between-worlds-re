// Start-up E's ops on our side of startup_render.py (its 'rtop', 'rfont', 'rpause', 'r850' and 'r898'): each singleton
// made with the task's heap current, then written out in the 3DS layout (e_image.h).
#ifndef ALBW_TESTS_OBJECTS_E_OPS_H
#define ALBW_TESTS_OBJECTS_E_OPS_H

#include <sstream>
#include <string>
#include <vector>

#include "block_image.h"
#include "e_image.h"
#include "game/common/object_0070b850.h"
#include "game/common/object_0070b898.h"
#include "game/graphics/font_holder.h"
#include "game/graphics/viewport.h"
#include "game/input/pause_menu.h"
#include "game/sead/framework.h"
#include "game/sead/heap.h"
#include "game/sead/task_scene.h"

namespace objtest {
namespace e_ops {

inline std::string hex(uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "%x", v);
    return b;
}
inline uint32_t addr(const void* p) { return p ? sead::Heap::address3ds(p) : 0; }

inline std::string print(BlockImage& image) {
    std::ostringstream out;
    image.print(out);
    return out.str();
}

// The table's guard (0x0070D788): set the first time 0x0013B020 runs.
inline bool& fontsLoaded() {
    static bool loaded = false;
    return loaded;
}

// The pages 'rpage' made, and the pause menu's own (its input's first).
inline std::vector<albw::MenuPage*>& pages() {
    static std::vector<albw::MenuPage*> made;
    return made;
}
inline albw::MenuPage* pages0(const albw::MenuInput& in) {
    return static_cast<const sead::TListNode<albw::MenuPage>*>(in.pages.startEnd.next)->data;
}

// A singleton made with the task's heap current, its block written by `write` when it is new, then its two words.
template <class T, class Make, class Write>
std::string singleton(sead::Heap* heap, uint32_t words, std::string& answer, Make make, Write write) {
    BlockImage image;
    const bool had = T::sInstance != nullptr;
    {
        sead::ScopedCurrentHeapSetter current(heap);
        answer = hex(addr(make()));
    }
    if (T::sInstance && !had)
        write(image, *T::sInstance);
    e_image::words<T>(image, words);
    return print(image);
}

// What the prepare's start-up E and F calls made, read as 'rfont 1', 'rpause' and 'r850' read a new one; of the layout
// singleton, only its two words ('rpwire', render_ops.cpp).
inline std::string wireBlocks() {
    using albw::FontHolder;
    BlockImage image;
    if (FontHolder* h = FontHolder::sInstance) {
        fontsLoaded() = true;   // the prepare loads its fonts right after making it
        bool made[2];
        for (int i = 0; i < 2; ++i)
            made[i] = h->fonts[i] != nullptr;
        e_image::fontHolder(image, *h, true, made);
        for (int i = 0; i < 2; ++i) {
            if (!made[i])
                continue;
            e_image::font(image, *h->fonts[i]);
            if (h->fonts[i]->file.bytes)
                e_image::fontFile(image, h->fonts[i]->file);
        }
    }
    e_image::words<FontHolder>(image, e_image::kFontHolder);
    e_image::fontTable(image, fontsLoaded());
    if (albw::PauseMenuHolder::sInstance)
        e_image::pauseHolder(image, *albw::PauseMenuHolder::sInstance);
    e_image::words<albw::PauseMenuHolder>(image, e_image::kPauseHolder);
    e_image::defaultView(image);
    if (albw::Object70B850::sInstance)
        e_image::object850(image, *albw::Object70B850::sInstance);
    e_image::words<albw::Object70B850>(image, e_image::kObject850);
    e_image::words<albw::Object70B898>(image, e_image::kObject898);
    return print(image);
}

inline bool op(const std::string& op, const std::vector<std::string>& words, sead::Heap* heap, sead::TaskRender* task,
               sead::GameFrameworkCtr* fw, std::string& answer, std::string& blocks) {
    auto x = [&](size_t i) { return i < words.size() ? uint32_t(std::stoul(words[i], nullptr, 16)) : 0u; };
    if (op == "rtop") {   // the task made the instance (0x0014B1B0, the root task's callback 0x004ECDA8 for it), and the
                          // top screen's viewport (layer 6, in VRAM) made as the prepare makes it, at the task's +0x1B0; with 1, the bottom's
        using albw::display::RenderViewport;
        task->makeInstance();
        sead::ScopedCurrentHeapSetter current(heap);
        auto make = [&](uint32_t layer) {
            RenderViewport* v = nullptr;
            if (void* block = sead::allocFromCurrentHeap(RenderViewport::k3dsSize, sizeof(RenderViewport))) {
                const albw::display::ScreenTarget* t = fw->screenTarget(layer);
                RenderViewport::checkTarget(t);
                v = new (block) RenderViewport(*t, true);
            }
            return v;
        };
        task->m1B0 = make(6);
        answer = hex(addr(task->m1B0));
        if (x(0)) {   // the bottom screen's (layer 9) at +0x1B4
            task->m1B4 = make(9);
            answer += "," + hex(addr(task->m1B4));
        }
        return true;
    }
    if (op == "rpage") {   // another page (0x00494CF8, named as the pause menu's own, 0x84 bytes from the task's heap)
                           // added to the pause menu's input (0x004A0988)
        albw::PauseMenu* menu = albw::PauseMenuHolder::sInstance->menu;
        void* block = sead::allocFromHeap(0x84, heap, 4, sizeof(albw::MenuPage));
        auto* page = new (block) albw::MenuPage(sead::Heap::address3ds(block), nullptr, sead::SafeString(menu->input.current->name.cstr()));
        menu->input.addPage(page);
        pages().push_back(page);
        answer = hex(addr(page));
        return true;
    }
    if (op == "rshow") {   // 0x004A09C4 on the pause menu's input for page i (0 its own, then those 'rpage' made; ff
                           // none) with `remember` r: the history's head, the page shown and each page's place in it
        albw::PauseMenu* menu = albw::PauseMenuHolder::sInstance->menu;
        albw::MenuInput& in = menu->input;
        const uint32_t i = x(0);
        albw::MenuPage* page = i == 0xFF ? nullptr : i == 0 ? pages0(in) : pages()[i - 1];
        in.showPage(page, x(1) != 0);
        BlockImage image;
        const uint32_t at = sead::Heap::address3ds(menu) + 0x10;
        image.name(&in, at);
        e_image::menuHistory(image, in, at);
        blocks = print(image);
        return true;
    }
    if (op == "rff") {   // a font file of the test's own (its bytes in hex, '-' for the last one again) in a block of
                         // the task's heap at 0x80, and a ResFont (0x00421244) set from it (0x00420F0C), twice when a is 1
        static nw::font::FontFile last;
        static bool rebuilt = false;   // the file came in as CFNT or FFNT (e_image::fontFile)
        if (words.at(0) != "-") {
            const std::string& h = words[0];
            const uint32_t n = uint32_t(h.size() / 2);
            auto* bytes = static_cast<uint8_t*>(sead::allocFromHeap(n, heap, 0x80, n));
            for (uint32_t i = 0; i < n; ++i)
                bytes[i] = uint8_t(std::stoul(h.substr(2 * i, 2), nullptr, 16));
            last = {bytes, n, sead::Heap::address3ds(bytes)};
            const uint32_t magic = n >= 4 ? albw_ctr::le32(bytes) : 0;
            rebuilt = magic == nw::font::kMagicCfnt || magic == nw::font::kMagicFfnt;
        }
        void* block = sead::allocFromHeap(nw::font::ResFont::k3dsSize, heap, 4, sizeof(nw::font::ResFont));
        auto* font = new (block) nw::font::ResFont;
        const bool first = font->setResource(last);
        const bool second = x(1) ? font->setResource(last) : false;
        answer = hex(first) + "," + hex(second);
        BlockImage image;
        e_image::resFont(image, *font);
        e_image::fontFile(image, last, rebuilt);
        blocks = print(image);
        return true;
    }
    if (op == "rfont") {   // the font holder made (0x0013B418 with no heap), then its fonts loaded (0x0013B020)
        using albw::FontHolder;
        BlockImage image;
        const bool had = FontHolder::sInstance != nullptr;
        const albw::GameFont* before[2] = {};
        if (had)
            for (int i = 0; i < 2; ++i)
                before[i] = FontHolder::sInstance->fonts[i];
        {
            sead::ScopedCurrentHeapSetter current(heap);
            answer = hex(addr(FontHolder::createInstance(nullptr)));
            fontsLoaded() = true;
            FontHolder::loadFonts(FontHolder::sInstance, x(0) ? heap : nullptr);
        }
        if (FontHolder* h = FontHolder::sInstance) {
            // Only what this call wrote: the holder when new, and each font made now (a new block every load).
            bool made[2];
            for (int i = 0; i < 2; ++i)
                made[i] = h->fonts[i] && h->fonts[i] != before[i];
            e_image::fontHolder(image, *h, !had, made);
            for (int i = 0; i < 2; ++i) {
                if (!made[i])
                    continue;
                e_image::font(image, *h->fonts[i]);
                if (h->fonts[i]->file.bytes)
                    e_image::fontFile(image, h->fonts[i]->file);
            }
        }
        e_image::words<FontHolder>(image, e_image::kFontHolder);
        e_image::fontTable(image, fontsLoaded());
        blocks = print(image);
        return true;
    }
    if (op == "rpause") {   // the pause menu's holder made (0x004AB4D0 with no heap)
        blocks = singleton<albw::PauseMenuHolder>(
            heap, e_image::kPauseHolder, answer, [] { return albw::PauseMenuHolder::createInstance(nullptr); },
            [](BlockImage& i, const albw::PauseMenuHolder& h) { e_image::pauseHolder(i, h); });
        BlockImage view;
        e_image::defaultView(view);
        blocks += " " + print(view);
        return true;
    }
    if (op == "r850") {   // 0x001664CC with no heap
        blocks = singleton<albw::Object70B850>(
            heap, e_image::kObject850, answer, [] { return albw::Object70B850::createInstance(nullptr); },
            [](BlockImage& i, const albw::Object70B850& o) { e_image::object850(i, o); });
        return true;
    }
    if (op == "r898") {   // 0x00503BE4 with no heap
        blocks = singleton<albw::Object70B898>(
            heap, e_image::kObject898, answer, [] { return albw::Object70B898::createInstance(nullptr); },
            [](BlockImage& i, const albw::Object70B898& o) { e_image::object898(i, o); });
        return true;
    }
    return false;
}

}  // namespace e_ops
}  // namespace objtest

#endif
