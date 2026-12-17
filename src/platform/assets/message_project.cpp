#include "message_project.h"

#include <cstring>

namespace albw_assets {

static uint32_t le32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint16_t le16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }

bool msbp_read_colors(const uint8_t* data, size_t size, std::vector<MsgColor>* out, std::string* why) {
    out->clear();
    if (size < 0x20 || memcmp(data, "MsgPrjBn", 8) != 0) { *why = "not a message project file"; return false; }
    if (data[8] != 0xFF || data[9] != 0xFE) { *why = "a message project file that is not little-endian"; return false; }
    const uint32_t sections = le16(data + 0x0E);
    size_t pos = 0x20;
    for (uint32_t s = 0; s < sections; s++) {
        if (pos > size || size - pos < 16) { *why = "a message project file cut short inside its sections"; return false; }
        const uint32_t body = le32(data + pos + 4);
        if (body > size - pos - 16) { *why = "a message project section runs past the end of the file"; return false; }
        if (memcmp(data + pos, "CLR1", 4) == 0) {
            if (body < 4) { *why = "the color section has no count"; return false; }
            const uint32_t count = le32(data + pos + 16);
            if (count > (body - 4) / 4) { *why = "the color section holds fewer colors than it says"; return false; }
            for (uint32_t i = 0; i < count; i++) {
                const uint8_t* c = data + pos + 16 + 4 + (size_t)i * 4;
                MsgColor mc;
                mc.r = c[0]; mc.g = c[1]; mc.b = c[2]; mc.a = c[3];
                out->push_back(mc);
            }
            return true;
        }
        pos += 16 + body;
        pos = (pos + 15) & ~(size_t)15;
    }
    *why = "the message project file has no color section";
    return false;
}

}  // namespace albw_assets
