// The StreetPass mailbox, served by us (decision #806): the game's own StreetPass code reads received Shadow Links as
// messages from a message box on the console's StreetPass service (cecd:u, docs/streetpass.md). There is no service on a PC,
// so this module is the box: a persisted queue of messages in the exact layout the game parses, answers for the read, the
// delete and the send, and a builder that makes a message body the game's own checks accept (0x00560A68). It decides nothing
// about who arrives or when. The game reaches it through streetpass_service.h.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "../fs/save_store.h"

namespace albw_system {

constexpr size_t kBodySize = 0x3C;       // a Shadow Link's body: the only size the receive step accepts (0x001526B4)
constexpr size_t kHeaderSize = 0x70;     // the message header the game copies whole (0x003D1EC8)
constexpr size_t kFooterSize = 0x20;     // the trailing block counted in the message's total size (0x003D1EB8)
constexpr size_t kMessageSize = kHeaderSize + kBodySize + kFooterSize;
constexpr uint16_t kMessageMagic = 0x6060;
constexpr uint16_t kBodyVersion = 3;     // the u16 at body +0x34 (0x00560A70 to 0x00560A80)
constexpr size_t kNameUnits = 10;        // most name characters the check keeps (an 11-unit buffer, 0x00560B9C)
constexpr int kMaxItemIndex = 11;        // 0x004F01F4 accepts 0 to 11
constexpr size_t kBoxCapacity = 20;      // most messages the saved file holds (our own limit; the game's ring is not settled)
constexpr size_t kSavedSize = 16 + kBoxCapacity * (8 + kBodySize) + 4;
constexpr int kMaxChallenges = 50;       // bits 26 to 31 are at most 0x32 (0x00560B70)

// The fields of a Shadow Link as the packed word at body +0 carries them (docs/streetpass.md; the validator's ranges are read
// from the code, what each means in play is not confirmed).
struct ShadowLinkFields {
    int hearts = 3;          // bits 0-4: 3 to 20
    int part_a = 0;          // bits 7-8: 0 to 2
    int part_b = 0;          // bits 9-10: 0 to 2
    int mode_a = 1;          // bits 11-12: 0 to 2; 1 means the first item is not checked
    int mode_b = 1;          // bits 13-14: 0 to 2; 1 means the second item is not checked
    int item_a = 0;          // bits 15-19: below 29; below 12 unless mode_a is 1 or the item is 0
    int item_b = 0;          // bits 20-24: the same, with mode_b
    int challenges = 0;      // bits 26-31: 0 to 50
    std::u16string name;     // 1 to 10 UTF-16 units
};

enum class AddStatus { Ok, BadHearts, BadPart, BadMode, BadItem, BadChallenges, BadName, Full, SaveFailed };
const char* add_status_text(AddStatus s);

// The result of the game's check of a body (0x00560A68): 0 good, 1 not a valid record, 2 refused (a flagged record or a name
// the filter rejects).
enum class BodyCheck { Ok = 0, Invalid = 1, Rejected = 2 };

// A port of 0x00560A68 and 0x00560AB8. With `filter_name` false the name filter (0x00539210, not examined) is skipped, as the
// original does when its second argument is 0; with it true a name must pass our own conservative check (name_ok).
BodyCheck check_body(const uint8_t* body, size_t n, bool filter_name);
// Our own name check: 1 to 10 units, letters, digits, space, and a few marks; nothing else.
bool name_ok(const std::u16string& name);

// Builds the 60 bytes for these fields, or the reason it cannot.
AddStatus build_body(const ShadowLinkFields& f, std::array<uint8_t, kBodySize>* out);
// Builds the whole message (header, body, footer) as the game's parser expects (0x003D1E48).
std::vector<uint8_t> build_message(const std::array<uint8_t, kBodySize>& body);
// A port of the game's parse checks of a message buffer (0x003D1E48): the size, the magic, the sizes in the header. On success
// the body is at *body_offset with *body_size bytes.
bool check_message(const uint8_t* buf, size_t n, size_t* body_offset, size_t* body_size);

// What the box answers when a message is not there, and when the buffer is too small (the game's own code for it).
constexpr uint32_t kResultOk = 0;
constexpr uint32_t kResultNoMessage = 0xC8A10BF0;     // 0x004C5E28: the code the game takes as "nothing to read"
constexpr uint32_t kResultBadSize = 0xE0E10BFD;       // 0x003CF114, 0x003D1EE8: a size the layer refuses
constexpr uint32_t kResultUnsupported = 0xD900182F;   // our choice for a command the box does not answer
constexpr uint32_t kCommandRead = 0x00030104;         // the request's first word (0x003D1370)

struct IpcReply {
    uint32_t result = kResultOk;
    uint32_t bytes = 0;       // the byte count of the message written
};

class StreetPassBox {
public:
    explicit StreetPassBox(size_t max_pending = kBoxCapacity) : max_pending_(max_pending > kBoxCapacity ? kBoxCapacity : max_pending) {}

    // Binds the store (already open, in the per-user saves folder) and reads the saved queue. A missing file is an empty box;
    // a file the store set aside as damaged is also an empty box. Any other failure of the store is returned.
    albw_fs::SaveStatus load(albw_fs::SaveStore* store);

    // Queues a Shadow Link: builds its body, refuses fields the game's check would refuse, and saves. The id is the one the game
    // will list and read it by.
    AddStatus add_shadow_link(const ShadowLinkFields& f, uint64_t* id = nullptr);
    // Queues an already built body (it must pass check_body). Used by tests and by tools.
    AddStatus add_body(const std::array<uint8_t, kBodySize>& body, uint64_t* id = nullptr);

    size_t count() const { return messages_.size(); }
    size_t max_pending() const { return max_pending_; }
    // The ids in arrival order, oldest first.
    std::vector<uint64_t> list_ids() const;
    // The message as the game reads it. False when there is no such message.
    bool read_message(uint64_t id, std::vector<uint8_t>* out) const;
    // The game's delete. False when there is no such message.
    bool remove(uint64_t id);
    // The whole box emptied (a save made anew). The saved file and its backup are kept first, as "StreetPass.bin.old<N>",
    // never overwritten (save_store.h). When that or the delete cannot be done, the box and its file stay as they were.
    albw_fs::SaveStatus clear();
    // Whether load() bound it to its file.
    bool loaded() const { return loaded_; }

    // The read command as the game sends it (0x003D135C): request words as the wrapper stores them
    //   [0] 0x00030104  [1] the box   [2] low byte: which box (0 is the received one)  [3] info size  [4] out size
    //   [5] (info size << 4) | 0xA  [6] info pointer  [7] (out size << 4) | 0xC  [8] out pointer
    // The info buffer holds the message id in its first 8 bytes (little-endian); out_buf receives the message.
    IpcReply ipc_read(const uint32_t request[9], const uint8_t* info, uint8_t* out_buf) const;

    // The game's send: the message is accepted and dropped. The count of messages dropped is kept for tests.
    albw_fs::SaveStatus send(const uint8_t* msg, size_t n);
    uint64_t dropped() const { return dropped_; }

    bool dirty() const { return dirty_; }
    albw_fs::SaveStatus flush();
    albw_fs::SaveStatus last_save_status() const { return last_save_; }

    static const char* file_name();
    static bool saved_file_ok(const std::string& name, const uint8_t* data, size_t n);

private:
    struct Message { uint64_t id; std::array<uint8_t, kBodySize> body; };
    albw_fs::SaveStatus save();

    size_t max_pending_;
    std::vector<Message> messages_;
    uint64_t next_id_ = 1;
    uint64_t dropped_ = 0;
    bool dirty_ = false;
    bool loaded_ = false;
    albw_fs::SaveStore* store_ = nullptr;
    albw_fs::SaveStatus last_save_ = albw_fs::SaveStatus::Ok;
};

}  // namespace albw_system
