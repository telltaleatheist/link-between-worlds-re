#include "streetpass_service.h"

namespace albw_system {

uint32_t StreetPassService::open(uint32_t box, uint32_t key, uint32_t* sent) {
    open_ = false;
    if (box != kGameBox || key != kGameBoxKey)
        return albw::cec_result::kWrongBox;
    if (!box_ || !box_->loaded())
        return albw::cec_result::kNotFound;
    *sent = 0;
    open_ = true;
    return 0;
}

uint32_t StreetPassService::deleteBox() {
    if (!open_)
        return albw::cec_result::kWrongBox;
    open_ = false;
    // Any failure the game takes alike: it does not look (0x00152258). The mailbox keeps what it could not delete.
    return box_->clear() == albw_fs::SaveStatus::Ok ? 0 : albw::cec_result::kNotFound;
}

}  // namespace albw_system
