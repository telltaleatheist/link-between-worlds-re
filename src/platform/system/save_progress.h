// What a save slot says about the player's progress, for matching Shadow Links (docs/saves.md, "What a slot holds"). The layout was read from
// the game's code (the new-game fill 0x001DF478, the loader into live state 0x002554A0, the sword getter 0x00537B38); every field the reader takes
// is listed there with its address and what is not checked. The bytes come from a `Save_N.bin` the player's own game wrote: hostile input, so every
// byte is range-checked and anything out of range reads as "nothing owned" rather than failing.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "shadow_links.h"

namespace albw_system {

constexpr size_t kSlotSize = 0x1604;          // a Save_N.bin
constexpr size_t kSlotPart1Crc = 0xDFC;       // CRC-32 of bytes 0 to 0xDFB
constexpr size_t kPlayerBlock = 0xC0;         // the 0x1A0-byte player block inside a slot
constexpr int kItemCount = 45;                // items a block holds, one byte each from block+8

enum class SlotStatus { Ok, WrongSize, BadChecksum };

// CRC-32 (polynomial 0xEDB88320, start and end inverted: the game's 0x004A143C).
uint32_t save_crc32(const uint8_t* data, size_t n);

// Reads Progress from one slot's bytes. Ok fills *out; any other status leaves it a fresh game's (3 hearts, nothing owned). `check_crc`
// false skips the checksum (a slot made by a test).
SlotStatus read_slot_progress(const uint8_t* slot, size_t n, Progress* out, bool check_crc = true);

// Progress from the player block alone (block = slot + 0xC0, at least 0x1A0 bytes): never fails.
Progress progress_from_block(const uint8_t* block);

// A source for ShadowLinks::set_progress_source: `fetch` returns the current slot's bytes (false when there are none); a missing or damaged
// slot gives a fresh game's progress.
std::function<Progress()> make_progress_source(std::function<bool(std::vector<uint8_t>*)> fetch);

}  // namespace albw_system
