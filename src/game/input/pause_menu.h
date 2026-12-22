// The 0x14-byte singleton the render task's prepare makes at 0x0070BD68 (0x004AB4D0) and the menu it holds: a page
// named "Pause Menu" with two items, "Continue" and "Exit", read with the first controller through a wrapper of its own,
// placed on the top screen (docs/startup-world.md, "Start-up E"). Nothing in the start-up shows it. The binary has no
// type names; these names are ours, from the texts and from what each part does.
#ifndef ALBW_GAME_INPUT_PAUSE_MENU_H
#define ALBW_GAME_INPUT_PAUSE_MENU_H

#include <cstdint>

#include "game/graphics/viewport.h"
#include "game/sead/controller_wrapper.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/obj_array.h"
#include "game/sead/safe_string.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {

// The static object at 0x0079DBA0 (made by the static initializer 0x005C25FC: an orthographic projection at +0x04, a
// look-at camera at +0xB0 and a viewport at +0x108). Of it the start-up reads only the viewport's +0x10 (+0x118).
struct DefaultView0079DBA0 {
    const void* m118 = nullptr;   // +0x118
};
extern DefaultView0079DBA0 gDefaultView;

// 0x0048AB38: the word at 0x00716698, or the one at 0x007257D8 when that is 0. Nothing the start-up runs sets either.
const void* defaultTarget();
extern const void* gTarget00716698;
extern const void* gTarget007257D8;

class MenuInput;

// An item of a list page (0x0048D854, vtable 0x006F546C, 0x64 bytes): its number, its text and its place in the page.
struct MenuItem {
    static constexpr uint32_t k3dsSize = 0x64;
    MenuItem() : node(this) {}   // 0x0048D854; the node is cleared by the page (0x003305B8)

    int32_t index = -1;                // +0x04
    int32_t m08 = -1;                  // +0x08
    uint32_t m0C = 0;                  // +0x0C
    sead::FixedSafeString<64> text;    // +0x10
    sead::TListNode<MenuItem> node;    // +0x5C
};

// A menu's page (0x00494CF8, vtable 0x006F69A4, 0x84 bytes): a disposer that joins the heap holding it, its places in
// its input's two lists, its input, a page given (0 here), the view and its name.
class MenuPage : public sead::IDisposer {
public:
    // 0x00494CF8
    MenuPage(uint32_t address3ds, MenuPage* m24_, const sead::SafeString& name_);

    sead::TListNode<MenuPage> pageNode;      // +0x10: in the input's pages (+0x04)
    sead::TListNode<MenuPage> historyNode;   // +0x18: in the input's history (+0x14)
    MenuInput* input = nullptr;              // +0x20
    MenuPage* m24;                           // +0x24
    uint32_t m28 = 0, m2C = 0, m30 = 0;      // +0x28
    const DefaultView0079DBA0* view = nullptr;   // +0x34
    sead::FixedSafeString<64> name;          // +0x38

    // Slot +0x14 (0x00494850), the same for both kinds of page: its items drawn. Not ported, stops the program.
    void draw();
};

// A page of items (vtable 0x006F5488, 0x9C bytes, built in 0x003304CC to 0x0033052C): its items' list and their slots,
// two of 0x64 bytes in one block from the current heap (0x0010CEE0), each free slot naming the next.
class ListPage : public MenuPage {
public:
    static constexpr uint32_t k3dsSize = 0x9C;
    ListPage(uint32_t address3ds, const sead::SafeString& name_) : MenuPage(address3ds, nullptr, name_) {}

    // 0x00330584 to 0x003305D8: an item from the next free slot, at the list's end; null when the list is full.
    MenuItem* addItem(uint32_t fault);

    sead::ListImpl items;                                     // +0x84
    sead::ObjArray<MenuItem>::FreeSlot* freeHead = nullptr;   // +0x90
    void* slots = nullptr;                                    // +0x94
    int32_t maxItems = 0;                                     // +0x98
};

// What reads the controller for a menu (0x004A0AFC, vtable 0x006F7A94, 0x1C8 bytes): its pages, the pages left behind
// (a history), the page shown, a wrapper following the first controller with six buttons (0x006A8A88) and how they
// repeat, the area and the view.
class MenuInput {
public:
    static constexpr uint32_t k3dsSize = 0x1C8;
    // 0x004A0AFC
    explicit MenuInput(uint32_t address3ds);

    // 0x004A0988: the page at the pages' end, given the input and its view.
    void addPage(MenuPage* page);
    // 0x004A09C4: `page` shown. When it is in the history it and the pages after it leave the history; otherwise,
    // with `remember`, the page shown until now joins the history's end. Nothing for the page already shown or null.
    void showPage(MenuPage* page, bool remember);
    // 0x004A0AA8: the page shown drawn, unless +0x28 is 0; the default view given its target first when it has none.
    void draw();

    sead::OffsetList pages;                          // +0x04: offset 0x10
    sead::OffsetList history;                        // +0x14: offset 0x18
    MenuPage* current = nullptr;                     // +0x24
    uint8_t m28 = 1;                                 // +0x28
    const display::Viewport* area = nullptr;         // +0x2C
    sead::ControllerWrapper wrapper;                 // +0x30
    uint8_t m1C0 = 0;                                // +0x1C0
    DefaultView0079DBA0* view = &gDefaultView;       // +0x1C4
};

// The pause menu (0x003303D4, vtable 0x006E16DC, 0x1F4 bytes): a disposer in the current heap, its input, the area
// it is drawn in and a flag.
class PauseMenu : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x1F4;
    // 0x003303D4
    explicit PauseMenu(uint32_t address3ds);
    // 0x00330390: while it is up (+0x1F0) and the engine is paused, its area set and its page drawn.
    void draw();

    MenuInput input;          // +0x010
    display::Viewport area;   // +0x1D8: the top screen's viewport copied, then moved (0x0070BD58)
    uint8_t m1F0 = 0;         // +0x1F0
};

class PauseMenuHolder {
public:
    static constexpr uint32_t k3dsSize = 0x14;

    static PauseMenuHolder* sInstance;                                    // 0x0070BD68
    static sead::SingletonDisposer<PauseMenuHolder>* sSingletonDisposer_;   // 0x0070BD6C
    // 0x004AB4D0: made once in `heap` (the current heap when null), its menu in the current heap; with no room for the
    // holder, null; with none for the menu, no menu.
    static PauseMenuHolder* createInstance(sead::Heap* heap);
    // 0x004AB548, the disposer's destructor (vtable 0x006F8000) past its check: the instance let go.
    static void deleteSingleton_();

    // The menu's part of the top screen's draw (0x00330388) and of the right eye's (0x004AB5F0), which go on into the same
    // code, 0x00330390.
    static void drawLeft(PauseMenuHolder* self);
    static void drawRight(PauseMenuHolder* self);

    PauseMenuHolder(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {}

    sead::SingletonDisposer<PauseMenuHolder> singletonDisposer;   // +0x00
    PauseMenu* menu = nullptr;                                    // +0x10
};

}  // namespace albw

#endif
