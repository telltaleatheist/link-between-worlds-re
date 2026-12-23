#include "game/common/object_0070b800.h"

#include <cmath>
#include <cstring>
#include <new>

#include "crt/arm_mathf.h"
#include "crt/arm_memcpy.h"
#include "crt/arm_mul_fz.h"
#include "crt/game_sine.h"
#include "game/app/engine_singleton.h"
#include "game/common/fader_set.h"
#include "game/common/layout_holder.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070b850.h"
#include "game/common/object_0070b898.h"
#include "game/engine/mtx_math.h"
#include "game/engine/viewport_math.h"
#include "game/graphics/display.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/state_commands.h"
#include "game/graphics/viewport.h"
#include "game/sead/task_scene.h"
#include "game/engine/camera_math.h"
#include "game/graphics/light_buffers.h"
#include "game/graphics/primitive_renderer.h"
#include "game/sdk/gx.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"
#include "game/sead/safe_string.h"
#include "platform/gfx/record/draw_record.h"

namespace albw {

namespace {

float bitsFloat(uint32_t b) {
    float f;
    std::memcpy(&f, &b, 4);
    return f;
}

// The capture's states' names (texts after 0x00231EE4's code).
const char* const kStateNames[3] = {"cState_Sleep", "cState_Capture", "cState_Ready"};

// The table at 0x0069C488: each state's enter and per-frame handlers. A virtual one is stored as its vtable slot's
// offset with the adjustment's low bit set ({4, 1} is slot +0x04); C++'s pointer to a virtual member is the same.
struct Row {
    StateMgr<ScreenCapture>::Func enter, execute;
};
const Row kRows[3] = {
    {&ScreenCapture::enterSleep, &ScreenCapture::executeSleep},   // {4, 1}, {8, 1}
    {nullptr, &ScreenCapture::executeCapture},                     // {0, 0}, {0x002319D0, 0}
    {&ScreenCapture::enterReady, &ScreenCapture::executeReady},   // {0xC, 1}, {0x10, 1}
};

// Where 0x00231EE4's inlined copy of each name reads the name's text pointer.
constexpr uint32_t kNameFaults[3] = {0x00232098, 0x00232154, 0x00232224};

constexpr uint32_t kRecordBytes = 28;

}  // namespace

uint32_t* gUiCommands = nullptr;
uint32_t gIdentity44Guard = 0;
float gIdentity44[16];

const float* identityMatrix44() {
    if (!(gIdentity44Guard & 1) && gIdentity44Guard == 0) {   // 0x00100174: the guard taken
        gIdentity44Guard = 1;
        static const float kIdentity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        for (int i = 0; i < 16; ++i)
            gIdentity44[i] = kIdentity[i];
    }
    return gIdentity44;
}

// 0x00405F20: the 3x4 identity's guard is taken twice; the second finds it set.
Object70B800Matrices::Object70B800Matrices() {
    std::memcpy(m04, identityMatrix44(), sizeof m04);   // 0x001150B8
    mtx34_copy(m44, display::identityMatrix());        // 0x001119F4
    mtx34_copy(m74, display::identityMatrix());
}

// 0x00232540
UiNode232540::UiNode232540() { m18 |= 4; }

// 0x004B9A10
UiNode4B9A10::UiNode4B9A10(uint8_t m70_, uint32_t address3ds)
    : disposer(this, address3ds + 0x38), m70(m70_) {
    m48.offset = 4;
    m58.offset = 0x18;
    m10 = this;
    m18 |= 0x180;
}

// 0x004B9AA0. FIX (A): with either singleton gone the original reads through null.
UiNode4B9A10::Disposer::~Disposer() {
    if (!Object70B850::sInstance)
        originalFaults(0x00166628, "a node destroyed with no open menus at 0x0070B850: read through null");
    Object70B850::sInstance->remove(node);
    if (!Object70B800::sInstance)
        originalFaults(0x0012ED3C, "a node destroyed with no interface at 0x0070B800: read through null");
    Object70B800::sInstance->removeNode(node);
}

// 0x0026E134: the capture from the current heap (0x0010BAB4), not made when there is no room.
CaptureNode::CaptureNode(uint32_t address3ds) : UiNode4B9A10(0, address3ds) {
    void* const block = sead::allocFromCurrentHeap(ScreenCapture::k3dsSize, sizeof(ScreenCapture));
    capture = block ? new (block) ScreenCapture() : nullptr;
    m0F = 0;
    m18 |= 4;
}

// 0x00231EE4
ScreenCapture::ScreenCapture() {
    state.owner = this;
    // the command list: 0x80 bytes and four records, each from the current heap at 0x10 (0x0058FAAC)
    const uint32_t recordBytes = 4 * kRecordBytes;   // 0x006005B0
    void* const buffer = sead::tryAllocFromCurrentHeap(0x80, 0x10, 0x80);
    void* const records = sead::tryAllocFromCurrentHeap(recordBytes, 0x10, recordBytes);
    commands.init(0x80, buffer, 4, records);   // 0x005FF938
    commands.clear();                         // 0x005FF7F0
    state.allocTables(3, nullptr, nullptr, 0x00231FAC, 0x00231FE8);   // 0x0010BA78, filled from +0x18 and +0x10
    state.allocNames(3);   // 0x0010CEE0 with the array's cookie, 0x0010BDF0 for each
    for (int32_t i = 0; i < 3; ++i) {
        state.setStateName(i, sead::SafeString(kStateNames[i]), kNameFaults[i]);
        state.enter[i] = kRows[i].enter;
        state.execute[i] = kRows[i].execute;
        state.exit[i] = nullptr;
    }
    state.changeState(0);   // 0x0065EDC8
}

namespace {

sead::TaskRender& renderTask(uint32_t reader) {
    if (!sead::TaskRender::sInstance)   // FIX (A)
        originalFaults(reader, "a screen captured with no render task");
    return *sead::TaskRender::sInstance;
}

// A picture from the current heap, its pixels at 0x80; null, or with no pixels, when there is no room. FIX (A): with room
// for the pixels alone, the original writes the picture through null at `writer`.
CaptureImage* makeImage(uint32_t width, uint32_t height, uint32_t writer) {
    void* const block = sead::allocFromCurrentHeap(CaptureImage::k3dsSize, sizeof(CaptureImage));   // 0x0010BAB4
    CaptureImage* const image = block ? new (block) CaptureImage() : nullptr;
    const uint32_t bytes = width * height * 2;
    if (void* const data = sead::allocFromHeap(bytes, nullptr, 0x80, bytes)) {   // 0x0010CEE0
        if (!image)
            originalFaults(writer, "a captured picture with no room for its size");
        image->width = width;
        image->height = height;
        image->data = data;
    }
    return image;
}

}  // namespace

// 0x00231A04. FIX (A): emptying the heap forgets the pictures that were in it; asked for no new ones, the original would
// read them from the memory just given back (none of the callers found asks that).
sead::Heap* ScreenCapture::make(uint8_t given, uint8_t mode_, bool images_) {
    mode = mode_;
    sead::TaskRender& task = renderTask(m82 ? 0x00231A30 : 0x00231A68);
    if (m82) {
        if (!task.captureFader)   // FIX (A)
            originalFaults(0x00231A34, "no heap for screen captures");
        task.captureFader->freeAll();   // slot +0x28
        for (auto& screen : images)     // FIX (A)
            screen[0] = screen[1] = nullptr;
    }
    m82 = 1;
    heap = sead::ExpHeap::create(0, "CaptureReal", task.captureFader, 1, false);   // 0x0010B954
    sead::ScopedCurrentHeapSetter current(heap);                                   // 0x0010983C, when there is one
    const uint32_t width = mode_ == 2 ? 0x80 : 0x100, height = mode_ == 2 ? 0x100 : 0x200;
    if (images_)
        for (auto& screen : images) {
            screen[0] = makeImage(width, height, 0x00231B20);
            if (mode_)
                screen[1] = makeImage(width, height, 0x00231B98);
        }
    request(given, mode_);
    return heap;
}

// 0x00231CE4. With two pictures a screen (mode 1) the second is put first. FIX (A): in the other modes the original stores
// what a register held as the queue's second picture; ours stores none.
void ScreenCapture::request(uint8_t given, uint8_t mode_) {
    mode = mode_;
    taken = 0;
    const auto of = [](const CaptureImage* image, uint32_t reader) -> const CaptureImage& {
        if (!image)   // FIX (A)
            originalFaults(reader, "a screen asked for with no picture to put it in");
        return *image;
    };
    const CaptureImage& size = of(images[0][0], 0x00231D08);
    for (uint32_t i = 0; i < 2; ++i) {
        sead::TaskRender::CaptureRequest r;
        if (mode_ == 1) {
            r.images[0] = of(images[i][1], i ? 0x00231E40 : 0x00231E30).data;
            r.images[1] = of(images[i][0], i ? 0x00231E44 : 0x00231E2C).data;
        } else {
            r.images[0] = of(images[i][0], 0x00231DC0).data;
        }
        r.width = uint16_t(size.width);
        r.height = uint16_t(size.height);
        r.given = given;
        r.screen = uint8_t(i);
        r.two = mode_ != 0;
        r.taken = &taken;
        renderTask(0x00231D5C).pushCapture(r);
    }
    state.changeState(1);   // 0x0065EDC8
}

// 0x00532CC0. A picture is as the GPU left it, on its side: a quarter turn puts it upright. FIX (A): what the original reads
// through null is stopped at.
void ScreenCapture::drawOver(bool forLeft, float alpha) {
    static const float kQuarterTurn[12] = {0, -1, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0};   // 0x0074F578
    if (state.current != 2)
        return;
    const CaptureImage* const size = images[0][0];
    if (!size)
        originalFaults(0x00532D00, "a captured picture that was never made: its width read through null");
    const CaptureImage* const image = images[forLeft ? 0 : 1][mode != 0];
    if (!image)
        originalFaults(mode ? 0x00532D60 : 0x00532DC8, "no captured picture for this eye: its pixels read through null");
    // The original also fills in a texture unit, smoothed for a picture of half the size, and gives it to nothing.
    sead::PrimitiveTextureDirect picture;
    picture.w = uint16_t(size->width);
    picture.h = uint16_t(size->height);
    picture.physical = nn::gx::virtualToPhysical(image->data ? sead::Heap::address3ds(image->data) : 0);   // 0x001139F8
    picture.m10 = 3;
    sead::PrimitiveRenderer* const r = sead::PrimitiveRenderer::sInstance;   // 0x00715190
    sead::PrimitiveRenderer::begin(r);
    r->setModel(kQuarterTurn);
    const display::RenderViewport* const over = renderTask(0x00532E4C).m1B8;
    if (!over)
        originalFaults(0x00532E50, "no viewport being drawn: its rectangle read through null");
    const float w = over->max[0] - over->min[0], h = over->max[1] - over->min[1];
    sead::PrimitiveRenderer::PictureRect part = {{0.0f, 1.0f}, {1.0f, 1.0f}};
    if (mode != 2) {   // the viewport's part of a picture whose sides are powers of 2
        const float across = w / float(picture.h);
        part.from[1] = 1.0f - across;
        part.size[0] = h / float(picture.w);
        part.size[1] = across;
    }
    const float color[4] = {1.0f, 1.0f, 1.0f, alpha};
    sead::PrimitiveRenderer::Quad quad;
    quad.size[0] = h;
    quad.size[1] = w;
    quad.setColor(color, color);
    r->drawTexturedQuad(picture, quad, part);
    sead::PrimitiveRenderer::end(r);
}

void ScreenCapture::enterSleep() {}
void ScreenCapture::executeSleep() {}
void ScreenCapture::enterReady() {}
void ScreenCapture::executeReady() {}
// 0x002319D0
void ScreenCapture::executeCapture() {
    if (!taken)
        state.count = 0;
    else if (int32_t(state.count) >= 1)
        state.changeState(2);   // 0x0065EDC8
}

Object70B800* Object70B800::sInstance = nullptr;
sead::SingletonDisposer<Object70B800>* Object70B800::sSingletonDisposer_ = nullptr;

// 0x0012DF9C. FIX (A): with no room, the original makes the disposer at 0x10, through null.
Object70B800* Object70B800::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* const block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Object70B800));   // 0x0010CEE0
        if (!block)
            originalFaults(0x0010DA88, "no room for the singleton at 0x0070B800: its disposer made through null");
        Object70B800* const s = new (block) Object70B800(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &s->singletonDisposer;
        sInstance = s;
    }
    return sInstance;
}

void Object70B800::deleteSingleton_() { notPorted(0x0012E744); }

// 0x0012EEE8. The arrays at +0x143C (two of 0x30 bytes), +0x149C (two of 0x40) and +0x169C (three of 0x80) are made by
// constructors that do nothing (0x0068B188, 0x0068B18C, 0x0068C550); setUp fills them.
Object70B800::Object70B800(sead::Heap* heap, uint32_t address3ds)
    : singletonDisposer(heap, address3ds + 0x10),
      disposer(nullptr, sead::IDisposer::HeapNullOption::CurrentHeap, address3ds) {
    void* const block = sead::allocFromCurrentHeap(CaptureNode::k3dsSize, sizeof(CaptureNode));   // 0x0010BAB4
    capture = block ? new (block) CaptureNode(sead::Heap::address3ds(block)) : nullptr;
}

float gUiFovy = bitsFloat(0x3F490FDB);

// 0x00400A64
void FontDrawer::initialize(const font::RectDrawer& src) {
    setRectDrawer(src);   // 0x0041E7C4
    for (uint32_t& w : m61C)
        w = 0;
    m628 = 1;
    m629 = 1;
    m62A = 7;
    m62B = 7;
    // 0x006A858C: twelve registers given 0 (0x0F mask): 0x082, 0x085, 0x08E, 0x083, 0x092, 0x095, 0x096, 0x093, 0x09A,
    // 0x09D, 0x09E and 0x09B (0x00110D44)
    static const uint16_t kRegisters[12] = {0x82, 0x85, 0x8E, 0x83, 0x92, 0x95, 0x96, 0x93, 0x9A, 0x9D, 0x9E, 0x9B};
    for (uint32_t i = 0; i < 12; ++i) {
        m634[2 * i] = 0;
        m634[2 * i + 1] = 0x000F0000u | kRegisters[i];
    }
    initialized = true;
}

// 0x0041E7C4: the buffers' 13 bytes copied (0x00110D44).
void FontDrawer::setRectDrawer(const font::RectDrawer& src) {
    if (!rect.built) {
        rect.block = src.block;
        rect.commands = src.commands;
        rect.tail = src.tail;
        rect.vertexAddress = src.vertexAddress;
        rect.built = src.built;
        rect.m29 = 1;
        rectTaken = true;
    }
    for (float& f : m78)
        f = 0.0f;
    m78Written = true;
}

namespace {

// A list of layouts that moved, each given its matrices (its slot +0x30) unless something else moves it or its parent is
// waiting too; then the list emptied.
void placeLayouts(sead::PtrArrayImpl& list, const Object70B800Matrices& info) {
    const int32_t n = list.ptrNum;
    for (int32_t i = 0; i < n; ++i) {
        LayoutHolder* const h = static_cast<LayoutHolder*>(list.ptrs[i]);
        if (h->m10)
            continue;
        if ((h->flags & 4) && !(h->parent && (h->parent->flags & 4)))
            h->layout->calculateMtx(info, h->flags & 2);
        h->flags &= ~6;
    }
    list.ptrNum = 0;
}

}  // namespace

// 0x0051E4EC
bool Object70B800::homeSignOn() const {
    const UiNode* const n = m1844;
    return n && (n->state != 0 || n->next != 0);
}

// 0x0012E448
void Object70B800::showHomeSign() {
    UiNode* const n = m1844;
    if (n && n->state == UiNode::kHidden && n->next == UiNode::kHidden)
        n->next = UiNode::kIn;
}

// 0x0026E024
void Object70B800::endFrame() {
    if (!capture)   // FIX (A)
        originalFaults(0x0026E03C, "no capture node: its capture read through null");
    capture->endFrame();
}

// 0x0026E034
void CaptureNode::endFrame() {
    if (!capture)   // FIX (A)
        originalFaults(0x0026E040, "no screen capture: its state read through null");
    if (capture->state.current != 2 || m8C != 0)
        return;
    sead::TaskRender::sInstance->leaveOut(true, false);
    m18 &= ~4u;
    ++m8C;
}

// 0x0012E878
void Object70B800::stepNodes() {
    const bool paused = EngineSingleton::sInstance->m22 != 0;
    if (!capture)   // FIX (A)
        originalFaults(0x0051E300, "no capture to step");
    if (capture->visible())
        capture->step();   // slot +0x0C
    const auto now = [&](const UiNode4B9A10& n) { return !(n.m68 & 0x18) && (!paused || (n.m18 & 0x40)); };
    UiNode4B9A10** const nodes = reinterpret_cast<UiNode4B9A10**>(mE10.array.ptrs);
    const int32_t n = mE10.array.ptrNum;
    for (int32_t i = 0; i < n; ++i)
        if (now(*nodes[i]) && nodes[i]->visible())
            nodes[i]->step();   // slot +0x0C
    for (int32_t i = 0; i < n; ++i)
        if (now(*nodes[i]))
            nodes[i]->update();   // slot +0x08
    placeLayouts(mF1C[0].array, matrices);
}

// 0x0012ED94
void Object70B800::stepLateNodes() {
    UiNode4B9A10** const nodes = reinterpret_cast<UiNode4B9A10**>(mE10.array.ptrs);
    const int32_t n = mE10.array.ptrNum;
    for (int32_t i = 0; i < n; ++i)
        if ((nodes[i]->m68 & 0x18) && nodes[i]->visible())
            nodes[i]->step();   // slot +0x0C
    for (int32_t i = 0; i < n; ++i)
        if (nodes[i]->m68 & 0x18)
            nodes[i]->update();   // slot +0x08
    placeLayouts(mF1C[1].array, matrices);
}

// 0x0026E08C. FIX (A): with no room for the capture, the original steps its state through null.
void CaptureNode::step() {
    UiNode::step();
    if (!capture)
        originalFaults(0x0026E0A0, "no screen capture to step");
    capture->state.executeState(0x0026E0D4);
}
// 0x0026DF10. FIX (A): with no capture, or no room for its heap, the original goes through null.
void CaptureNode::startIn() {
    if (!capture)
        originalFaults(m8E ? 0x0026DF38 : 0x0026DF30, "no screen capture to start");
    if (!m8E)
        capture->m82 = 0;
    capture->make(0, 0, true);   // its slot +0x00
    if (!capture->heap)
        originalFaults(0x0026DF50, "a screen capture with no heap to shrink");
    capture->heap->adjust();   // slot +0x14
    frames = 1;
    perFrame = 1.0f;
    frame = 0;
    left = 1.0f;
    m8C = 0;
    m18 |= 4;
}
bool CaptureNode::inEnded() { return !(m18 & 4); }   // 0x0026DE98
// 0x0026DFF4: gone in 15 frames, what is under it drawn again.
void CaptureNode::startOut() {
    frames = 15;
    perFrame = bitsFloat(0x3D888889);   // 1/15
    frame = 0;
    renderTask(0x0014B1D8).leaveOut(false, true);
}
// 0x0026DF90
bool CaptureNode::outEnded() {
    if (frame >= frames)
        return true;
    ++frame;
    left = 1.0f - (frames <= frame ? 1.0f : float(frame) * perFrame);
    return false;
}
// 0x0026E108
void CaptureNode::hide() {
    m8E = 1;
    UiNode1B6E04::hide();
    if (!capture)   // FIX (A)
        originalFaults(0x0065EDD4, "no screen capture to put to sleep");
    capture->state.changeState(0);   // 0x0065EDC8
}

// 0x0012E60C. FIX (A): with no node for the capture the original reads its state through null.
void Object70B800::dropCapture(bool step) {
    if (!capture)
        originalFaults(0x0012E620, "no node for the screen capture: its state is read through null");
    if (capture->state != UiNode::kShown || capture->next != UiNode::kShown)
        return;
    capture->dismiss();   // 0x0012C790
    capture->finish();
    for (int i = 0; step && i < 4; ++i)
        if (capture->visible())
            capture->step();   // slot +0x0C
}

// 0x0012E708
void Object70B800::takeCapture(bool clear) {
    if (!capture)
        originalFaults(0x0012E714, "no node for the screen capture: its state is read through null");
    if (capture->state != UiNode::kHidden || capture->next != UiNode::kHidden)
        return;
    if (!clear)
        capture->m8E = 0;
    capture->next = UiNode::kIn;
}

// 0x0012E794
void Object70B800::leaveCapture() {
    if (!capture)
        originalFaults(0x0012E7A0, "no node for the screen capture: its state is read through null");
    if (capture->state == UiNode::kShown && capture->next == UiNode::kShown)
        capture->leave();   // 0x0012C718
}

// 0x0012ED38
void Object70B800::removeNode(const UiNode* node) {
    const int32_t at = mE10.array.indexOf(node);
    if (at >= 0)
        mE10.array.erase(at, 1);   // 0x0048C320
}

// 0x0012ED04. FIX (A): a node that was never made (null) is put in the list; the sort reads it through null.
void Object70B800::addNode(UiNode* node) {
    sead::PtrArrayImpl& a = mE10.array;
    if (a.ptrNum < a.ptrNumMax)
        a.ptrs[a.ptrNum++] = node;
    a.shakerSort([](const void* x, const void* y) -> int32_t {   // 0x0060B5C4
        if (!x || !y)
            originalFaults(0x0060B5C4, "a node of the list sorted through null");
        return int32_t(static_cast<const UiNode*>(y)->m0F) - int32_t(static_cast<const UiNode*>(x)->m0F);
    });
}

// 0x0012D18C
void Object70B800::setUp() {
    mE10.array.ptrNum = 0;
    // the GPU memory objects (0x002FEA9C, from the current heap), each built even when there was no room (0x002FE7B4)
    static const uint32_t kGpuSizes[2] = {0x4000, 0x18000};
    for (uint32_t i = 0; i < 2; ++i) {
        void* const block = sead::allocFromCurrentHeap(display::GpuMemoryObject::k3dsSize, sizeof(display::GpuMemoryObject));
        gpuMemory[i] = block ? new (block) display::GpuMemoryObject(sead::Heap::address3ds(block)) : nullptr;
        display::GpuMemoryObject::build(gpuMemory[i], kGpuSizes[i], 4);
    }
    if (!Object70B898::sInstance)   // FIX (A)
        originalFaults(0x0012D200, "no layout singleton: its drawer read through null");
    const font::RectDrawer& rectDrawer = Object70B898::sInstance->rectDrawer;
    drawers20.initialize(rectDrawer);    // 0x00400A64
    drawers77C.initialize(rectDrawer);
    matrices.mAC = &rectDrawer;
    matrices.mC0 = &drawers20;
    matrices.mC0Written = true;
    matrices.mC4 &= ~2u;   // its first byte (strb)
    mtx34_copy(matrices.m44, display::identityMatrix());   // behind its guard (0x007270F4), copied inline

    // The three command lists: the top screen's viewport twice (the first with +0x56 4) and the bottom's, each with
    // the state block's commands, padded to 16 bytes and copied to the current heap.
    display::StateBlock state;   // 0x003CBB00
    state.m10 = 0;
    state.m5C = 0;
    state.m30 = 0;
    state.m00 = 1;
    state.m38 = 0;
    state.m64 = 0.0f;
    if (!sead::TaskRender::sInstance)   // FIX (A)
        originalFaults(0x0012D340, "no render task: its viewports read through null");
    for (uint32_t i = 0; i < 3; ++i) {
        if (i == 0) {
            state.m54 = 1;
            state.m56 = 4;
            state.m55 = 1;
        } else {
            state.m54 = 0;
            state.m55 = 1;
        }
        display::RenderViewport* const vp =
            i == 2 ? sead::TaskRender::sInstance->m1B4 : sead::TaskRender::sInstance->m1B0;
        if (!vp)   // FIX (A)
            originalFaults(0x0012D350, "a render task's viewport read through null");
        albw_gfx::record::tell_list_begins();
        uint32_t buffer[0x100];
        viewport_commands(reinterpret_cast<const uint8_t*>(vp->rect), buffer);   // 0x00563A5C
        uint32_t* end = display::scissorCommands(vp->scissor, buffer + 10);       // 0x00563170
        end = display::stateBlockCommands(state, end, true);                    // 0x00561C34
        const uint32_t bytes = uint32_t(end - buffer) * 4;
        if (bytes & 0xF)
            for (int32_t pad = 4 - int32_t(bytes >> 2 & 3); pad > 0; --pad)
                *end++ = 0;
        const uint32_t words = uint32_t(end - buffer);
        void* const block = sead::tryAllocFromCurrentHeap(words * 4, 0x10, words * 4);   // 0x0058FAAC
        if (!block)   // FIX (A)
            originalFaults(crt::memcpyFirstAccess(0, 0, words * 4), "a command list copied to no room");
        std::memcpy(block, buffer, words * 4);   // 0x0010E3C4
        m182C[i].words = words;
        m182C[i].commands = static_cast<uint32_t*>(block);
        albw_gfx::record::tell_list_ends(block);
    }
    static const float kIdentity44[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};   // 0x007A9860
    for (auto& pair : m169C)
        for (float* m : pair)
            std::memcpy(m, kIdentity44, sizeof kIdentity44);   // 0x00115224
    setUpCameras();   // 0x0012D58C

    // the screen's projection: 320 by 240 at the first camera's distance, seen from a near plane of 0.1, as far as twice
    // that distance
    const float near = bitsFloat(0x3DCCCCCD);   // 0.1
    const float k = near / distance181C;
    const float far = albw_f32_mul_fz(distance181C, 2.0f);
    const float x = albw_f32_mul_fz(160.0f, k), y = albw_f32_mul_fz(120.0f, k);
    mtx44_frustum_oriented(proj151C, 1, -x, x, -y, y, near, far);   // 0x003E18CC
    mtx44_mul_mtx34(m169C[2][0], proj151C, view143C);                // 0x00492604

    void* const homeBlock = sead::allocFromCurrentHeap(HomeButtonNode::k3dsSize, sizeof(HomeButtonNode));
    m1844 = homeBlock ? new (homeBlock) HomeButtonNode(sead::Heap::address3ds(homeBlock)) : nullptr;
    registerNode(m1844, 0x10);   // 0x004B9958
    if (!m1848) {
        Object70B898::sInstance->loadArchive(0, nullptr);   // 0x00503CA4: Lyt_Boot
        void* const iconBlock = sead::allocFromCurrentHeap(LoadIconNode::k3dsSize, sizeof(LoadIconNode));
        m1848 = iconBlock ? new (iconBlock) LoadIconNode(sead::Heap::address3ds(iconBlock)) : nullptr;
        registerNode(m1848, 8);
    }
    if (m1848)
        m1848->next = UiNode::kIn;
    setUpDone = true;
}

// 0x0012D58C: two views looking at the origin from (0, 0, distance) with up the y axis, written inline as
// mtx34_look_at (0x003E1B2C) is (rows x, y and z, the last column the position taken onto them, negated), every
// product rounded and summed in the code's order; the origin and the up axis are sead's Vector3f::zero (0x007A9260) and
// Vector3f::ey (0x007A923C).
void Object70B800::setUpCameras() {
    static const float kZero[3] = {0.0f, 0.0f, 0.0f};
    static const float kUp[3] = {0.0f, 1.0f, 0.0f};
    const auto mul = albw_f32_mul_fz;
    const float d = bitsFloat(0x44BC26AA);
    distance181C = d;

    // the first: its view, then a frustum of 0.13287 by 0.07972 (200 and 120 times 0.00066436) from 1 to 10000
    const float dx = 0.0f - kZero[0], dy = 0.0f - kZero[1];
    float dz = d - kZero[2];
    const float dxx = mul(dx, dx);
    float len = dxx;
    len = len + mul(dy, dy);
    len = len + mul(dz, dz);
    float inv = 1.0f / std::sqrt(len);
    const float fz = mul(dz, inv), fx = mul(dx, inv), fy = mul(dy, inv);
    float rx = mul(kUp[1], fz), ry = mul(kUp[2], fx), rz = mul(kUp[0], fy);
    float posF = mul(0.0f, fx);
    rx = rx - mul(kUp[2], fy);
    ry = ry - mul(kUp[0], fz);
    rz = rz - mul(kUp[1], fx);
    posF = posF + mul(0.0f, fy);
    float rlen = mul(rx, rx);
    posF = posF + mul(d, fz);
    rlen = rlen + mul(ry, ry);
    rlen = rlen + mul(rz, rz);
    inv = 1.0f / std::sqrt(rlen);
    rz = mul(rz, inv);
    rx = mul(rx, inv);
    ry = mul(ry, inv);
    float ux = mul(fy, rz);
    float posR = mul(0.0f, rx);
    float uy = mul(fz, rx);
    float uz = mul(fx, ry);
    float* const v = view143C;
    v[0] = rx;
    v[1] = ry;
    v[2] = rz;
    ux = ux - mul(fz, ry);
    posR = posR + mul(0.0f, ry);
    uy = uy - mul(fx, rz);
    uz = uz - mul(fy, rx);
    v[4] = ux;
    float posU = mul(0.0f, ux);
    posR = posR + mul(d, rz);
    v[8] = fx;
    v[9] = fy;
    v[10] = fz;
    v[5] = uy;
    v[6] = uz;
    posU = posU + mul(0.0f, uy);
    v[3] = -posR;
    posU = posU + mul(d, uz);
    v[7] = -posU;
    v[11] = -posF;
    const float k = bitsFloat(0x3A2E2870);
    mtx44_frustum_oriented(proj149C, 0, -mul(200.0f, k), bitsFloat(0x3E080F98), -mul(120.0f, k), bitsFloat(0x3DA345E9), 1.0f,
                           10000.0f);   // 0x003E18CC

    // the second: as far as 120 over the tangent of half the angle of view, the projection that angle's
    const float half = mul(gUiFovy, 0.5f);
    const float d2 = 120.0f / albw_crt::tanf(half);   // 0x00591804
    distance1820 = d2;
    float len2 = dxx + mul(dy, dy);
    const float dz2 = d2 - kZero[2];
    len2 = len2 + mul(dz2, dz2);
    const float inv2 = 1.0f / std::sqrt(len2);
    const float gz = mul(dz2, inv2), gx = mul(dx, inv2), gy = mul(dy, inv2);
    float sx = mul(kUp[1], gz), sy = mul(kUp[2], gx), sz = mul(kUp[0], gy);
    float posG = mul(0.0f, gx);
    sx = sx - mul(kUp[2], gy);
    sy = sy - mul(kUp[0], gz);
    sz = sz - mul(kUp[1], gx);
    posG = posG + mul(0.0f, gy);
    float slen = mul(sx, sx);
    posG = posG + mul(d2, gz);
    slen = slen + mul(sy, sy);
    slen = slen + mul(sz, sz);
    const float sinv = 1.0f / std::sqrt(slen);
    sz = mul(sz, sinv);
    sy = mul(sy, sinv);
    sx = mul(sx, sinv);
    float* const w = view146C;
    w[2] = sz;
    float tx = mul(gy, sz), tz = mul(gx, sy), ty = mul(gz, sx);
    float posS = mul(0.0f, sx);
    w[0] = sx;
    w[1] = sy;
    tx = tx - mul(gz, sy);
    tz = tz - mul(gy, sx);
    ty = ty - mul(gx, sz);
    posS = posS + mul(0.0f, sy);
    w[4] = tx;
    float posT = mul(0.0f, tx);
    w[10] = gz;
    posS = posS + mul(d2, sz);
    w[5] = ty;
    w[6] = tz;
    posT = posT + mul(0.0f, ty);
    w[3] = -posS;
    posT = posT + mul(d2, tz);
    w[7] = -posT;
    w[11] = -posG;
    w[8] = gx;
    w[9] = gy;
    float sn, cs;
    albw_crt::game_sin_cos(mul(mul(gUiFovy, 0.5f), bitsFloat(0x4222F983)), &sn, &cs);   // 0x003E183C, the angle in table units
    const float cot = cs / sn;
    float* const p = proj14DC;
    for (int i : {1, 2, 3, 4, 6, 7, 8, 9, 12, 13, 15})
        p[i] = 0.0f;
    p[14] = -1.0f;
    p[0] = cot / bitsFloat(0x3FD55555);   // the aspect 5/3
    p[5] = cot;
    p[10] = bitsFloat(0x3F800347);   // 1.0001
    p[11] = bitsFloat(0x3F800347);
    quad8_orient(p, 0);   // 0x003E1A70
}

namespace {
constexpr const char* kNoUi = "no game UI: its loading icon is read through null";
}

// FIX (A), these four: with no game UI the original reads its icon through null.
bool Object70B800::loadIconShown(const Object70B800* ui) {
    if (!ui)
        originalFaults(0x0051E584, kNoUi);
    return ui->m1848 && ui->m1848->state == UiNode::kShown && ui->m1848->next == UiNode::kShown;
}

bool Object70B800::loadIconHidden(const Object70B800* ui) {
    if (!ui)
        originalFaults(0x0051E550, kNoUi);
    return !ui->m1848 || (ui->m1848->state == UiNode::kHidden && ui->m1848->next == UiNode::kHidden);
}

bool Object70B800::captureHidden(const Object70B800* ui) {
    if (!ui)
        originalFaults(0x0051E528, kNoUi);
    if (!ui->capture)
        originalFaults(0x0051E52C, "no node for the screen capture: its state read through null");
    return ui->capture->state == UiNode::kHidden && ui->capture->next == UiNode::kHidden;
}

void Object70B800::dismissLoadIcon(const Object70B800* ui) {
    if (!ui)
        originalFaults(0x0012E864, kNoUi);
    if (ui->m1848)
        ui->m1848->dismiss();
}

void Object70B800::dropLoadIcon(Object70B800* ui) {
    if (!ui)
        originalFaults(0x0012E7C4, kNoUi);
    if (!ui->m1848)
        return;
    ui->m1848 = nullptr;
    Object70B898::dropArchive(Object70B898::sInstance, 0);
}

// 0x0012D8DC. FIX (A): the original has two cameras and reads what follows them for a number past 1.
void Object70B800::makeEyes() {
    if (m1438 > 1)
        originalFaults(0x0012D970, "the game UI's camera is neither of its two");
    stereo.makeEyesFor(m1438 ? distance1820 : distance181C, 1.0f, m1438 ? proj14DC : proj149C,
                       m1438 ? view146C : view143C, false, eyes);
    mtx44_mul_mtx34(m169C[1][0], eyes.projection[0], eyes.view[0]);   // 0x00492604
    mtx44_mul_mtx34(m169C[1][1], eyes.projection[1], eyes.view[1]);
}

namespace {

// The nodes listed with `bit` of +0x68 set, and not left out by +0x0F, in the list's order.
void pickNodes(PtrArrayBuffer<0x40>& shown, const sead::PtrArrayImpl& list, uint32_t bit) {
    auto* const* const nodes = reinterpret_cast<UiNode4B9A10* const*>(list.ptrs);
    for (int32_t i = 0; i < list.ptrNum; ++i)
        if ((nodes[i]->m68 & bit) && nodes[i]->m0F && shown.array.ptrNum < shown.array.ptrNumMax)
            shown.array.ptrs[shown.array.ptrNum++] = static_cast<UiNode*>(nodes[i]);
}

// The same for the scene's own nodes, which +0x0F does not leave out. `reader` is where a node is first read.
void pickSceneNodes(PtrArrayBuffer<0x40>& shown, const sead::PtrArrayImpl& list, uint32_t bit, uint32_t reader) {
    auto* const* const nodes = reinterpret_cast<UiNode4B9A10* const*>(list.ptrs);
    for (int32_t i = 0; i < list.ptrNum; ++i) {
        if (!nodes[i])   // FIX (A)
            originalFaults(reader, "a node that was never made in the interface's list");
        if ((nodes[i]->m68 & bit) && shown.array.ptrNum < shown.array.ptrNumMax)
            shown.array.ptrs[shown.array.ptrNum++] = static_cast<UiNode*>(nodes[i]);
    }
}

// The cursor moved to where the drawer stopped writing (0x0041F7DC). It writes from a pointer (0x0041F7CC), so what it wrote
// is checked after each step.
void keepCommands(uint32_t* end) {
    gpu::State& g = gpu::State::instance();
    const gpu::BlockNode& b = *g.current;
    const size_t at = size_t(reinterpret_cast<uint8_t*>(end) - b.memory.data());
    if (at > b.memory.size())
        originalFaults(0x0041F7E0, "the game UI's commands went past the block's memory");
    g.cursor = b.base + uint32_t(at);
    gUiCommands = end;
}

}  // namespace

// What the draws do with the nodes they picked: the screen's state (`list`), then the drawer begun, each node drawn and the
// drawer ended. `reader` is where a node is first read; bit 0 of `options` leaves out what a recording gets when it is played.
void Object70B800::writeNodes(const CommandBlock& list, UiNode* const* nodes, int32_t count, uint32_t reader, uint32_t options) {
    gpu::State& g = gpu::State::instance();
    m184C = g.cursor;   // 0x006003D8's 0x208
    if (list.words) {
        const uint32_t first = crt::memcpyFirstAccess(g.cursor, 0, 4 * list.words);
        if (!list.commands)
            originalFaults(first, "the game UI's command list was never made");
        std::memcpy(gpu::commandSpace(g.cursor, list.words, first), list.commands, 4 * list.words);   // 0x0010E3C4
        albw_gfx::record::tell_call(list.commands);
    }
    gpu::advanceCursor(4 * list.words);
    keepCommands(drawers20.begin(gpu::commandSpace(g.cursor, 0, 0x0012DE30), matrices, options));   // slot +0x20
    for (int32_t i = 0; i < count; ++i) {
        if (!nodes[i])
            originalFaults(reader, "no node to draw");
        if (nodes[i]->m18 & 2) {
            nodes[i]->draw(drawers20, matrices);   // slot +0x10
            keepCommands(gUiCommands);
        }
    }
    keepCommands(drawers20.end(gUiCommands, matrices, options));   // 0x00403F18
}

// The nodes written as a record of their own.
void Object70B800::drawNodes(const CommandBlock& list, UiNode* const* nodes, int32_t count, uint32_t reader) {
    gpu::endList();   // 0x005FFDC0
    writeNodes(list, nodes, count, reader, 0);
    gpu::endList();
}

// 0x0012DCF4
void Object70B800::drawTop() {
    std::memcpy(matrices.m04, m169C[1][0], sizeof matrices.m04);   // 0x001150B0
    PtrArrayBuffer<0x40> shown;
    pickNodes(shown, mE10.array, 8);
    if (shown.array.ptrNum == 0)
        return;
    makeEyes();
    drawNodes(m182C[1], reinterpret_cast<UiNode* const*>(shown.array.ptrs), shown.array.ptrNum, 0x0012DE60);
}

// 0x0012D9A8
void Object70B800::drawBottom() {
    std::memcpy(matrices.m04, m169C[2][0], sizeof matrices.m04);
    PtrArrayBuffer<0x40> shown;
    pickNodes(shown, mE10.array, 0x10);
    if (shown.array.ptrNum != 0)
        drawNodes(m182C[2], reinterpret_cast<UiNode* const*>(shown.array.ptrs), shown.array.ptrNum, 0x0012DB04);
}

// 0x0012DB6C
void Object70B800::drawNode(UiNode* node) {
    std::memcpy(matrices.m04, m169C[1][0], sizeof matrices.m04);
    drawNodes(m182C[1], &node, 1, 0x0012DC8C);
}

// 0x0012E484
void Object70B800::drawBottomNode(UiNode* node) {
    std::memcpy(matrices.m04, m169C[2][0], sizeof matrices.m04);
    drawNodes(m182C[2], &node, 1, 0x0012E5A4);
}

// 0x0012E6EC
void Object70B800::drawLoadIcon(Object70B800* ui) {
    if (!ui)   // FIX (A)
        originalFaults(0x0012E6F0, kNoUi);
    if (ui->m1848)
        ui->drawNode(ui->m1848);
}

// 0x0012E00C
void Object70B800::drawHomeSign(Object70B800* ui) {
    if (!ui)   // FIX (A)
        originalFaults(0x0012E010, "no game UI: its HOME button's sign is read through null");
    if (ui->m1844 && (ui->m1844->state != 0 || ui->m1844->next != 0))
        ui->drawBottomNode(ui->m1844);
}

namespace {
constexpr const char* kNoSceneUi = "no game UI: the scene's interface is read through null";
}

// A part of 0x0012E048: the nodes written in one of the two lists.
void Object70B800::recordNodes(int which, const PtrArrayBuffer<0x40>& shown, uint32_t reader) {
    gpuMemory[which]->record();   // 0x002FE9CC
    writeNodes(m182C[which], reinterpret_cast<UiNode* const*>(shown.array.ptrs), shown.array.ptrNum, reader, 1);
    gpuMemory[which]->end(0);     // 0x002FEA3C
}

// 0x0012E048
void Object70B800::recordScene(Object70B800* ui) {
    if (!ui)
        originalFaults(0x0012E090, kNoSceneUi);
    PtrArrayBuffer<0x40> inScene, onScreen;
    pickSceneNodes(inScene, ui->mE10.array, 1, 0x0012E0A8);
    pickSceneNodes(onScreen, ui->mE10.array, 2, 0x0012E0A8);
    for (display::GpuMemoryObject* const list : ui->gpuMemory) {
        if (!list)   // FIX (A)
            originalFaults(0x003CC054, "a list of the scene's interface that was never made");
        list->forget();   // 0x002FE9A8
    }
    if (inScene.array.ptrNum != 0) {
        const display::RenderSingleton* const scene = display::RenderSingleton::sInstance;   // 0x0070B960
        if (!scene || !scene->stereoSets[0])   // FIX (A)
            originalFaults(scene ? 0x0012E1A0 : 0x001329BC, "the scene's interface recorded with no cameras");
        display::StereoCameraSet& eyes = *scene->stereoSets[0];   // 0x001329B4
        for (int eye = 0; eye < 2; ++eye)
            mtx44_mul_mtx34(ui->m169C[0][eye], eyes.projections[eye].finishedMatrix(), eyes.cameras[eye].view);   // 0x00492604
        ui->recordNodes(0, inScene, 0x0012E2D4);
    }
    if (onScreen.array.ptrNum != 0) {
        ui->makeEyes();   // 0x0012D8DC
        ui->recordNodes(1, onScreen, 0x0012E3E0);
    }
}

// A part of 0x0012EC04: a list played back with an eye's matrix given before it.
void Object70B800::playNodes(int which, const float matrix[16]) {
    std::memcpy(matrices.m04, matrix, sizeof matrices.m04);   // 0x001150B0
    gpu::State& g = gpu::State::instance();
    keepCommands(drawers20.begin(gpu::commandSpace(g.cursor, 0, 0x0012EC50), matrices, 0));   // slot +0x20
    if (!gpuMemory[which])   // FIX (A)
        originalFaults(0x002FE920, "a list of the scene's interface that was never made");
    gpuMemory[which]->play();   // 0x002FE918
    keepCommands(drawers20.end(gpu::commandSpace(g.cursor, 0, 0x0012EC7C), matrices, 0));   // 0x00403F18
}

// 0x0012EC04
void Object70B800::playScene(Object70B800* ui, int eye) {
    gpu::endList();   // 0x005FFDC0
    if (!ui)
        originalFaults(0x001150C0, kNoSceneUi);
    const int side = eye != 0;
    ui->playNodes(0, ui->m169C[0][side]);
    if (!ui->capture)   // FIX (A)
        originalFaults(0x0026DEB8, "no capture node: its capture read through null");
    ui->capture->drawPicture(side == 0);
    ui->playNodes(1, ui->m169C[1][side]);
}

// 0x0026DEB0
void CaptureNode::drawPicture(bool forLeft) {
    if (!capture)   // FIX (A)
        originalFaults(0x0026DEC0, "no screen capture: its state read through null");
    if (capture->state.current != 2 || (m18 & 4))
        return;
    FaderSet::openCovers(renderTask(0x0026DEE0).m1B8);   // 0x0014A5D4
    capture->drawOver(forLeft, left);
}

// 0x0012EA48
void Object70B800::drawSceneBottom(Object70B800* ui) {
    if (!ui)
        originalFaults(0x001150C0, kNoSceneUi);
    std::memcpy(ui->matrices.m04, ui->m169C[2][0], sizeof ui->matrices.m04);   // 0x001150B0
    PtrArrayBuffer<0x40> shown;
    pickSceneNodes(shown, ui->mE10.array, 4, 0x0012EAA4);
    if (shown.array.ptrNum != 0)
        ui->drawNodes(ui->m182C[2], reinterpret_cast<UiNode* const*>(shown.array.ptrs), shown.array.ptrNum, 0x0012EB98);
}

}  // namespace albw
