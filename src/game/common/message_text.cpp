// How a message is written out letter by letter (MessageText, message_window.h; docs/first-scene.md, "The message
// itself"), decompiled by hand.
#include <cstdio>
#include <cstring>
#include <iterator>

#include "game/app/streetpass.h"
#include "game/common/message_window.h"
#include "game/common/not_ported.h"
#include "game/message/lms.h"
#include "game/sound/sound_system.h"

namespace albw {

namespace {

constexpr uint16_t kNewLine = 0xA, kTagStart = 0xE, kTagEnd = 0xF;

// One step along a message: the tag at `p` (its first character), or null for a plain character, and what comes after. A
// tag is 0x0E with a group, a number, the bytes of its parameters and those; 0x0F with a group and a number.
struct Step {
    const uint16_t* tag;
    const uint16_t* next;
};

const uint16_t* bytesOn(const uint16_t* p, std::ptrdiff_t n) {
    return reinterpret_cast<const uint16_t*>(reinterpret_cast<const uint8_t*>(p) + n);
}

std::ptrdiff_t bytesBetween(const uint16_t* from, const uint16_t* to) {
    return reinterpret_cast<const uint8_t*>(to) - reinterpret_cast<const uint8_t*>(from);
}

Step stepFrom(const uint16_t* p) {
    if (*p == kTagStart)
        return {p, bytesOn(p, 8 + p[3])};
    if (*p == kTagEnd)
        return {p, p + 3};
    return {nullptr, p + 1};
}

// Whether the text goes on at `p`. FIX (A): one that fills its room with no 0 after it stops; the original, at `reader`, reads
// on in whatever is behind it.
bool goesOn(const MessageText& t, const uint16_t* p, uint32_t reader) {
    if (bytesBetween(t.buffer, p) >= t.bytes)
        originalFaults(reader, "a text that fills its room: read on past it");
    return *p != 0;
}

// The bytes the first `lines` lines of the text take, their newlines counted. Inlined in 0x001788EC and 0x00178B5C.
uint32_t bytesOfLines(const MessageText& t, uint16_t lines, uint32_t reader) {
    const uint16_t* const text = t.text;
    const uint16_t* p = text;
    while (goesOn(t, p, reader)) {
        const Step s = stepFrom(p);
        if (!s.tag && *p == kNewLine)
            --lines;
        p = s.next;
        if (lines == 0)
            break;
    }
    return uint16_t(bytesBetween(text, p));
}

// Whether a tag that `is` one is in the first `lines` lines of the text, no further than `bytes`.
template <class F>
bool anyTag(const MessageText& t, uint32_t bytes, uint32_t lines, uint32_t reader, F is) {
    const uint16_t* const text = t.text;
    uint16_t line = 0;
    for (const uint16_t* p = text; goesOn(t, p, reader);) {
        if (*p == kNewLine && ++line >= lines)
            return false;
        if (std::ptrdiff_t(bytes) < bytesBetween(text, p))
            return false;
        const Step s = stepFrom(p);
        if (s.tag && is(s.tag))
            return true;
        p = s.next;
    }
    return false;
}

// 0x0042A064: whether the lines shown have letters larger than usual: a size (group 0, number 2) above 100.
bool hasLargeText(const MessageText& t, uint32_t bytes, uint32_t lines) {
    return anyTag(t, bytes, lines, 0x0042A074, [](const uint16_t* tag) { return tag[1] == 0 && tag[2] == 2 && tag[4] > 100; });
}

// The sound of a letter or of a page's end: only a window with a name plate has them.
void talkSound(const MessageText& text, const char* name) {
    if (text.m41)
        sound::SoundSystem::startTalk(sound::SoundSystem::sInstance, sead::SafeString(name));   // 0x0025B8E0
}
const char kLetterSound[] = "SE_S_TALK_CHAR";
const char kPageSound[] = "SE_S_TALK_CHAR_END";

}  // namespace

// 0x001788DC
bool MessageText::begin(const FoundMessage& message) {
    found = message;
    return start();
}

// 0x001788EC. FIX (A): a choice longer than its room stops; the original writes on past it.
bool MessageText::start() {
    m24 = 4;
    m26 = 0;
    m28[0] = m28[1] = 0;
    m2F = 0;
    m06 = 0;
    m2C = 0;
    m38 = 0;
    lines = 0;
    m3E = m3F = m40 = 0;
    m2B = 0;
    m2D = 0;
    text = buffer;
    if (inner == 1) {
        if (found.length > int32_t(bytes))
            originalFaults(0x00178954, "a choice longer than the room for its text: written on past it");
        if (found.length != 0)
            std::memcpy(buffer, found.text, size_t(found.length));   // 0x0010E3C4
        m20 = m06 = uint16_t(found.length);
    }
    readTags();
    m36 = m38;
    if (found.length <= 0) {
        m28[0] = 1;
        return false;
    }
    if (inner != 1)
        nextPiece(0);
    m28[2] = 1;
    m30 = uint16_t(bytesOfLines(*this, maxLines, 0x001789BC));
    m3F = anyTag(*this, m30, maxLines, 0x00178A30, [](const uint16_t* tag) { return tag[1] == 1 && tag[2] == 14; });
    if (m3F)
        place = m30 / 2;
    return hasLargeText(*this, m30, maxLines);
}

// 0x00178F40
void MessageText::readTags() {
    const uint16_t* p = inner == 1 ? text : found.text;
    if (!p)   // FIX (A)
        originalFaults(0x00178F5C, "a message with no text read");
    while (*p != 0) {
        if (inner == 1 && bytesBetween(buffer, p) >= m20)
            return;
        const Step s = stepFrom(p);
        p = s.next;
        if (!s.tag)
            continue;
        if (s.tag[1] == 2 && inner == 1)
            notPorted(0x0017988C);   // a word or a button's sign in a choice
        if (s.tag[1] != 1)
            continue;
        const uint8_t* const parameters = reinterpret_cast<const uint8_t*>(s.tag + 4);
        switch (s.tag[2]) {
        case 6: {   // the choices: the messages after this one in its file
            const int32_t count = parameters[0];
            for (int32_t i = 0; i < count; ++i) {
                if (!found.file)   // FIX (A)
                    originalFaults(0x0058288C, "a message with choices that is in no file");
                FoundMessage choice;
                choice.file = found.file;
                choice.index = found.index + 1 + i;
                choice.length = found.file->textLength(choice.index);                                  // 0x00582888
                choice.text = reinterpret_cast<const uint16_t*>(found.file->text(choice.index));   // 0x00582858
                if (i >= texts.ptrNum)   // FIX (A)
                    originalFaults(0x001788E4, "a message with more choices than the four there is room for");
                MessageText& one = *static_cast<MessageText*>(texts.ptrs[i]);
                one.begin(choice);
                if (i < count - 1)   // cancelling gives the last
                    one.m40 = 1;
            }
            m2F = uint8_t(count);
            break;
        }
        case 7:   // how long it stays before it goes on by itself
            m38 = uint16_t(parameters[0] + (parameters[1] << 8));
            break;
        case 15:
            m3E = 1;
            break;
        case 16:
            m40 = 1;
            break;
        default:
            break;
        }
    }
}

// 0x001787B4. FIX (A): a first piece with no newline to cut it at, and one longer than the room left, stop.
void MessageText::nextPiece(uint32_t offset) {
    if (int32_t(m06) >= found.length) {
        if (m20 == 0)
            m28[0] = 1;
        return;
    }
    uint8_t* const to = reinterpret_cast<uint8_t*>(const_cast<uint16_t*>(text)) + offset;
    if (offset > bytes)
        originalFaults(0x001787F8, "a piece of a message put past the room for its text");
    std::memset(to, 0, bytes - offset);   // 0x001164F4
    const uint32_t from = m06;
    uint32_t n = uint32_t(found.length) - from;
    if (int32_t(n) >= 0x200 && inner != 1) {
        n = bytes > offset + 0x200 ? 0x200 : bytes > offset + 0x100 ? 0x100 : 0x80;
        for (uint32_t at = from + n; from <= at; at -= 2) {
            if (found.text[at / 2] == kNewLine) {
                n = at - from + 2;
                break;
            }
            if (at == 0)
                originalFaults(0x00178858, "a message's first piece with no newline in it: read on before its start");
        }
    }
    if (n > bytes - offset)
        originalFaults(0x001788C0, "a piece of a message longer than the room for its text");
    std::memcpy(to, bytesOn(found.text, from), n);   // 0x0010E3C4
    m06 = uint16_t(from + n);
    m20 = uint16_t(n + offset);
    place = 0;
    idAfter = 0;
    applyTags();
}

// 0x00178DB0. FIX (A): a tag that is all there is of the text goes round for ever, and one that runs past the text's end is
// cut with a length below 0; both stop.
void MessageText::applyTags() {
    for (uint16_t* p = const_cast<uint16_t*>(text); *p != 0 && bytesBetween(buffer, p) < bytes;) {
        const Step s = stepFrom(p);
        const uint16_t* next = s.next;
        if (s.tag && s.tag[1] == 2)
            notPorted(0x0017988C);   // a word or a button's sign put in its place
        if (s.tag && s.tag[1] == 1) {
            const uint16_t number = s.tag[2];
            const bool kept = number == 5 || number == 6 || number == 8 || (number >= 12 && number <= 14) || number == 17;
            if (!kept && inner != 1 && next != p) {   // cut out of the text
                const int32_t at = int32_t(bytesBetween(buffer, p)), size = int32_t(bytesBetween(p, next));
                const int32_t left = int32_t(m20) - at - size;
                if (int32_t(m20) == at || int32_t(m20) == size) {
                    m20 = 0;
                    putFor(number, p, p);
                    originalFaults(0x00178ED8, "a tag that is all of a message's text: read again for ever");
                }
                if (left < 0)
                    originalFaults(0x0010E4CC, "a tag that runs past its message's end cut out of it");
                if (left != 0) {
                    std::memmove(p, next, size_t(left));   // 0x0010E74C
                    std::memset(reinterpret_cast<uint8_t*>(p) + left, 0, size_t(size));
                    m20 = uint16_t(m20 - size);
                    next = p;
                }
            }
            next = putFor(number, p, const_cast<uint16_t*>(next));
        }
        p = const_cast<uint16_t*>(next);
    }
}

// 0x00179104: the text from `from` to `to` taken out; where the text goes on. FIX (A): one that runs past the text's end stops.
uint16_t* MessageText::cut(uint16_t* from, uint16_t* to) {
    if (inner == 1 || from == to)
        return to;
    const int32_t at = int32_t(bytesBetween(buffer, from)), size = int32_t(bytesBetween(from, to));
    if (int32_t(m20) == at || int32_t(m20) == size) {
        m20 = 0;
        return from;
    }
    const int32_t left = int32_t(m20) - at - size;
    if (left == 0)
        return to;
    if (left < 0)
        originalFaults(0x0010E4CC, "a number's tag that runs past its message's end");
    std::memmove(from, to, size_t(left));   // 0x0010E74C
    std::memset(reinterpret_cast<uint8_t*>(from) + left, 0, size_t(size));
    m20 = uint16_t(m20 - size);
    return from;
}

// 0x00178AE8: `size` bytes of `words` put in at `at`, what is there moved on; where they end. FIX (A): a text that grows past
// its room stops; the original writes on.
uint16_t* MessageText::put(uint16_t* at, const uint16_t* words, uint32_t size) {
    if (size == 0)
        return at;
    const int32_t left = int32_t(m20) - int32_t(bytesBetween(text, at));
    uint8_t* const end = reinterpret_cast<uint8_t*>(at) + size;
    if (bytesBetween(buffer, at) + std::ptrdiff_t(size) + (left > 0 ? left : 0) > bytes)
        originalFaults(0x00178B2C, "a word put in a message past the room for its text");
    if (left > 0)
        std::memmove(end, at, size_t(left));   // 0x0010E74C
    std::memcpy(at, words, size);   // 0x0010E3C4
    m20 = uint16_t(m20 + size);
    return reinterpret_cast<uint16_t*>(end);
}

// 0x001794DC. The caller's numbers are 16 bits with a sign: 65535 is written as -1.
uint16_t* MessageText::putNumber(uint16_t* at, uint8_t digits, int32_t value, uint8_t which) {
    if (value < 0) {
        if (which >= std::size(m60))   // FIX (A)
            originalFaults(0x00179500, "a number past the four a message is given");
        value = int16_t(m60[which]);
    }
    char ascii[16];
    const int n = digits >= 2 && digits <= 5 ? std::snprintf(ascii, sizeof ascii, "%0*d", int(digits), int(value))   // 0x004994FC
                                             : std::snprintf(ascii, sizeof ascii, "%d", int(value));
    uint16_t words[16];
    for (int i = 0; i < n; ++i)
        words[i] = uint16_t(ascii[i]);
    return put(at, words, uint32_t(2 * n));
}

// 0x00179BC4: what a tag of group 1 stands for put where it was, `tag` to `next`; where the text goes on. A number is the
// only one ported: the others stop where they would put something, and put nothing when the StreetPass play is asked with none
// there, or for an empty name.
uint16_t* MessageText::putFor(uint16_t number, uint16_t* tag, uint16_t* next) {
    const bool play = StreetPassMgr::sPlay != nullptr;
    switch (number) {
    case 0: notPorted(0x00584084);   // the player's name
    case 1: notPorted(0x00179DA0);   // a text the engine keeps
    case 2: if (play) notPorted(0x005847EC); break;
    case 3: if (play) notPorted(0x005847C0); break;
    case 4: if (int32_t(m70) > 0) notPorted(0x0017A040); break;   // a text the caller gives
    case 5: {   // a number, the tag's own or one the caller gives, and a word that goes with it
        const uint8_t* const p = reinterpret_cast<const uint8_t*>(tag + 4);
        const uint8_t digits = p[0], which = p[1], word = p[4];
        const int32_t value = int16_t(p[2] + (p[3] << 8));
        next = putNumber(cut(tag, next), digits, value, which);
        if (value < 0 && word != 0)
            notPorted(0x0017919C);   // 0x00179190, past its test for none
        break;
    }
    case 9: if (play) notPorted(0x00584438); break;
    case 10: if (play) notPorted(0x005847DC); break;
    case 11: if (play) notPorted(0x005844EC); break;
    default: break;
    }
    return next;
}

// 0x0017A190
void MessageText::write() {
    if (!text)
        return;
    if (m28[0]) {
        if (m36 != 0)
            --m36;
        return;
    }
    if (place == 0)
        m2B = 0;
    if (id != 0) {
        if (--id == 0)
            ++idAfter;
        return;
    }
    if (m2B || m28[1]) {
        if (m38 != 0) {
            if (--m36 != 0)
                return;
            if (m28[1]) {
                m28[0] = 1;
                return;
            }
            if (m28[2])
                notPorted(0x00179664);   // the next page, by itself
        } else if (m28[1]) {
            m28[0] = 1;
        }
        return;
    }
    const uint32_t at = 2u * place;
    if (m30 <= at + 2) {   // the page's last letter: whether there is another line after it
        bool more = false;
        for (uint32_t i = place; 2 * i < m20; ++i)
            more = more || text[i] == kNewLine;
        if (more) {
            m2B = 1;
            talkSound(*this, kPageSound);
        }
    }
    if (m24 <= m26) {
        m26 = 0;
        if (m20 > at) {
            const uint16_t* const p = text + place;
            const Step s = stepFrom(p);
            place = uint16_t(place + (s.next - p));
            if (!s.tag && !m2D && *p != ' ' && *p != 0x3000 && *p != kNewLine && *p != '\t')
                m2D = 1;
            if (m2D)
                talkSound(*this, kLetterSound);
        } else {
            if (int32_t(m06) < found.length)
                m2B = 1;
            else
                m28[m3F ? 1 : 0] = 1;
            if (!m3F)
                talkSound(*this, kPageSound);
        }
    }
    ++m26;
}

// 0x00178B5C, which 0x00178B54 runs on into
bool MessageText::hurry() {
    if (!m28[2])
        return false;
    if (m38 == 0) {
        const uint32_t page = bytesOfLines(*this, maxLines, 0x00178B8C);
        place = uint16_t(page / 2);
        const bool last = m20 <= page && found.length <= int32_t(m06);
        if (last)
            m28[0] = 1;
        else
            m2B = 1;
        talkSound(*this, kPageSound);
        if (last)
            return false;
        if (id != 0) {
            id = 0;
            ++idAfter;
        }
    }
    return hasLargeText(*this, 2u * place, maxLines);
}

// 0x00524708
uint16_t MessageText::shown() const {
    if (m3F)
        return place;
    int32_t n = place;
    if (int16_t(n - 1) < 0)
        return place;
    while (n > 0 && text[n - 1] == kNewLine)
        --n;
    return uint16_t(n);
}

// 0x005246D8
bool MessageText::pageFull() const { return m38 == 0 && m2B && place != 0; }

}  // namespace albw
