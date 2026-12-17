// sead's string constants.
#include "game/sead/safe_string.h"

namespace sead {

namespace {
const char kEmptyStringChars[1] = {'\0'};   // 0x005CB814
}  // namespace

const char SafeString::cNullChar[1] = {'\0'};
const SafeString SafeString::cEmptyString(kEmptyStringChars);

}  // namespace sead
