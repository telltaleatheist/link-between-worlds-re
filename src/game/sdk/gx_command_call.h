// Command lists called from another list: the padding before a call and the call's own commands.
#ifndef ALBW_GAME_SDK_GX_COMMAND_CALL_H
#define ALBW_GAME_SDK_GX_COMMAND_CALL_H

#include <cstdint>

namespace nn {
namespace gx {

constexpr uint32_t kCallBytes = 0x18;   // what callList writes

// 0x003CC1E4: zero words at `out`, after a piece `bytes` long, up to a multiple of 16 bytes; the end.
uint32_t* padList(uint32_t* out, uint32_t bytes);

// 0x003CC230: a call of the `bytes` of commands at `target`, then back to what follows it, whose length goes in
// `lengthSlot` once it is known; the end.
uint32_t* callList(uint32_t* out, uint32_t*& lengthSlot, const uint32_t* target, uint32_t bytes);

}  // namespace gx
}  // namespace nn

#endif
