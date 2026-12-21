// What the tests write for sead's FixedStrTreeMap (src/game/sead/str_tree_map.h) that the game's code does not hold:
// the vtable word of a map's node in use. Each map's nodes have their own vtable on the 3DS; ours share one class.
#ifndef ALBW_TESTS_OBJECTS_STR_TREE_IMAGE_H
#define ALBW_TESTS_OBJECTS_STR_TREE_IMAGE_H

#include <cstdint>

#include "game/layout/resource_accessor.h"
#include "game/message/msg_mgr.h"

namespace objtest {

template <class Map>
struct StrTreeNodeVtable;

template <>
struct StrTreeNodeVtable<albw::FlowEntries> {   // the message manager's flow chart entries
    static constexpr uint32_t kWord = 0x006F4F5C;
};
template <>
struct StrTreeNodeVtable<albw::MessageTexts> {   // the message manager's message files
    static constexpr uint32_t kWord = 0x006F4F48;
};
template <>
struct StrTreeNodeVtable<nw::lyt::LayoutResourceAccessor::Textures> {   // a layout archive's textures
    static constexpr uint32_t kWord = 0x006F4F84;
};

}  // namespace objtest

#endif
