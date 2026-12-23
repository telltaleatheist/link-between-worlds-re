// What a model file's own command lists set and draw, told to our renderer when the game takes the file in (docs/draw-record.md, "The lists in
// the model files"). They are read once, as the file is; when its parts move, the same is told again at the new places.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace albw_gfx {
namespace record {

class FileLists;

// Null for a file that can't be read.
std::shared_ptr<const FileLists> read_file_lists(const uint8_t* file, size_t size);

// Where the file's parts are: the lists by the address the game calls them at, the data and its extension by the one the GPU finds them at.
struct FilePlaces {
    uint32_t lists = 0, data = 0, data_ext = 0;
};
// Every list of the file, at its place. One that isn't known is told of nowhere, so a call of it counts in Frame::lists_not_told.
void tell_file_lists(const FileLists& lists, const FilePlaces& places);

// Every list of the file: where it is in the lists' part, and why it isn't told, null for one that is.
std::vector<std::pair<uint32_t, const char*>> places_of(const FileLists& lists);

}  // namespace record
}  // namespace albw_gfx
