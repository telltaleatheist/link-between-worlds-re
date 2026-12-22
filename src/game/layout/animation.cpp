// A layout's animations (docs/startup-world.md, "Start-up G-b").
#include "game/layout/animation.h"

#include <cstring>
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
// The kinds of a pane's.
constexpr uint32_t kFlpa = 0x41504C46, kFlvc = 0x43564C46, kFlvi = 0x49564C46;
constexpr float kNear = 0.001f;   // 0x003FF880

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

uint32_t bitsOf(float f) {
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}

// A color's byte from a curve's value: rounded to the nearest, held in 0 to 255. The upper bound is compared as an
// integer, which takes a NaN with its sign clear for 255; the conversion makes one with its sign set 0.
uint8_t colorByte(float value) {
    value = value + 0.5f;
    if (value < 0.0f)
        value = 0.0f;
    else if (int32_t(bitsOf(value)) > 0x437F0000)
        value = 255.0f;
    return value >= 0.0f ? uint8_t(uint32_t(value)) : 0;
}

// One target of an animation info (at the info's offset `at`, read by `reader`).
struct Target {
    ResPtr at, keys;
    uint32_t count;
};
Target targetOf(ResPtr info, uint32_t j, uint32_t reader, uint32_t keysReader, uint32_t countReader) {
    const ResPtr t = info + int32_t(info.u32(8 + 4 * j, reader));
    return {t, t + int32_t(t.u32(8, keysReader)), t.u16(4, countReader)};
}

// `n` bytes at `at` of the material's block. FIX (A): what is past the block the original writes over.
uint8_t* placeIn(const Material& material, uint32_t at, uint32_t n, uint32_t writer) {
    if (!material.mem || at + n > material.memSize)
        albw::originalFaults(writer, "an animation written past its material's block");
    return material.mem + at;
}

}  // namespace

// 0x003FF720
float curveValue(ResPtr keys, uint32_t count, float frame) {
    if (count == 1 || frame <= keys.f32(0, 0x003FF724))
        return keys.f32(4, 0x003FF730);
    const ResPtr last = keys + 12 * (int64_t(count) - 1);
    if (last.f32(0, 0x003FF740) <= frame)
        return last.f32(4, 0x003FF74C);
    int32_t lo = 0, hi = int32_t(count) - 1;
    while (lo != hi - 1 && lo != hi) {
        const int32_t mid = (lo + hi) / 2;
        if (frame <= keys.f32(12 * mid, 0x003FF784))
            hi = mid;
        else
            lo = mid;
    }
    const ResPtr k0 = keys + 12 * lo, k1 = keys + 12 * hi;
    const float frame1 = k1.f32(0, 0x003FF7AC);
    const float past = frame - frame1;
    if (-kNear < past && past < kNear) {
        if (uint32_t(hi) < count - 1 && k1.f32(12, 0x003FF7DC) == frame1)
            return k1.f32(16, 0x003FF7EC);
        return k1.f32(4, 0x003FF7F4);
    }
    const float frame0 = k0.f32(0, 0x003FF800);
    const float x = frame - frame0;
    const float value0 = k0.f32(4, 0x003FF81C), value1 = k1.f32(4, 0x003FF820);
    const float slope0 = k0.f32(8, 0x003FF824), slope1 = k1.f32(8, 0x003FF828);
    const float per = 1.0f / (frame1 - frame0);
    const float x2d = x * x * per;     // x squared over the length, then over its square; x cubed over the square, the cube
    const float x2d2 = x2d * per;
    const float x3d2 = x * x2d2;
    const float x3d3 = x3d2 * per;
    const float slope0Part = x3d2 - x2d * 2.0f + x;
    const float slope1Part = x3d2 - x2d;
    const float value0Part = x3d3 * 2.0f - x2d2 * 3.0f + 1.0f;
    const float value1Part = x3d3 * -2.0f + x2d2 * 3.0f;
    return value0Part * value0 + value1 * value1Part + slope0 * slope0Part + slope1 * slope1Part;
}

uint16_t stepValue(ResPtr keys, uint32_t count, float frame, const StepReaders& at) {
    if (count == 1 || frame <= keys.f32(0, at.first))
        return keys.u16(4, at.value);
    const ResPtr last = keys + 8 * (int64_t(count) - 1);
    if (last.f32(0, at.last) <= frame)
        return last.u16(4, at.value);
    int32_t lo = 0, hi = int32_t(count) - 1;
    while (lo != hi - 1 && lo != hi) {
        const int32_t mid = (lo + hi) / 2;
        if (keys.f32(8 * mid, at.middle) > frame)
            hi = mid;
        else
            lo = mid;
    }
    const float past = frame - keys.f32(8 * hi, at.near);
    return keys.u16(8 * (-kNear < past && past < kNear ? hi : lo) + 4, at.value);
}

// 0x0050393C: the list's walk, its next taken after each transform's step.
void Layout::animate() {
    for (ListLink* l = anims.prev; l != &anims; l = l->prev)
        static_cast<ItemLink<AnimTransformBasic>*>(l)->owner->animate();   // slot +0x14
}

// 0x003FEE98
void AnimTransformBasic::animate() {
    if (!enabled)
        return;
    const uint16_t n = bindCount;
    for (uint32_t i = 0; i < n; ++i) {
        const AnimLink& l = links[i];
        if (l.content.u8(0x1D, 0x003FEEC8) == 0)
            animatePane(l.pane, l.content);            // slot +0x48
        else
            animateMaterial(l.material, l.content);    // slot +0x4C
    }
}

// 0x003FE3A8. FIX (A): a value past the pane's size (type 10 on) the original writes over its flags and what follows.
void AnimTransformBasic::animatePane(Pane* pane, ResPtr content) {
    for (uint32_t k = 0; k < content.u8(0x1C, 0x003FE628); ++k) {
        const ResPtr info = content + int32_t(content.u32(0x20 + 4 * k, 0x003FE3EC));
        const uint32_t kindWord = info.u32(0, 0x003FE3FC);
        if (kindWord != kFlpa && kindWord != kFlvc && kindWord != kFlvi)
            continue;
        for (uint32_t j = 0; j < info.u8(4, 0x003FE430); ++j) {
            if (kindWord == kFlpa) {   // the place, the turn, the scale, the size: a float each
                const Target t = targetOf(info, j, 0x003FE43C, 0x003FE448, 0x003FE454);
                const uint8_t type = t.at.u8(1, 0x003FE44C);
                const float value = curveValue(t.keys, t.count, frame);
                if (type < 3)
                    pane->translate[type] = value;
                else if (type < 6)
                    pane->rotate[type - 3] = value;
                else if (type < 8)
                    pane->scale[type - 6] = value;
                else if (type < 10)
                    pane->size[type - 8] = value;
                else
                    albw::originalFaults(0x003FE468, "an animation written past its pane's size");
                pane->flags |= 0x10;
            } else if (kindWord == kFlvi) {   // shown or not
                const Target t = targetOf(info, j, 0x003FE4A8, 0x003FE4B0, 0x003FE4B4);
                const uint16_t value =
                    stepValue(t.keys, t.count, frame, {0x003FE4C8, 0x003FE514, 0x003FE554, 0x003FE578, 0x003FE4D8});
                pane->flags = uint8_t((pane->flags & 0xFE) | (value != 0 ? 1 : 0));
            } else {   // the corners' colors, and the alpha
                const Target t = targetOf(info, j, 0x003FE5BC, 0x003FE5C8, 0x003FE5CC);
                pane->setColorElement(t.at.u8(1, 0x003FE5F8), colorByte(curveValue(t.keys, t.count, frame)));   // slot +0x18
            }
        }
    }
}

// 0x003FE8C8
void AnimTransformBasic::animateMaterial(Material* material, ResPtr content) {
    Material& m = *material;
    for (uint32_t k = 0; k < content.u8(0x1C, 0x003FEE70); ++k) {
        const ResPtr info = content + int32_t(content.u32(0x20 + 4 * k, 0x003FE918));
        const uint32_t kindWord = info.u32(0, 0x003FE92C);
        if (kindWord != kFlmc && kindWord != kFlts && kindWord != kFltp && kindWord != kFlim && kindWord != kFlac &&
            kindWord != kFlfs)
            continue;
        for (uint32_t j = 0; j < info.u8(4, 0x003FE988); ++j) {
            switch (kindWord) {
            case kFlmc: {   // the black and white colors' bytes
                const Target t = targetOf(info, j, 0x003FE998, 0x003FE9A4, 0x003FE9A8);
                const uint8_t value = colorByte(curveValue(t.keys, t.count, frame));
                const uint8_t type = t.at.u8(1, 0x003FE9D4);
                if (type < 8)
                    reinterpret_cast<uint8_t*>(m.colors)[type] = value;
                break;
            }
            case kFlts: {   // a texture's transform
                const Target t = targetOf(info, j, 0x003FEA5C, 0x003FEA68, 0x003FEA78);
                const uint8_t index = t.at.u8(0, 0x003FEA6C), type = t.at.u8(1, 0x003FEA70);
                const float value = curveValue(t.keys, t.count, frame);
                std::memcpy(placeIn(m, m.cap.texSRTAt() + index * 0x14 + type * 4, 4, 0x003FEAA0), &value, 4);
                m.m9E &= ~4;
                break;
            }
            case kFltp: {   // a texture taken for another, when it is loaded
                const Target t = targetOf(info, j, 0x003FEAE0, 0x003FEAE8, 0x003FEAF0);
                const uint16_t value =
                    stepValue(t.keys, t.count, frame, {0x003FEB00, 0x003FEB5C, 0x003FEB9C, 0x003FEBC0, 0x003FEB10});
                if (!textures || value >= textureCount || !textures[value])   // FIX (A)
                    albw::originalFaults(0x003FEB18, "an animation's texture that is not there");
                if (textures[value]->physical) {
                    texmap::set(placeIn(m, t.at.u8(0, 0x003FEB24) * 0x20u, 0x20, 0x00404F34), textures[value]);
                    m.m9E &= ~4;
                }
                break;
            }
            case kFlim: {   // the indirect transform
                const Target t = targetOf(info, j, 0x003FEC2C, 0x003FEC38, 0x003FEC44);
                const uint8_t type = t.at.u8(1, 0x003FEC3C);
                const float value = curveValue(t.keys, t.count, frame);
                std::memcpy(placeIn(m, m.cap.indirectAt() + type * 4, 4, 0x003FEC90), &value, 4);
                break;
            }
            case kFlac: {   // what the alpha test compares with, held in 0 to 1
                const Target t = targetOf(info, j, 0x003FECC8, 0x003FECD4, 0x003FECDC);
                float value = curveValue(t.keys, t.count, frame);
                if (value < 0.0f)
                    value = 0.0f;
                else if (int32_t(bitsOf(value)) > 0x3F800000)
                    value = 1.0f;
                std::memcpy(placeIn(m, m.cap.alphaCompareAt(), 8, 0x003FED68) + 4, &value, 4);
                break;
            }
            default: {   // the font shadow's colors' bytes
                const Target t = targetOf(info, j, 0x003FEDA0, 0x003FEDAC, 0x003FEDB0);
                const uint8_t value = colorByte(curveValue(t.keys, t.count, frame));
                *placeIn(m, m.cap.fontShadowAt() + t.at.u8(1, 0x003FEDE4), 1, 0x003FEE5C) = value;
                break;
            }
            }
        }
    }
}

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

Group* findGroupByName(GroupContainer* container, const char* name) {
    if (!container)
        albw::originalFaults(0x003FDF94, "a group looked for in no container");
    for (ListLink* l = container->groups.prev; l != &container->groups; l = l->prev) {
        Group* const g = static_cast<ItemLink<Group>*>(l)->owner;
        if (std::strncmp(g->name, name, 0x18) == 0)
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
