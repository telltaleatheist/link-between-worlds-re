// Reads and writes of a field of a game object at a byte offset, for the ports that take an object as bytes. memcpy keeps them
// well defined for any alignment, and every access happens in the order the original's code made it.
#ifndef ALBW_GAME_COMMON_FIELD_ACCESS_H
#define ALBW_GAME_COMMON_FIELD_ACCESS_H

#include <cstdint>
#include <cstring>

namespace albw {
namespace field {

inline float f32(const uint8_t* p, int64_t offset) { float v; memcpy(&v, p + offset, 4); return v; }
inline uint32_t u32(const uint8_t* p, int64_t offset) { uint32_t v; memcpy(&v, p + offset, 4); return v; }
inline uint16_t u16(const uint8_t* p, int64_t offset) { uint16_t v; memcpy(&v, p + offset, 2); return v; }
inline void put_f32(uint8_t* p, int64_t offset, float v) { memcpy(p + offset, &v, 4); }
inline void put_u32(uint8_t* p, int64_t offset, uint32_t v) { memcpy(p + offset, &v, 4); }
inline void put_u16(uint8_t* p, int64_t offset, uint16_t v) { memcpy(p + offset, &v, 2); }

}  // namespace field
}  // namespace albw

#endif
