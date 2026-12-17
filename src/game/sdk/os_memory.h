// The parts of nn::os that size and place the game's memory (docs/native-objects.md, "The root heap"). On the 3DS
// they ask the kernel; here they give the numbers the kernel would, as bookkeeping: no host memory is behind them.
#ifndef ALBW_GAME_SDK_OS_MEMORY_H
#define ALBW_GAME_SDK_OS_MEMORY_H

#include <cstdint>

namespace nn {
namespace os {

// 0x00102290: the application's memory, the kernel's APPMEMALLOC (0x1FF80040). The game's exheader asks for the old
// 3DS's system mode 0, which gives 64 MB.
uint32_t GetAppMemorySize();
// 0x001022A0: the memory the game has taken so far (svc 0x3A, resource 1): its code, data and bss pages, its main
// thread's stack, its heap and its device memory.
uint32_t GetUsingMemorySize();
// 0x00102304: the device memory (linear, for the GPU) made `size` bytes, a multiple of 0x1000. Gives 0, or the
// original's error 0xE0E01BF2 for a size that isn't one.
uint32_t SetDeviceMemorySize(uint32_t size);
uint32_t GetDeviceMemoryAddress();   // 0x0010EE40: 0 until the device memory is first made
uint32_t GetDeviceMemorySize();      // 0x001022F4

}  // namespace os
}  // namespace nn

#endif
