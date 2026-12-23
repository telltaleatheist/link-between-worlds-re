// Our side of startup_byaml.py's operations (the game's BYAML reader and Mapdata's read), run from startup_cli.cpp.
#ifndef ALBW_TESTS_OBJECTS_BYAML_OPS_H
#define ALBW_TESTS_OBJECTS_BYAML_OPS_H

#include <cstdint>
#include <string>

namespace sead {
class Heap;
}

namespace objtest {

// Runs the operation `text` when it is one of startup_byaml.py's: returns true, with its answer. `root` is the first
// root heap, current while Mapdata is read.
bool byamlOp(const std::string& text, std::string& answer, sead::Heap* root);
// 'mbuf's bytes at an offset (hex), or null for "n".
const uint8_t* byamlBytes(const std::string& word);
uint32_t byamlBytesFrom(const std::string& word);   // from there to the buffer's end

}  // namespace objtest

#endif
