#include "game/layout/app_text_searcher.h"

#include <cstring>

#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/layout/layout.h"
#include "game/layout/text_box.h"
#include "game/message/msg_mgr.h"

namespace albw {

namespace {

constexpr int32_t kLeastRoom = 32, kMostRoom = 256;   // characters; 0x001680E8 and 0x001680F0, doubles
constexpr uint32_t kTagRoom = 16;                     // what each tag adds to a text's room

// 0x001680A8: what a box shows whose message is not in its file.
constexpr char16_t kNotFound[] = u"ラベルが見つからないよ！(AppTextSearcher)";

// 0x001680F8: the empty text. FIX (A): the box copies as many characters as its room is (0x00405AA0), so past the
// text's 0 the original's buffer gets the code after it; ours gets zeros. The box's text is empty either way.
constexpr char16_t kEmpty[kMostRoom + 1] = {};

const uint16_t* units(const char16_t* text) { return reinterpret_cast<const uint16_t*>(text); }

uint16_t unitAt(const uint8_t* p, const uint8_t* end, uint32_t reader) {
    if (end - p < 2)   // FIX (A): the original reads on
        originalFaults(reader, "a message's text read past the end of its file");
    uint16_t v;
    std::memcpy(&v, p, 2);
    return v;
}

// The room for a box filled later: three characters for each that fits by the font's default advance and the box's
// line height, and 16 more, from 32 to 256.
int32_t roomFor(const nw::lyt::TextBox& box) {
    if (!box.font)   // FIX (A)
        originalFaults(0x00167F54, "the room of a text box with no font: its slot +0x2C read through null");
    const float advance = float(box.font->getDefaultCharWidths().charWidth);   // slot +0x2C
    const uint32_t rows = uint32_t(albw_f32_to_s32(box.size[1] / box.fontSize[1]));
    const uint32_t columns = uint32_t(albw_f32_to_s32(box.size[0] / advance));
    const int32_t room = int32_t(columns * rows * 3 + 16);
    return room < kLeastRoom ? kLeastRoom : room > kMostRoom ? kMostRoom : room;
}

}  // namespace

// 0x00167E48
void AppTextSearcher::searchText(nw::lyt::TextSearchResult* out, const char* textId, nw::lyt::Layout*,
                                 nw::lyt::TextBox* box, nw::lyt::Layout* setLayout) {
    if (box->userInfo[0] == '@') {
        out->text = units(kEmpty);
        out->textEnd = units(kEmpty) + kMostRoom + 1;
        out->length = out->bufferLength = uint32_t(roomFor(*box));
        return;
    }
    if (!textId || textId[0] == '@')
        return;
    const MsgMgr* const messages = MsgMgr::sInstance;
    if (!messages)
        return;
    const sead::SafeString file(setLayout->name.text(0, 0x0069149C));
    if (!messages->findTexts(file))   // 0x00582328
        return;
    FoundMessage found;
    if (!messages->findMessage(&found, file, sead::SafeString(textId))) {   // 0x005826A4
        found.text = units(kNotFound);
        found.textEnd = found.text + sizeof(kNotFound) / 2;
    }
    out->text = found.text;
    out->textEnd = found.textEnd;
    if (!found.text)   // FIX (A)
        originalFaults(0x00167F28, "a label whose message has no text: read through null");
    const auto* p = reinterpret_cast<const uint8_t*>(found.text);
    const auto* const end = reinterpret_cast<const uint8_t*>(found.textEnd);
    // The characters up to the first 0, which can be inside a tag, and each tag's room.
    uint32_t room = 0;
    while (unitAt(p + 2 * room, end, 0x00167F28))
        if (++room > uint32_t(sead::SafeString::kMaximumLength)) {
            room = 0;
            break;
        }
    ++room;
    while (const uint16_t c = unitAt(p, end, 0x00167FFC)) {
        if (c != 0xE && c != 0xF) {
            p += 2;
            continue;
        }
        p += c == 0xE ? 8 + unitAt(p + 6, end, 0x00168024) : 6;
        room += kTagRoom;
        box->setUserInfo("!");   // 0x003FF924: its text is not laid out as it is built (0x0012F4D4)
    }
    out->bufferLength = room <= 16 ? 16 : room < 32 ? 32 : room < 64 ? 64 : room < 128 ? 128 : 256;
}

}  // namespace albw
