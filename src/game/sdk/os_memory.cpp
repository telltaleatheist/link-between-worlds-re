// nn::os's memory numbers (docs/native-objects.md, "The root heap"). The kernel calls are replaced by the numbers they
// give; where those come from is in the doc.
#include "game/sdk/os_memory.h"

namespace nn {
namespace os {

namespace {

constexpr uint32_t kAppMemory = 0x04000000;      // APPMEMALLOC in system mode 0
constexpr uint32_t kCodePages = 0x6B0 * 0x1000;  // text 0x593, read-only 0x6C, data and bss 0xB1 pages (exheader)
constexpr uint32_t kMainStack = 0x40000;         // the exheader's stack size
constexpr uint32_t kHeap = 0x60000;              // made before main by 0x00100E60 (nn::os::SetHeapSize, 0x00100DA4)
constexpr uint32_t kLinearStart = 0x14000000;    // where the kernel's first linear block for the game would start

struct DeviceMemory {      // 0x00714A30
    uint32_t address = 0;  // +0x00
    uint32_t size = 0;     // +0x04
} sDevice;

}  // namespace

uint32_t GetAppMemorySize() { return kAppMemory; }

uint32_t GetUsingMemorySize() { return kCodePages + kMainStack + kHeap + sDevice.size; }

uint32_t SetDeviceMemorySize(uint32_t size) {
    if (size & 0xFFF)
        return 0xE0E01BF2;
    if (size > sDevice.size && sDevice.size == 0)
        sDevice.address = kLinearStart;
    if (size == 0)
        sDevice.address = 0;
    sDevice.size = size;
    return 0;
}

uint32_t GetDeviceMemoryAddress() { return sDevice.address; }

uint32_t GetDeviceMemorySize() { return sDevice.size; }

}  // namespace os
}  // namespace nn
