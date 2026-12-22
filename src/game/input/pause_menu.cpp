// The pause menu and its holder (pause_menu.h), decompiled by hand.
#include "game/input/pause_menu.h"

#include <new>

#include "game/app/engine_singleton.h"
#include "game/common/not_ported.h"
#include "game/sead/controller_mgr.h"
#include "game/sead/heap.h"
#include "game/sead/task_scene.h"

namespace albw {

DefaultView0079DBA0 gDefaultView;
const void* gTarget00716698 = nullptr;
const void* gTarget007257D8 = nullptr;

PauseMenuHolder* PauseMenuHolder::sInstance;
sead::SingletonDisposer<PauseMenuHolder>* PauseMenuHolder::sSingletonDisposer_;

namespace {

// The six buttons the menu's wrapper reads (0x006A8A88): A, B, then 16 to 19 (the + pad's four ways).
constexpr uint8_t kMenuButtons[6] = {0, 1, 16, 17, 18, 19};

// The rectangle the static initializer 0x005E6138 writes at 0x0070BD58: a width and height, then where it starts.
constexpr float kAreaWidth = 90.0f, kAreaHeight = 28.0f, kAreaX = 155.0f, kAreaBottom = 138.0f;

// The two items' texts (0x0074FAD0, two SafeStrings the static initializer 0x005E6138 makes: 0x005E6240, 0x005E624C).
const char* const kItems[2] = {"Continue", "Exit"};

// The top screen's viewport (the render task's +0x1B0), copied.
display::Viewport topViewport() {
    if (!sead::TaskRender::sInstance)   // FIX (A): the original reads the task's +0x1B0 through null
        originalFaults(0x00330404, "no render task at 0x00712F70");
    const display::RenderViewport* v = sead::TaskRender::sInstance->m1B0;
    if (!v)   // FIX (A): the original copies the viewport from null
        originalFaults(0x00330410, "no top screen viewport at the render task's +0x1B0");
    return *v;
}

// The view's target taken when it has none.
void giveTarget(DefaultView0079DBA0& view) {
    if (!view.m118) {
        if (const void* t = defaultTarget())
            view.m118 = t;
    }
}

}  // namespace

// 0x0048AB38
const void* defaultTarget() { return gTarget00716698 ? gTarget00716698 : gTarget007257D8; }

// 0x00494CF8: the disposer (0x0010CE7C), then the name copied (at most 63 characters).
MenuPage::MenuPage(uint32_t address3ds, MenuPage* m24_, const sead::SafeString& name_)
    : IDisposer(address3ds), pageNode(this), historyNode(this), m24(m24_) {
    name.copy(name_);
}

// 0x00330584 to 0x003305D8. FIX (A): with no slot (a full list, or no block for the slots) the original writes the
// item through null; ours stops there.
MenuItem* ListPage::addItem(uint32_t fault) {
    if (items.count >= maxItems || !freeHead)
        originalFaults(fault, "no slot for a menu item");
    sead::ObjArray<MenuItem>::FreeSlot* slot = freeHead;
    freeHead = slot->next;
    MenuItem* item = new (static_cast<void*>(slot)) MenuItem;   // 0x0048D854
    items.pushBack(&item->node);                               // 0x0010F1DC
    return item;
}

// 0x004A0AFC: the lists (their offsets 0x10 and 0x18 written last), the wrapper (0x0049481C) at +0x30 following the
// manager's first controller when there is one (0x004981A4, its repeat settings copied), its six buttons (0x004945FC)
// and their repeat (0x0048F4A4: none for A and B, 30 frames then every 5 for the + pad), and the default view's target
// set when it has none.
MenuInput::MenuInput(uint32_t address3ds) : wrapper(address3ds + 0x30) {
    pages.offset = 0x10;
    history.offset = 0x18;
    sead::ControllerMgr* mgr = sead::ControllerMgr::sInstance;
    if (mgr && mgr->controllers.ptrNum > 0)
        wrapper.registerWith(mgr->controllers.at(0), true);
    wrapper.setPadConfig(6, kMenuButtons, false);
    wrapper.base.setPadRepeat(3, 0, 0);
    wrapper.base.setPadRepeat(0x3C, 0x1E, 5);
    giveTarget(*view);
}

// 0x004A0988
void MenuInput::addPage(MenuPage* page) {
    pages.pushBack(&page->pageNode);
    page->input = this;
    page->view = view;
}

// 0x004A09C4
void MenuInput::showPage(MenuPage* page, bool remember) {
    if (current == page || !page)
        return;
    if (current) {
        bool found = false;
        for (sead::ListNode* n = history.startEnd.next; n != &history.startEnd;) {
            sead::ListNode* next = n->next;
            if (found || static_cast<sead::TListNode<MenuPage>*>(n)->data == page) {
                history.erase(n);
                found = true;
            }
            n = next;
        }
        if (remember && !found)
            history.pushBack(&current->historyNode);
    }
    current = page;
}

// 0x003303D4: the disposer in the current heap (0x0010DA7C with option 3), the input, the area (the top screen's
// viewport moved to the rectangle at 0x0070BD58, from the bottom of the screen up), then the page "Pause Menu" in the
// current heap with its two slots, added to the input and shown, and its two items.
PauseMenu::PauseMenu(uint32_t address3ds)
    : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds), input(address3ds + 0x10), area(topViewport()) {
    // 0x00330434 to 0x00330478: single-precision steps, in this order.
    float y = area.max[1] - area.min[1];
    y = y - kAreaBottom;
    y = y - kAreaHeight;
    area.min[0] = kAreaX;
    area.min[1] = y;
    area.max[0] = kAreaX + kAreaWidth;
    area.max[1] = y + kAreaHeight;
    input.area = &area;

    ListPage* page = nullptr;
    if (void* block = sead::allocFromHeap(ListPage::k3dsSize, nullptr, 4, sizeof(ListPage)))   // 0x0010CF28
        page = new (block) ListPage(sead::Heap::address3ds(block), sead::SafeString("Pause Menu"));   // 0x00330688
    const uint32_t slots3ds = 2 * MenuItem::k3dsSize;
    if (void* block = sead::allocFromHeap(slots3ds, nullptr, 4, 2 * sizeof(MenuItem))) {   // 0x0010CEE0
        if (!page)   // FIX (A): the original keeps the slots in a null page
            originalFaults(0x00330518, "no room for the pause menu's page");
        auto* bytes = static_cast<unsigned char*>(block);
        auto* second = new (bytes + sizeof(MenuItem)) sead::ObjArray<MenuItem>::FreeSlot{nullptr};
        page->freeHead = new (bytes) sead::ObjArray<MenuItem>::FreeSlot{second};
        page->slots = block;
        page->maxItems = 2;
    }
    if (!page)   // FIX (A): the original adds a null page, its list node (at 0x10) linked in by 0x0010F1DC
        originalFaults(0x0010F1E4, "no room for the pause menu's page");
    input.addPage(page);         // 0x004A0988
    input.showPage(page, true);  // 0x004A09C4
    for (int32_t i = 0; i < 2; ++i) {
        MenuItem* item = page->addItem(0x003305E0);
        item->index = i;
        item->m08 = -1;
        item->text.copy(sead::SafeString(kItems[i]));
        item->m0C = 0;
    }
}

// 0x004AB4D0
PauseMenuHolder* PauseMenuHolder::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(PauseMenuHolder));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        PauseMenuHolder* h = new (block) PauseMenuHolder(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &h->singletonDisposer;
        if (void* m = sead::allocFromCurrentHeap(PauseMenu::k3dsSize, sizeof(PauseMenu)))   // 0x0010BAB4
            h->menu = new (m) PauseMenu(sead::Heap::address3ds(m));
        sInstance = h;
    }
    return sInstance;
}

// 0x004AB548
void PauseMenuHolder::deleteSingleton_() { sInstance = nullptr; }

void MenuPage::draw() { notPorted(0x00494850); }

// 0x004A0AA8
void MenuInput::draw() {
    if (!m28 || !current)
        return;
    giveTarget(gDefaultView);
    current->draw();
}

// 0x00330390
void PauseMenu::draw() {
    if (!m1F0)
        return;
    const EngineSingleton* const engine = EngineSingleton::sInstance;   // 0x00712468
    if (!engine)   // FIX (A)
        originalFaults(0x003303AC, "no engine singleton: whether it is paused is read through null");
    if (!engine->m22)
        return;
    display::Viewport::apply(&area);   // 0x00580CE4
    input.draw();
}

namespace {

// FIX (A): with no holder or no menu the original reads through null.
void drawMenu(PauseMenuHolder* self, uint32_t reader) {
    if (!self || !self->menu)
        originalFaults(self ? 0x00330398 : reader, "no pause menu to draw");
    self->menu->draw();
}

}  // namespace

// 0x00330388 and 0x004AB5F0, which go on into 0x00330390
void PauseMenuHolder::drawLeft(PauseMenuHolder* self) { drawMenu(self, 0x00330388); }
void PauseMenuHolder::drawRight(PauseMenuHolder* self) { drawMenu(self, 0x004AB5F0); }

}  // namespace albw
