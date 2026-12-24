// Our side of the operations of tests/objects/life_run.py.
#ifndef ALBW_TESTS_OBJECTS_LIFE_OPS_H
#define ALBW_TESTS_OBJECTS_LIFE_OPS_H

#include <string>
#include <vector>

#include "block_image.h"
#include "game/sead/heap.h"
#include "game/sead/list.h"
#include "sound_image.h"

namespace albw {
class Actor;
struct ActorProfile;
struct ActorReaction;
class Shape;
struct Placement;
struct Object00706E20;
}

namespace objtest {

// The object at 0x00706E20 whole, with its table and the actors there.
void actorsImage(BlockImage& img, const albw::Object00706E20& actors);

// A shape at its place, which may be inside another object.
void shapeImage(const BlockImage::Writer& w, const albw::Shape& s);

// Which of the profile's reactions `r` is, as life_run.py's _profile says where a pointer into a profile points.
uint32_t reactionOf(const albw::ActorProfile& p, const albw::ActorReaction* r);

// A list's member (0x10 bytes) of the object at `owner`.
template <class T>
void listMember(BlockImage& img, const BlockImage::Writer& w, const sead::TListMember<T>& n, uint32_t owner) {
    sound_image::listNode(img, w, 0, n);
    w.u32(8, owner);
    w.ptr(0xC, n.list ? static_cast<const void*>(&n.list->startEnd) : nullptr, sound_image::kNodes);
}

// What another module's objects add to every comparison from then on; and the comparison itself.
void alsoImage(void (*write)(BlockImage&));
// An actor another module makes or destroys: from then on in every comparison, or in none.
albw::Actor* madeActor(size_t i);   // the i-th that life_run.py's 'lvmake' has made
void addMade(albw::Actor* actor);
void dropMade(albw::Actor* actor);
std::string lifeState();
// The record 'lvrec' made.
const albw::Placement& lifeRecord();

// Runs `text` when it is one of life_run.py's operations; false when it is not.
bool lifeOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
