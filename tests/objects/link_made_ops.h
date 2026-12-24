// Our side of the operation of tests/objects/link_made_read.py.
#ifndef ALBW_TESTS_OBJECTS_LINK_MADE_OPS_H
#define ALBW_TESTS_OBJECTS_LINK_MADE_OPS_H

#include <string>
#include <vector>

#include "block_image.h"

namespace albw {
struct ActorShadow;
}
namespace albw::player {
class Player;
}
namespace albw::display {
class Shadow;
}

namespace objtest {

// Runs `text` when it is link_made_read.py's operation; false when it is not.
bool linkMadeOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

// Link, when he is there ('lk make', 'lk alone').
albw::player::Player* linkMade();
// All there is of him, as 'lk' compares it; which of the shadows' two lists one is in, and where from the front.
void linkMadeState(std::string& blocks, std::vector<const sead::Heap*>& heaps);
// An actor's shadow and what draws it; `actor` is what stands for its actor's address.
void shadowImage(BlockImage& img, const albw::ActorShadow& shadow, uint32_t actor);
std::string shadowPlace(const albw::display::Shadow* shadow);
// What has been asked of what it answers, which its next comparison tells; and that comparison: `answer`, then all link_made_read.py
// compares.
std::string& linkMadeLog();
void linkMadeAnswered(std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

// What Link has past what every actor with a place has, written at `w`, and each part of his.
void linkImage(BlockImage& img, const BlockImage::Writer& w, const albw::player::Player& player);

}  // namespace objtest

#endif
