// The console's StreetPass service as the game's code reaches it (src/game/sdk/cec.h), answered over our mailbox
// (streetpass_box.h). The mailbox holds what arrived; what the game sends is dropped, so no message ever waits to be
// sent. Deleting the box keeps the old file first (FIX (A), docs/fixes.md; docs/streetpass.md, section 7).
#pragma once
#include <cstdint>

#include "../../game/sdk/cec.h"
#include "streetpass_box.h"

namespace albw_system {

constexpr uint32_t kGameBox = 0x000EC300;   // the game's box (0x00152234, through 0x003CEBD8)
constexpr uint32_t kGameBoxKey = 0x1B95A30C;

class StreetPassService final : public albw::CecService {
public:
    // `box` must have been loaded (StreetPassBox::load) for an open to succeed.
    explicit StreetPassService(StreetPassBox* box) : box_(box) {}

    void start() override {}
    void restart() override {}
    uint32_t open(uint32_t box, uint32_t key, uint32_t* sent) override;
    uint32_t deleteBox() override;
    void close() override { open_ = false; }
    void finalize() override {}

private:
    StreetPassBox* box_;
    bool open_ = false;
};

}  // namespace albw_system
