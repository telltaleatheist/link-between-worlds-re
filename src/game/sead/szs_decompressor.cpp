// sead's SZS decompressor: a Yaz0-packed file read through a work buffer and unpacked, decompiled by hand
// (docs/file-devices.md, "The SZS decompressor").
#include "game/common/lz_leaves.h"
#include "game/common/not_ported.h"
#include "game/sead/file_device.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"

namespace sead {

namespace {

// The packed file's header words are big-endian; the original turns them to the host's order through sead's table
// (0x006BDFDC, by sead::Endian at 0x007166E0, little on the 3DS once the start-up has set it).
uint32_t be32(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
}

constexpr uint32_t kYaz0 = 0x59617A30;   // "Yaz0"

// With no room for the unpacked file (`dest` null) its first byte is written, or a copy read, through null: `at`.
void needRoom(const uint8_t* dest, uint32_t at) {
    if (!dest)
        albw::originalFaults(at, "no room for the unpacked file: its first bytes go through null");
}

// A copy of `count` bytes from `distance` back, byte by byte so it may run over its own output. FIX (A): a byte from
// before the start of the unpacking reads 0 (docs/fixes.md).
uint8_t* copyBack(uint8_t* dest, const uint8_t* start, uint32_t distance, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i, ++dest)
        *dest = (uintptr_t(dest) - uintptr_t(start) >= distance) ? *(dest - distance) : 0;
    return dest;
}

}  // namespace

uint32_t SZSDecompressor::unpackedSize(const uint8_t* header) { return be32(header + 4); }
uint32_t SZSDecompressor::headerAlignment(const uint8_t* header) { return be32(header + 8); }

// 0x004929F0. The 16-byte header comes first ("Yaz0", the unpacked size big-endian, 8 bytes not read); then groups of
// eight items, each led by a flag byte read from its top bit: a set bit is one byte as it is, a clear one a copy from
// the output already made (two bytes `nnnn dddd dddddddd`: n + 2 bytes from d + 1 back, or with n 0 a third byte +
// 0x12). Any piece may end anywhere: what is half read waits in the context for the next piece. A copy longer than
// what is left fails (-2), or with a forced size is cut to the low 16 bits of what is left; a copy of 0 still copies
// one byte (the original's copy loop runs at least once; a cut copy is never 0, as what is left is under 0x112).
int32_t SZSDecompressor::streamDecomp(StreamContext& context, const uint8_t* src, uint32_t size) {
    if (context.headerSize != 0) {
        int32_t consumed = 0;
        const uint8_t* p = src;
        uint32_t left = size;
        for (;;) {
            const uint8_t h = uint8_t(context.headerSize - 1);
            context.headerSize = h;
            if ((h == 15 && *p != 'Y') || (h == 14 && *p != 'a') || (h == 13 && *p != 'z') ||
                (h == 12 && *p != '0'))
                return -1;
            if (h < 12 && h >= 8)
                context.destCount = int32_t(uint32_t(context.destCount) | (uint32_t(*p) << (h * 8 - 0x40)));
            ++p;
            ++consumed;
            if (--left == 0) {
                if (context.headerSize != 0)
                    break;
            } else if (h != 0) {
                continue;
            }
            if (context.headerSize == 0 && context.forceDestCount > 0 &&
                context.destCount > context.forceDestCount)
                context.destCount = context.forceDestCount;
            break;
        }
        src += consumed;
        size -= uint32_t(consumed);
        if (size == 0)
            return context.headerSize == 0 ? context.destCount : -1;
    }
    int32_t destCount = context.destCount;
    uint8_t step = context.step;
    uint8_t* dest = context.dest;
    uint16_t distance = context.distance;
    uint8_t flagMask = context.flagMask;
    uint8_t flags = context.flags;
    uint8_t packHigh = context.packHigh;
    if (destCount > 0) {
        do {
            if (step == 2) {   // a long copy's length byte
                uint32_t count = uint32_t(*src++) + 0x12;
                --size;
                if (count > uint32_t(destCount)) {
                    if (context.forceDestCount == 0)
                        return -2;
                    count = uint16_t(destCount);
                }
                destCount -= int32_t(count);
                needRoom(dest, count & 1 ? 0x00492BB8 : 0x00492BC8);
                dest = copyBack(dest, context.destStart, distance, count < 1 ? 1 : count);
                step = 0;
            } else if (step == 1) {   // a copy's second byte
                const uint32_t pair = uint32_t(*src++) | (uint32_t(packHigh) << 8);
                --size;
                distance = uint16_t((pair & 0x0FFF) + 1);
                const uint32_t n = (pair & 0xFFFF) >> 12;
                if (n == 0) {
                    step = 2;
                } else {
                    uint32_t count = n + 2;
                    if (count > uint32_t(destCount)) {
                        if (context.forceDestCount == 0)
                            return -2;
                        count = uint16_t(destCount);
                    }
                    destCount -= int32_t(count);
                    needRoom(dest, count & 1 ? 0x00492C6C : 0x00492C7C);
                    dest = copyBack(dest, context.destStart, distance, count < 1 ? 1 : count);
                    step = 0;
                }
            } else {
                if (flagMask == 0) {
                    flags = *src++;
                    flagMask = 0x80;
                    if (--size == 0)
                        break;
                }
                if (flags & flagMask) {
                    needRoom(dest, 0x00492CC0);
                    *dest++ = *src++;
                    --destCount;
                } else {
                    packHigh = *src++;
                    step = 1;
                }
                --size;
                flagMask = uint8_t(flagMask >> 1);
            }
        } while (size != 0 && destCount > 0);
    }
    context.destCount = destCount;
    context.distance = distance;
    context.step = step;
    context.dest = dest;
    context.flagMask = flagMask;
    context.flags = flags;
    context.packHigh = packHigh;
    // Done with more than 0x20 bytes of input left over: the input goes on past the end.
    if (destCount == 0 && context.forceDestCount == 0 && size > 0x20)
        return -1;
    return destCount;
}

// 0x00492D98. The file is opened read-only through the argument's device (the manager's when none), and its first
// work buffer read. A file smaller than the work buffer is unpacked at once (0x00115E38); a larger one piece by piece
// (0x004929F0) as the work buffer is read again. The output goes into the argument's buffer, or into a buffer of the
// unpacked size rounded up to 32 from the argument's second heap (the current heap when none): aligned as the
// argument says, else as the header's third word says, else as the resource's kind (slot +0x14), at least 32, from
// the heap's end when the resource's alignment is negative.
uint8_t* SZSDecompressor::tryDecompFromDevice(const ResourceLoadArg& arg, LoadedResource* resource, uint32_t* size,
                                              uint32_t* allocSize, bool* needDelete) {
    Heap* heap = arg.heap2 ? arg.heap2 : HeapMgr::getCurrentHeap();
    FileHandle handle;
    const FileDevice* opened =
        arg.device ? arg.device->tryOpen(&handle, arg.path, 0, arg.divSize)
                   : FileDeviceMgr::tryOpen(FileDeviceMgr::sInstance, &handle, arg.path, 0, arg.divSize);
    uint8_t* dest = nullptr;
    bool done = false;
    if (opened) {
        uint8_t* work = static_cast<uint8_t*>(workBuffer);
        if (!work)
            work = static_cast<uint8_t*>(allocFromHeap(workSize, heap, -0x20, workSize));
        if (work) {
            uint32_t got = handle.read(work, workSize);
            if (got >= 0x10) {
                uint32_t unpacked = unpackedSize(work);
                const uint32_t wantedAlignment = headerAlignment(work);
                if (unpacked > arg.loadBufferSize && arg.loadBufferSize != 0)
                    unpacked = arg.loadBufferSize;
                const uint32_t rounded = (unpacked + 0x1F) & ~0x1Fu;
                dest = arg.loadBuffer;
                bool own = false;
                if (!dest) {
                    // The original asks the resource's run-time type whether it is sead's DirectResource
                    // (0x0072762C): every LoadedResource is, so only a null resource takes the other way.
                    const int32_t sign = arg.alignment >= 0 ? 1 : -1;
                    int32_t alignment;
                    if (!resource) {
                        alignment = -(sign * 0x20);
                    } else if (arg.loadAlignment != 0) {
                        alignment = arg.loadAlignment <= 0x20 ? 0x20 : arg.loadAlignment;
                    } else {
                        int32_t a = wantedAlignment != 0 ? int32_t(wantedAlignment) : resource->loadAlignment();
                        if (a <= 0x20)
                            a = 0x20;
                        alignment = int32_t(uint32_t(sign) * uint32_t(a));
                    }
                    dest = static_cast<uint8_t*>(allocFromHeap(rounded, heap, alignment, rounded));
                    own = dest != nullptr;
                }
                if (dest) {
                    bool ok;
                    if (got < workSize) {   // the whole file is in the work buffer
                        ok = be32(work) == kYaz0 && rounded >= be32(work + 4) &&
                             int32_t(albw::lz_decompress(dest, work)) >= 0;
                    } else {
                        StreamContext context;
                        context.dest = dest;
                        context.forceDestCount = int32_t(unpacked);
                        context.destStart = dest;
                        ok = false;
                        for (;;) {
                            const int32_t result = streamDecomp(context, work, got);
                            if (result <= 0) {
                                ok = result == 0;
                                break;
                            }
                            got = handle.read(work, workSize);
                            if (got == 0) {
                                ok = true;
                                break;
                            }
                        }
                    }
                    if (ok) {
                        if (!workBuffer)
                            freeBlock(work);   // 0x0058FA08
                        if (size)
                            *size = unpacked;
                        if (allocSize)
                            *allocSize = rounded;
                        if (needDelete)
                            *needDelete = own;
                        done = true;
                    } else if (own) {
                        freeBlock(dest);
                    }
                }
            }
            if (!done && !workBuffer)
                freeBlock(work);
        }
    }
    // The file is closed through the device that opened it. The original then destroys only the handle's disposer
    // part (0x004A1520), so ours clears the handle: its own destructor would try the close again.
    if (handle.originalDevice)
        handle.originalDevice->tryClose(&handle);
    handle.device = nullptr;
    handle.originalDevice = nullptr;
    return done ? dest : nullptr;
}

}  // namespace sead
