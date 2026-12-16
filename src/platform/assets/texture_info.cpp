#include "texture_info.h"

namespace albw_assets {

bool level_span(const TextureInfo& t, uint32_t level, uint64_t* offset, uint64_t* size) {
    if (level >= t.level_size.size()) return false;
    uint64_t at = t.offset;
    for (uint32_t i = 0; i < level; i++) at += t.level_size[i];
    *offset = at;
    *size = t.level_size[level];
    return true;
}

void level_dims(uint32_t width, uint32_t height, uint32_t level, uint32_t* w, uint32_t* h) {
    uint32_t a = level >= 32 ? 0 : width >> level, b = level >= 32 ? 0 : height >> level;
    a = (a + 7) / 8 * 8;
    b = (b + 7) / 8 * 8;
    *w = a < 8 ? 8 : a;
    *h = b < 8 ? 8 : b;
}

bool compute_levels(TextureInfo* t) {
    t->level_size.clear();
    t->size = 0;
    if (t->mips == 0 || t->mips > 16 || t->width == 0 || t->height == 0) return false;
    for (uint32_t l = 0; l < t->mips; l++) {
        uint32_t w, h;
        level_dims(t->width, t->height, l, &w, &h);
        const size_t s = albw_gfx::encoded_size(t->format, w, h);
        if (!s) return false;
        t->level_size.push_back(s);
        t->size += s;
    }
    return true;
}

}  // namespace albw_assets
