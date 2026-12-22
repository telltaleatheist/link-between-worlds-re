// A layout and its build (docs/startup-world.md, "Start-up G-a").
#include "game/layout/layout.h"

#include "game/layout/text_box.h"
#include "game/sead/heap.h"

#include <cstring>
#include <new>

#include "game/crt/c_string.h"
#include "game/graphics/font_rect_drawer.h"
#include "game/graphics/res_font.h"

namespace nw {
namespace lyt {

namespace {

constexpr uint32_t kPan1 = kind("pan1"), kPic1 = kind("pic1"), kTxt1 = kind("txt1"), kWnd1 = kind("wnd1");
constexpr uint32_t kBnd1 = kind("bnd1"), kPrt1 = kind("prt1"), kLyt1 = kind("lyt1"), kTxl1 = kind("txl1");
constexpr uint32_t kFnl1 = kind("fnl1"), kMat1 = kind("mat1"), kCnt1 = kind("cnt1"), kPas1 = kind("pas1");
constexpr uint32_t kPae1 = kind("pae1"), kGrp1 = kind("grp1"), kGrs1 = kind("grs1"), kGre1 = kind("gre1");
constexpr uint32_t kUsd1 = kind("usd1");
constexpr uint32_t kBlyt = 0x626C7974;   // the accessor's type "blyt"

float floatOf(uint32_t w) {
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}
uint32_t bitsOf(float f) {
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}

// The block of 0x34 bytes the part layouts are made in, from the font allocator (cleared first by 0x0050389C).
void* layoutBlock() { return albw::font::allocateFirst(Layout::k3dsSize, 4, sizeof(GameLayout)); }

}  // namespace

// 0x003FD69C
void ControlSrc::set(ResPtr block) {
    name = block + 0x10;
    paneCount = block.u16(0xC, 0x003FD6A4);
    animCount = block.u16(0xE, 0x003FD6AC);
    const uint32_t names = block.u32(8, 0x003FD6B8);
    paneNames = block + int32_t(names);
    animNames = block + int32_t(names + uint32_t(paneCount) * 0x18);
}

// 0x00400540. FIX (A): with no root pane the original calls through null.
Group::Group(ResPtr res, Pane* root) {
    nameLength = copyName(name, res.text(8, 0x00400584), 0x19, res.textEnd(), 0x00400584);
    for (uint32_t i = 0; int32_t(i) < int32_t(res.u16(0x20, 0x004005A8)); ++i) {
        if (!root)
            albw::originalFaults(0x004005C8, "a group built with no root pane: its vtable read through null");
        const ResPtr at = res + (0x24 + 0x18 * int64_t(i));
        Pane* pane = root->findPaneByName(at.text(0, 0x003FFEC0), at.textEnd(), true);   // slot +0x2C
        if (!pane)
            continue;
        void* block = albw::font::allocateFirst(0xC, 4, sizeof(PaneLink));   // 0x00404138
        if (!block)
            continue;
        PaneLink* link = new (block) PaneLink;
        link->pane = pane;
        panes.insertAfter(&link->link, paneCount);   // 0x00112364
    }
}

// 0x004045A8
bool Layout::build(ResPtr data, ResourceAccessor* accessor_, ControlCreator* creator, TextSearcher* searcher) {
    return buildImpl(data, accessor_, creator, searcher, nullptr);   // slot +0x38
}

// 0x00404500
ResPtr Layout::getLayoutResource(const char* name_) const {
    char path[0x48];
    albw::boundedFormat(path, 0x48, 0x47, "%s.bflyt", name_);   // 0x003E6AA8
    return accessor->getResourcePtr(kBlyt, path, nullptr, 0x00404738);   // slot +0x0C
}

// 0x00404664
bool Layout::buildImpl(ResPtr data, ResourceAccessor* accessor_, ControlCreator* creator, TextSearcher* searcher,
                       const PartBuildInfo* parts) {
    accessor = accessor_;
    nw::font::isValidBinaryFile(data.bytes(0, 0x10, 0x003E6604), kind("FLYT"), 0x03000000, 1);   // its answer unused
    ResBlockSet set;
    set.accessor = accessor_;
    set.layout = this;
    BuildArgSet args;
    if (parts) {
        args.magnify[0] = parts->magnify[0];
        args.magnify[1] = parts->magnify[1];
        args.overrideResBlockSet = parts->resBlockSet;
    } else {
        args.magnify[0] = args.magnify[1] = 0x3F800000;   // 1.0
    }
    args.controlCreator = creator;
    args.searcher = searcher;
    args.layout = this;
    args.resBlockSet = &set;
    int32_t groupDepth = 0;
    Pane* lastPane = nullptr;
    bool groupsMade = false;

    ResPtr block = data + data.u16(6, 0x00404738);
    for (uint32_t i = 0; int32_t(i) < int32_t(data.u16(0x10, 0x0040473C)); ++i, block = block + int32_t(block.u32(4, 0x00404C4C))) {
        const uint32_t k = block.u32(0, 0x00404750);
        if (k == kLyt1) {
            layoutSize[0] = block.u32(0xC, 0x00404840);
            layoutSize[1] = block.u32(0x10, 0x0040484C);
            name = block + 0x1C;
            args.partsSize[0] = block.u32(0x14, 0x00404860);
            args.partsSize[1] = block.u32(0x18, 0x00404860);
        } else if (k == kTxl1) {
            set.textureList = block;
        } else if (k == kFnl1) {
            set.fontList = block;
        } else if (k == kMat1) {
            set.materialList = block;
        } else if (k == kCnt1) {
            if (args.controlCreator) {
                ControlSrc src;
                src.set(block);
                args.controlCreator->createControl(src, this);   // slot +0x08
            }
        } else if (k == kPan1 || k == kPic1 || k == kTxt1 || k == kWnd1 || k == kBnd1 || k == kPrt1) {
            args.overrideUsage = 0;
            args.overrideBasicUsage = 0;
            args.overrideBasicInfo = {};
            args.userData = {};
            const ResPtr paneBlock = block;
            ResPtr override;
            Pane* pane = nullptr;
            if (int32_t(data.u16(0x10, 0x004048B4)) > int32_t(i + 1)) {
                const ResPtr next = block + int32_t(block.u32(4, 0x004048D0));
                if (next.u32(0, 0x004048DC) == kUsd1) {
                    block = next;
                    ++i;
                    args.userData = next;
                }
            }
            if (parts && !rootPane) {
                pane = parts->partsPane;   // a part's layout's first pane is the part itself
            } else if (parts) {
                for (uint32_t p = 0; p < parts->propertyCount; ++p) {
                    const ResPtr prop = parts->properties + 0x28 * int64_t(p);
                    bool same = true;
                    for (uint32_t c = 0; c < 0x18; ++c) {
                        const int8_t a = int8_t(paneBlock.u8(0xC + c, 0x0040493C));
                        const int8_t b = int8_t(prop.u8(c, 0x00404940));
                        if (a != b) {
                            same = false;
                            break;
                        }
                        if (a == 0)
                            break;
                    }
                    if (!same)
                        continue;
                    const uint32_t paneAt = prop.u32(0x1C, 0x0040498C);
                    override = paneAt ? parts->block + int32_t(paneAt) : ResPtr();
                    args.overrideUsage = prop.u8(0x18, 0x004049A4);
                    args.overrideBasicUsage = prop.u8(0x19, 0x004049B0);
                    const uint32_t basicAt = prop.u32(0x24, 0x004049B8);
                    args.overrideBasicInfo = basicAt ? parts->block + int32_t(basicAt) : ResPtr();
                    const uint32_t userAt = prop.u32(0x20, 0x004049D4);
                    if (userAt)
                        args.userData = parts->block + int32_t(userAt);
                    break;
                }
            }
            if (!pane) {
                pane = buildPaneObj(k, paneBlock, override, args);   // slot +0x3C
                if (!pane)
                    continue;
            }
            if (!rootPane)
                rootPane = pane;
            if (args.parentPane)
                args.parentPane->appendChild(pane);   // 0x003FF898
            if (k == kPrt1) {
                auto* part = static_cast<Parts*>(pane);
                PartBuildInfo info;
                const ResPtr src = override ? override : paneBlock;
                info.resBlockSet = override ? args.overrideResBlockSet : &set;
                info.propertyCount = src.u32(0x54, 0x00404AAC);
                info.properties = src + 0x60;
                info.partsPane = pane;
                info.block = src;
                info.magnify[0] = bitsOf(pane->size[0] / paneBlock.f32(0x4C, 0x00404AD8) * src.f32(0x58, 0x00404AD4));
                info.magnify[1] = bitsOf(pane->size[1] / paneBlock.f32(0x50, 0x00404ADC) * src.f32(0x5C, 0x00404AE0));
                const ResPtr layoutName = src + (0x60 + 0x28 * int64_t(src.u32(0x54, 0x00404B00)));
                if (Layout* child = buildPartsLayout(layoutName.text(0, 0x00404B24), info, args)) {   // slot +0x40
                    part->layout = child;
                    partsPanes.insertAfter(&part->partsLink, partsCount);   // 0x00112364
                }
            }
            lastPane = pane;
        } else if (k == kPas1) {
            args.parentPane = lastPane;
        } else if (k == kPae1) {
            lastPane = args.parentPane;
            if (!args.parentPane)
                albw::originalFaults(0x00404B5C, "a pae1 block with no parent pane: its parent read through null");
            args.parentPane = args.parentPane->parent;
        } else if (k == kGrp1) {
            if (!groupsMade) {
                groupsMade = true;
                void* mem = albw::font::allocateFirst(0xC, 4, sizeof(GroupContainer));   // inlined
                groups = mem ? new (mem) GroupContainer : nullptr;
            } else if (groups && groupDepth == 1) {
                Pane* const root = rootPane;
                if (void* mem = albw::font::allocateFirst(Group::k3dsSize, 4, sizeof(Group)))   // inlined
                    groups->append(new (mem) Group(block, root));   // 0x00400540, 0x00112354
            }
        } else if (k == kGrs1) {
            ++groupDepth;
        } else if (k == kGre1) {
            --groupDepth;
        }
    }
    return true;
}

// 0x0040415C
Pane* Layout::buildPaneObj(uint32_t k, ResPtr block, ResPtr override, const BuildArgSet& args) {
    using albw::font::allocateFirst;
    if (k == kPan1) {
        void* mem = allocateFirst(Pane::k3dsSize, 4, sizeof(Pane));
        return mem ? new (mem) Pane(block, args) : nullptr;
    }
    if (k == kPic1) {
        void* mem = allocateFirst(Picture::k3dsSize, 4, sizeof(Picture));
        return mem ? new (mem) Picture(block, override, args) : nullptr;
    }
    if (k == kBnd1) {
        void* mem = allocateFirst(Pane::k3dsSize, 4, sizeof(Bounding));
        return mem ? new (mem) Bounding(block, args) : nullptr;
    }
    if (k == kWnd1) {
        void* mem = allocateFirst(Window::k3dsSize, 4, sizeof(Window));
        return mem ? new (mem) Window(block, override, args) : nullptr;
    }
    if (k == kTxt1) {
        void* mem = allocateFirst(TextBox::k3dsSize, 4, sizeof(TextBox));
        return mem ? new (mem) TextBox(block, override, args, false) : nullptr;   // 0x00405AE0
    }
    if (k == kPrt1) {
        void* mem = allocateFirst(Parts::k3dsSize, 4, sizeof(Parts));
        return mem ? new (mem) Parts(block, args) : nullptr;
    }
    return nullptr;
}

// 0x00404360. FIX (A): with no room for the layout the original builds through null.
Layout* Layout::buildPartsLayout(const char* name_, const PartBuildInfo& info, const BuildArgSet& args) {
    const ResPtr data = getLayoutResource(name_);   // inlined
    void* mem = albw::font::allocateFirst(k3dsSize, 4, sizeof(Layout));   // inlined
    if (!mem)
        albw::originalFaults(0x00404420, "no room for a part's layout: built through null");
    Layout* child = new (mem) Layout;
    child->buildImpl(data, accessor, args.controlCreator, args.searcher, &info);   // slot +0x38
    return child;
}

// 0x005037FC
Pane* GameLayout::buildPaneObj(uint32_t k, ResPtr block, ResPtr override, const BuildArgSet& args) {
    if (k == kPrt1) {
        void* mem = albw::font::allocateFirst(GameParts::k3dsSize, 4, sizeof(GameParts));   // 0x00404138
        return mem ? new (mem) GameParts(block, args) : nullptr;                             // 0x0026E7D4
    }
    if (k == kTxt1) {
        void* mem = albw::font::allocateFirst(GameTextBox::k3dsSize, 4, sizeof(GameTextBox));   // 0x00404138
        return mem ? new (mem) GameTextBox(block, override, args, sead::Heap::address3dsOf(mem)) : nullptr;   // 0x0012F4D4
    }
    return Layout::buildPaneObj(k, block, override, args);
}

// 0x0050389C. FIX (A): with no room for the layout the original builds through null.
Layout* GameLayout::buildPartsLayout(const char* name_, const PartBuildInfo& info, const BuildArgSet& args) {
    const ResPtr data = getLayoutResource(name_);   // 0x00404500
    void* mem = layoutBlock();
    if (!mem)
        albw::originalFaults(0x00503914, "no room for a part's layout: built through null");
    Layout* child = new (mem) GameLayout;   // cleared, 0x00404C78, then the vtable 0x006EE450
    child->buildImpl(data, accessor, args.controlCreator, args.searcher, &info);   // slot +0x38
    return child;
}

}  // namespace lyt
}  // namespace nw
