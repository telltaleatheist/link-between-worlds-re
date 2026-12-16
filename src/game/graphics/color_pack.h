// Colors from floats to packed bytes. Each channel is limited to 0..1 (a NaN stays a NaN and becomes 0), scaled by 255, rounded by
// adding a half and cutting the fraction (a product rounds before the half is added), and kept to eight bits. Red is the lowest byte.
#ifndef ALBW_GAME_GRAPHICS_COLOR_PACK_H
#define ALBW_GAME_GRAPHICS_COLOR_PACK_H

#include <cstdint>

namespace albw {

uint32_t color_pack_rgba(const float rgba[4]);                   // 0x00420CB8: red, green, blue, alpha as floats: red | green << 8 | blue << 16 | alpha << 24
uint32_t color_pack_rgb_alpha(const float rgb[3], uint32_t alpha);   // 0x00420DE8: the alpha is already a number; its low byte is the top byte

}  // namespace albw

#endif
