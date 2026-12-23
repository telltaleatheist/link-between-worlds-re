// Our side of the operation of tests/objects/link_body_read.py.
#ifndef ALBW_TESTS_OBJECTS_LINK_BODY_OPS_H
#define ALBW_TESTS_OBJECTS_LINK_BODY_OPS_H

#include <string>
#include <vector>

#include "block_image.h"
#include "game/sead/heap.h"

namespace albw {
class LinkModel;
namespace display {
class ModelAnimator;
class ModelInstance;
}  // namespace display
}  // namespace albw

namespace objtest {

// link_motion_read.py's made-up state machine and effects: where one that is in no heap is.
constexpr uint32_t kLinkMachine = 0x203F0800, kLinkEffects = 0x203F0B00;

// The one made last, and all there is of it.
albw::LinkModel* linkBody();
void linkBodyState(std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);
// Where the 3DS has an instance; 0 for none.
uint32_t instance3(const albw::display::ModelInstance* instance);
// An instance as `link`, or something of Link's, has it, with its joints, bits and materials' states, and what is asked as its joints
// are placed: `link`'s, or `call` at `callAt`; an animator whole. "-" for none.
std::string instanceText(const albw::LinkModel& link, const albw::display::ModelInstance* instance, const void* call = nullptr, uint32_t callAt = 0);
std::string animatorText(const albw::display::ModelAnimator* animator);
// Link's drawn model, every byte of it.
void linkModelImage(BlockImage& image, const albw::LinkModel& model);

// Runs `text` when it is link_body_read.py's operation; false when it is not.
bool linkBodyOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
