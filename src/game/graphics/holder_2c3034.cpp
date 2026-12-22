// The screen buffer holder (holder_2c3034.h), decompiled by hand.
#include "game/graphics/holder_2c3034.h"

#include <cstring>
#include <new>

#include "crt/arm_memcpy.h"
#include "game/app/app_framework.h"
#include "game/app/engine_singleton.h"
#include "game/common/not_ported.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_leaves.h"
#include "game/engine/vec_math.h"
#include "game/effect/effect_tables.h"
#include "game/graphics/display.h"
#include "game/graphics/gx_allocator.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/state_commands.h"
#include "game/graphics/viewport.h"
#include "game/sead/heap.h"

namespace albw {
namespace display {

namespace {

// Where the original builds its list: 0x584 bytes of its stack, outside the FCRAM.
constexpr uint32_t kStackList3ds = 0x0FFFF000;

}  // namespace

Holder2C3034* Holder2C3034::sInstance;
sead::SingletonDisposer<Holder2C3034>* Holder2C3034::sSingletonDisposer_;
int32_t Holder2C3034::sWords[2] = {-1, -1};
uint32_t Holder2C3034::sWords2[2] = {0, 0};
uint32_t Holder2C3034::sWidth = 0xF0;
uint32_t Holder2C3034::sHeight = 0x190;

// 0x002C3034
Holder2C3034* Holder2C3034::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Holder2C3034));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        Holder2C3034* h = new (block) Holder2C3034(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &h->singletonDisposer;
        sInstance = h;
    }
    return sInstance;
}

// 0x002C30B4
void Holder2C3034::deleteSingleton_() { sInstance = nullptr; }

// 0x002C2FFC
void Holder2C3034::endFrame() {
    for (sead::ListNode* n = list.front(); n != list.end(); n = n->next)
        static_cast<sead::TListNode<FollowingView>*>(n)->data->clear(true);
}

// 0x002C3304. The list is the shader holder's fixed part (0x003CBF44) up to its twelve entries, padded and ended; the
// mode's commands come from 0x003CB2E0, which enters 0x003CB2EC, the same code as 0x003CD000.
Holder2C3034::Holder2C3034(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {
    GxAllocator* const gx = GxAllocator::sInstance;   // 0x0070BB50
    if (!gx)   // FIX (A): docs/fixes.md
        originalFaults(0x002C335C, "no graphics allocator: its slot +0x08 read through null");
    vram = gx->allocate(0x30000, 0x101, 0, sWidth * 2 * sHeight);   // slot +0x08 (0x001B7C24)

    uint32_t list_[0x584 / 4];
    uint32_t* const start = list_;
    uint32_t* out = fixedCommands(start, 0, 3);
    out[0] = 0;
    out[1] = 0x000F0201;
    out[2] = 0;
    out[3] = 0x000F0202;
    uint32_t* const block = out + 4;
    std::memset(block, 0, 0x98);   // 0x00110490
    block[1] = 0x823F0203;
    uint32_t* entry = block + 0x98 / 4;
    for (uint32_t i = 0; i < 12; ++i) {
        entry[0] = i;
        entry[1] = 0x803F0232;
        entry[2] = entry[3] = entry[4] = entry[5] = 0;
        entry += 6;
    }
    out = padList(start, entry, 8);
    out = endCommands(out, true);   // 0x003CC030
    commandWords = uint32_t(out - start);
    const uint32_t bytes = commandWords * 4;
    void* copy = sead::tryAllocFromCurrentHeap(bytes, 0x10, bytes);   // 0x0058FAAC
    if (!copy)   // FIX (A): docs/fixes.md
        originalFaults(crt::memcpyFirstAccess(0, kStackList3ds, bytes), "no room for the holder's command list: copied into null");
    commands = static_cast<uint32_t*>(copy);
    std::memcpy(commands, start, bytes);   // 0x0010E3C4
}

namespace {

// 0x0054D264: the framework's words for a screen (+0x16C, the second pair for the bottom's) written at `at`; the end.
uint32_t putFrameworkWords(uint32_t at, int screen) {
    const auto& fw = *static_cast<const AppFramework*>(EngineSingleton::sInstance->m1C);
    const AppFramework::Pair16C& words = fw.m16C[screen == 2];
    const uint32_t bytes = 4 * words.m00;
    if (bytes)
        std::memcpy(gpu::commandSpace(at, words.m00, crt::memcpyFirstAccess(at, 0, bytes)), words.buffer, bytes);   // 0x0010E3C4
    return at + bytes;
}

}  // namespace

// 0x002C30E8
void Holder2C3034::drawViews(Holder2C3034* self, int screen) {
    if (!self)
        originalFaults(0x002C30F4, "no screen buffer holder: the count of its views read through null");
    if (!self->list.count)
        return;
    gpu::appendRecord();   // 0x00601468
    RenderSingleton* const rs = RenderSingleton::sInstance;
    for (sead::ListNode *n = self->list.front(), *next = n->next; n != self->list.end(); n = next, next = n->next) {
        FollowingView& view = *static_cast<sead::TListNode<FollowingView>*>(n)->data;
        gpu::CommandCursor cursor(gpu::State::instance().cursor);
        view.clear(false);   // slot +0x10
        if (!rs)
            originalFaults(0x001329BC, "no render singleton: its first camera set read through null");
        cursor.at = rs->stereoSets[0]->putFog(cursor.at);   // 0x0026EB74
        if (self->commands)
            cursor.call(sead::Heap::address3dsOf(self->commands), 4 * self->commandWords);
        view.draw(cursor);   // slot +0x14
        cursor.at = putFrameworkWords(cursor.at, screen);
        cursor.finish();
    }
    gpu::endList();   // 0x005FFDC0
    rs->poolC.array.ptrNum = 0;
}

void FollowingView::clear(bool) { notPorted(0x002FF4C0); }
void FollowingView::draw(gpu::CommandCursor&) { notPorted(0x002FF5D0); }

// 0x003C1C74
void EyeView::layUnder() const {
    if (!under)
        return;
    static const float kBlack[4] = {0.0f, 0.0f, 0.0f, 1.0f};   // sead's Color4f::cBlack (0x0079DFAC)
    ScreenTarget& target = *static_cast<sead::GameFrameworkCtr*>(EngineSingleton::sInstance->m1C)->m11C;
    target.clear(2, kBlack, 1.0f, 0);   // slot +0x14
    if (flags & 0x10000000) {
        gpu::appendLineCopy({picture, int32_t(pictureBytes), 0, target.setup.m00, int32_t(pictureBytes), 0, pictureBytes});   // 0x005FF064
    } else {
        gpu::driver().flushDataCache(nullptr, picture, pictureBytes);   // 0x003E35DC
        gpu::appendCopy(picture, target.setup.m00, pictureBytes);   // 0x005FF314
    }
}

// 0x002FFDE8
void FollowingView::step() {
    if (flags & 0x40000000)
        return;
    if (instance) {
        const float* const at = instance->matrix104;
        float s, k, turned[9];
        // 0x004D8A88: the turn about y, from the table at 0x006C3AB8, which holds the effects' first 256 rows
        static_assert(sizeof(effect::SineRow) == 16, "a row is four floats");
        angle_table_pair(*reinterpret_cast<const SinCosTable*>(effect::sineRows()), &s, &k, turn);   // 0x00115154
        const float about[9] = {k, 0.0f, s, 0.0f, 1.0f, 0.0f, -s, 0.0f, k};
        multiply_mtx34_mtx33(reinterpret_cast<uint8_t*>(turned), reinterpret_cast<const uint8_t*>(at),
                             reinterpret_cast<const uint8_t*>(about));   // 0x004916EC
        mtx34_transform_point_copy(camera.target, at, offset);           // 0x00115CA8
        const float back[3] = {turned[2], turned[5], turned[8]};
        vec3_sub(camera.eye, camera.target, back);                       // 0x00115C70
        camera.up[0] = at[1];
        camera.up[1] = at[5];
        camera.up[2] = at[9];
        vec3_normalize(camera.up);                                       // 0x00115DC8
        camera.updateMatrix(camera.view);                                // slot +0x10
        mtx34_inverse(inverse, camera.view);                             // 0x0011558C
    }
    if (!(flags & 8))
        return;
    flags &= ~8u;
    if (!rectangle)
        originalFaults(0x002FFF00, "a view with no rectangle: its size read through null");
    const float top = 1.0f / m164;
    const float aspect = (rectangle->high[0] - rectangle->low[0]) / (rectangle->high[1] - rectangle->low[1]);
    const float right = aspect * top, left = -(aspect * top), bottom = -top;
    const float overHeight = 1.0f / (top - bottom), overWidth = 1.0f / (right - left);
    std::memset(projection, 0, sizeof projection);
    projection[0] = overWidth * 2.0f;
    projection[3] = -((right + left) * overWidth);
    projection[5] = overHeight * 2.0f;
    projection[7] = -((top + bottom) * overHeight);
    projection[10] = 0.025f;   // 0x002FFFB8
    projection[11] = -0.25f;
    projection[15] = 1.0f;
}

// 0x002C329C
void Holder2C3034::step(Holder2C3034* self) {
    if (!self)
        originalFaults(0x002C32A4, "no holder of the views: its list read through null");
    for (sead::ListNode* n = self->list.front(); n != self->list.end(); n = n->next)
        static_cast<sead::TListNode<FollowingView>*>(n)->data->step();
}

}  // namespace display
}  // namespace albw
