// For the test programs that build the setup kit's 3DS reader alone: the one function it calls in the kit's files.cpp, which
// would bring the kit's whole install code (C++20) with it. The same rule as the kit's: setup_tests.cpp compares them.
#include <cctype>
#include <string>

namespace rekit {

bool windows_device_name(const std::string& part) {
    std::string stem = part.substr(0, part.find('.'));
    while (!stem.empty() && stem.back() == ' ') stem.pop_back();
    for (char& c : stem) c = (char)std::toupper((unsigned char)c);
    for (const char* n : {"CON", "PRN", "AUX", "NUL", "CONIN$", "CONOUT$"})
        if (stem == n) return true;
    if (stem.compare(0, 3, "COM") != 0 && stem.compare(0, 3, "LPT") != 0) return false;
    const std::string n = stem.substr(3);
    return (n.size() == 1 && n[0] >= '0' && n[0] <= '9') || n == "\xc2\xb9" || n == "\xc2\xb2" || n == "\xc2\xb3";
}

}  // namespace rekit
