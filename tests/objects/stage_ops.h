// Our side of the stage file operations of tests/objects/stage_read.py.
#ifndef ALBW_TESTS_OBJECTS_STAGE_OPS_H
#define ALBW_TESTS_OBJECTS_STAGE_OPS_H

#include <functional>
#include <string>
#include <vector>

#include "block_image.h"
#include "game/sead/heap.h"

namespace albw {
class StageObject;
class StageRails;
struct Object00706E20;
struct Object0070C8E0;
struct Placement;
}  // namespace albw

namespace objtest {

// Runs `text` when it is one of stage_read.py's operations; false when it is not. The files are read with no call added
// to `calls`.
bool stageOp(const std::string& text, std::vector<std::string>& calls, std::string& answer, std::string& blocks,
             std::vector<const sead::Heap*>& heaps);

// A stage object as 'tstage' prints it, with the blocks `more` adds.
std::string stageImage(const albw::StageObject& stage, const std::function<void(BlockImage&)>& more = nullptr);

// All a list of rails holds, and a record in a block of its own with its name.
void railsImage(BlockImage& img, const albw::StageRails& list);
// The places of the rooms, of the map's stage and the older one, in the collision's list named.
void nameRooms(BlockImage& img);
void recordImage(BlockImage& img, uint32_t at, const albw::Placement& p);

// 'trails''s list of rails, and the object 'tstage' gives a stage.
albw::StageRails& stageRails();
albw::Object0070C8E0& stageMap();

// The object 'tactors' puts at 0x00706E20, its queue's records, one cleared as the original's are, and the queue as
// stage_read.py's queue() gives it.
albw::Object00706E20& stageActors();
std::vector<albw::Placement>& stageQueue();
albw::Placement clearedRecord();
void queueImage(BlockImage& img);

// A record as stage_read.py has it, and the bytes of 'tfile''s stage file (null for 'none').
void placementImage(const BlockImage::Writer& w, const albw::Placement& p);
const uint8_t* stageFile();
uint32_t stageFileSize();

}  // namespace objtest

#endif
