// Our side of startup_resload.py's operations (the resource root's load and the factory loader), run from
// startup_cli.cpp.
#ifndef ALBW_TESTS_OBJECTS_RESLOAD_OPS_H
#define ALBW_TESTS_OBJECTS_RESLOAD_OPS_H

#include <cstdint>
#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace sead {
class LoadedResource;
}

namespace albw {
class ArchiveRecord;
namespace display {
struct H3dResource;
}
}  // namespace albw

namespace objtest {

class BlockImage;

// Runs the operation `text` when it is one of startup_resload.py's: returns true, with its answer and the blocks it
// made (block_image.h's line, empty when it made none).
bool resloadOp(const std::string& text, std::string& answer, std::string& blocks);
// The same for startup_neighbor.py's (neighbor_ops.h), with the heaps whose trees the state lists (the first root heap).
bool neighborOp(const std::string& text, sead::Heap* root, std::string& answer, std::string& blocks,
                std::vector<const sead::Heap*>& heaps);
// The original's address of a boot record the test made (startup_resload.py's REC), or 0 for anything else.
uint32_t resloadRecordAddress(const void* record);
// The last .bch file made, prepared; null when the last one made was something else.
const albw::display::H3dResource* lastBchFile();
// A file the resource root's load read, with all its loader made of it, written into `image`; nothing for null.
void writeLoadedFile(BlockImage& image, const sead::LoadedResource* r);
// The RomFS as the game's file devices reach it (game/sdk/rom_fs.h): the dump's (ALBW_DUMP, src/platform/fs/rom_host.h)
// when there is one, each call logged in `calls` as tests/objects/startup_romfs.py logs the original's, with the answers
// 'rq' queues; none set without a dump.
void installTestRom(std::vector<std::string>* calls);
// The RomFS's k-th read from now on takes `ns` nanoseconds of virtual time, for the thread that reads (read_ahead.py).
void slowRead(int32_t k, int64_t ns);
// An archive's record as startup_neighbor.py's _words gives it.
std::string archiveRecordWords(const albw::ArchiveRecord* record);

}  // namespace objtest

#endif
