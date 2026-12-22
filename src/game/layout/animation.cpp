// A layout's animations (docs/startup-world.md, "Start-up G-b").
#include "game/layout/animation.h"

#include <new>

#include "game/graphics/font_rect_drawer.h"
#include "game/graphics/res_font.h"
#include "game/layout/layout.h"

namespace nw {
namespace lyt {

namespace {

// The file's magic and its blocks', as read.
constexpr uint32_t kFlan = 0x4E414C46;   // "FLAN"
constexpr uint32_t kPah1 = 0x31686170, kPai1 = 0x31696170, kPat1 = 0x31746170;
// The kinds of a material's animation (an animation info's first word).
constexpr uint32_t kFlmc = 0x434D4C46, kFltp = 0x50544C46, kFlfs = 0x53464C46, kFlts = 0x53544C46,
                   kFlim = 0x4D494C46, kFlac = 0x43414C46;

// The names' compare 0x003FEF0C and 0x003FDF90 inline: up to `limit` signed characters of `own` and the file's
// `name`, equal up to a 0 or all of them.
bool sameName(const char* own, ResPtr name, uint32_t limit, uint32_t reader) {
    for (uint32_t i = 0; i < limit; ++i) {
        const int8_t a = int8_t(own[i]), b = int8_t(name.u8(i, reader));
        if (a != b)
            return false;
        if (a == 0)
            return true;
    }
    return true;
}

}  // namespace

// 0x003FD888
void AnimResource::set(ResPtr res) {
    file = pai1 = pat1 = pah1 = ResPtr();
    if (!nw::font::isValidBinaryFile(res.bytes(0, 0x14, 0x003E6604), kFlan, 0x03000000, 1))   // 0x003E6600
        return;
    file = res;
    ResPtr block = res + res.u16(6, 0x003FD8CC);
    for (int32_t i = 0; int32_t(res.u16(0x10, 0x003FD914)) > i; ++i) {
        const uint32_t magic = block.u32(0, 0x003FD8E4);
        if (magic == kPah1)
            pah1 = block;
        else if (magic == kPai1)
            pai1 = block;
        else if (magic == kPat1)
            pat1 = block;
        block = block + int32_t(block.u32(4, 0x003FD908));
    }
}

// 0x005689B4
uint16_t AnimResource::groupCount() const { return pat1 ? pat1.u16(0xA, 0x005689BC) : 0; }

// 0x005689C4
ResPtr AnimResource::groupNames() const {
    return pat1 ? pat1 + int32_t(pat1.u32(0x10, 0x005689CC)) : ResPtr();
}

// 0x005689D8
uint16_t AnimResource::shareCount() const { return pah1 ? pah1.u16(0xC, 0x005689E0) : 0; }

// 0x003FE298
void AnimTransformBasic::setResource(ResPtr res_, ResourceAccessor* accessor) {
    setResource(res_, accessor, res_.u16(0xE, 0x003FE2A0));   // slot +0x24
}

// 0x003FE2A8: both arrays from the font allocator (0x00404138), each entry cleared.
void AnimTransformBasic::setResource(ResPtr res_, ResourceAccessor* accessor, uint16_t bindCap_) {
    res = res_;
    textures = nullptr;
    const uint16_t n = res_.u16(0xC, 0x003FE2C4);
    if (n) {
        void* const block = albw::font::allocateFirst(uint32_t(n) * 4, 4, sizeof(const TexInfo*) * n);
        if (block) {
            textures = static_cast<const TexInfo**>(block);
            textureCount = n;
            for (uint32_t i = 0; i < n; ++i)
                textures[i] = nullptr;
            const ResPtr names = res_ + 0x14;
            for (int32_t i = 0; int32_t(res_.u16(0xC, 0x003FE34C)) > i; ++i) {
                const ResPtr name = names + int32_t(names.u32(4 * i, 0x003FE32C));
                if (!accessor)
                    albw::originalFaults(0x003FE334, "an animation's textures asked of no accessor");
                textures[i] = accessor->getTexture(name.text(0, 0x003FE334), name.textEnd());   // slot +0x14
            }
        }
    }
    void* const block = albw::font::allocateFirst(uint32_t(bindCap_) * 8, 4, sizeof(AnimLink) * bindCap_);
    links = block ? new (block) AnimLink[bindCap_] : nullptr;
    if (links)
        bindCap = bindCap_;
}

// 0x003FEF0C. FIX (A): with no group, the original reads its panes through null.
void AnimTransformBasic::bindGroup(Group* group) {
    const ResPtr contents = res + int32_t(res.u32(0x10, 0x003FEF20));
    for (uint16_t i = 0; res.u16(0xE, 0x003FEF94) > i; ++i) {
        const ResPtr content = res + int32_t(contents.u32(4 * i, 0x003FEF34));
        const bool paneContent = content.u8(0x1D, 0x003FEF3C) == 0;
        if (!group)
            albw::originalFaults(paneContent ? 0x003FEFAC : 0x003FEF4C, "an animation bound to no group");
        if (paneContent) {
            // a pane's: the group's pane of the content's name
            Pane* found = nullptr;
            for (ListLink* l = group->panes.prev; l != &group->panes; l = l->prev) {
                Pane* const pane = static_cast<ItemLink<PaneLink>*>(l)->owner->pane;
                if (sameName(pane->name, content, 0x18, 0x003FEFCC)) {
                    found = pane;
                    break;
                }
            }
            if (!found)
                continue;
            if (bindCount >= bindCap)
                return;
            links[bindCount].pane = found;
            links[bindCount].content = content;
            ++bindCount;
        } else {
            // a material's: the first of the group's panes that has it
            for (ListLink* l = group->panes.prev; l != &group->panes; l = l->prev) {
                Pane* const pane = static_cast<ItemLink<PaneLink>*>(l)->owner->pane;
                if (Material* const m = pane->findMaterialByName(content, false)) {   // slot +0x30
                    if (!bindMaterial(m, content))
                        return;
                    break;
                }
            }
        }
    }
}

// 0x003FE664. FIX (A): with textures named but no array for them, the original reads them through null.
bool AnimTransformBasic::bindMaterial(Material* material, ResPtr content) {
    if (bindCount >= bindCap)
        return false;
    bool ok = true;
    if (content) {
        const uint8_t infos = content.u8(0x1C, 0x003FE6A4);
        for (uint32_t k = 0; k < infos; ++k) {
            const ResPtr info = content + int32_t(content.u32(0x20 + 4 * k, 0x003FE6BC));
            const uint32_t kindWord = info.u32(0, 0x003FE6D8);
            const uint8_t targets = info.u8(4, 0x003FE6CC);
            for (uint32_t j = 0; j < targets; ++j) {
                const ResPtr target = info + int32_t(info.u32(8 + 4 * j, 0x003FE6E8));
                const uint32_t cap = material->cap.word, used = material->used.word;
                switch (kindWord) {
                case kFltp: {   // the texture pattern: a map the material has, its textures loaded
                    if (!textures)
                        ok = false;
                    if ((used & 3) <= target.u8(0, 0x003FE794))
                        ok = false;
                    if (target.u8(2, 0x003FE7A8) != 1)
                        ok = false;
                    if (target.u8(1, 0x003FE7AC) != 0)
                        ok = false;
                    const uint16_t files = res.u16(0xC, 0x003FE7C8);
                    for (int32_t f = 0; int32_t(files) > f; ++f) {
                        if (!textures)
                            albw::originalFaults(0x003FE7D8, "an animation's textures read through null");
                        if (!textures[f])
                            albw::originalFaults(0x003FE7DC, "an animation's missing texture read through null");
                        if (textures[f]->physical == 0) {
                            ok = false;
                            break;
                        }
                    }
                    break;
                }
                case kFlmc: {   // a material color: one of eight, of curve type 2
                    const uint8_t t1 = target.u8(1, 0x003FE738), t2 = target.u8(2, 0x003FE73C);
                    if (t1 >= 8)
                        ok = false;
                    if (t2 != 2)
                        ok = false;
                    break;
                }
                case kFlts: {   // a texture transform the material has room for
                    const uint8_t t0 = target.u8(0, 0x003FE758);
                    if (t0 >= 3)
                        ok = false;
                    if (t0 >= (cap >> 2 & 3))
                        ok = false;
                    const uint8_t t1 = target.u8(1, 0x003FE76C), t2 = target.u8(2, 0x003FE770);
                    if (t1 >= 5)
                        ok = false;
                    if (t2 != 2)
                        ok = false;
                    break;
                }
                case kFlim: {   // the indirect transform
                    const uint8_t t1 = target.u8(1, 0x003FE800), t2 = target.u8(2, 0x003FE804);
                    if (!(cap & 0x1000))
                        ok = false;
                    if (t1 >= 3)
                        ok = false;
                    if (t2 != 2)
                        ok = false;
                    break;
                }
                case kFlac: {   // the alpha test
                    const uint8_t t1 = target.u8(1, 0x003FE828), t2 = target.u8(2, 0x003FE82C);
                    if (!(cap & 0x200))
                        ok = false;
                    if (t1 != 0)
                        ok = false;
                    if (t2 != 2)
                        ok = false;
                    break;
                }
                case kFlfs: {   // the font shadow
                    const uint8_t t1 = target.u8(1, 0x003FE850), t2 = target.u8(2, 0x003FE854);
                    if (!(cap & 0x10000))
                        ok = false;
                    if (t1 >= 7)
                        ok = false;
                    if (t2 != 2)
                        ok = false;
                    break;
                }
                default:
                    break;
                }
            }
        }
        if (!ok)
            return true;
    }
    links[bindCount].material = material;
    links[bindCount].content = content;
    ++bindCount;
    return true;
}

// 0x00404550: from the font allocator, at 4, as the global allocator 0x00714C80 gives it.
AnimTransformBasic* createAnimTransform(Layout* layout) {
    void* const block = albw::font::allocateFirst(AnimTransformBasic::k3dsSize, 4, sizeof(AnimTransformBasic));
    if (!block)
        return nullptr;
    AnimTransformBasic* const anim = new (block) AnimTransformBasic();
    layout->anims.insertAfter(&anim->link, layout->animCount);   // 0x00112364
    return anim;
}

// 0x003FDF90. FIX (A): with no container, the original reads its list through null.
Group* findGroupByName(GroupContainer* container, ResPtr name) {
    if (!container)
        albw::originalFaults(0x003FDF94, "a group looked for in no container");
    for (ListLink* l = container->groups.prev; l != &container->groups; l = l->prev) {
        Group* const g = static_cast<ItemLink<Group>*>(l)->owner;
        if (sameName(g->name, name, 0x18, 0x003FDFB0))
            return g;
    }
    return nullptr;
}

// 0x003FDD84
void bindAnimation(Group* group, AnimTransformBasic* anim, bool enable) {
    anim->bindGroup(group);   // slot +0x2C
    anim->setEnable(enable);  // slot +0x10
}

}  // namespace lyt
}  // namespace nw
