// The console's StreetPass service (cecd:u) as the game's StreetPass code reaches it: the calls made around a save that
// is formatted or deleted (0x003CE8AC to 0x003D0710). Nintendo's service is not ported: the platform layer answers
// these calls over our mailbox (src/platform/system/streetpass_service.cpp; FIX (A), docs/fixes.md).
#ifndef ALBW_GAME_SDK_CEC_H
#define ALBW_GAME_SDK_CEC_H

#include <cstdint>

namespace albw {

// Result codes of the service that the game tells apart (0x004C63C4).
namespace cec_result {
constexpr uint32_t kNoMessage = 0xC8A10BF0;
constexpr uint32_t kNotFound = 0xC8810BEF;
constexpr uint32_t kWrongBox = 0xC8810BEA;   // also a box that is not open (0x003D0710)
}  // namespace cec_result

class CecService {
public:
    // 0x003CE8AC: the service's session started.
    virtual void start() = 0;
    // 0x003CE91C with 0, 0: the service started again before an open.
    virtual void restart() = 0;
    // 0x003CFBC0: the message box `box` opened with its key; how many messages wait to be sent into `sent` on success.
    virtual uint32_t open(uint32_t box, uint32_t key, uint32_t* sent) = 0;
    // 0x003D0710: the open box deleted whole, what was received and what waits to be sent; it is closed after.
    virtual uint32_t deleteBox() = 0;
    // 0x003CFDAC: the open box closed.
    virtual void close() = 0;
    // 0x003CEC70: the session ended.
    virtual void finalize() = 0;

protected:
    ~CecService() = default;
};

// The service the game's code reaches, set by the platform layer (or a test). With none set, a call stops the program
// as not ported at the SDK function it stands for.
CecService& cecService();
void setCecService(CecService* service);

}  // namespace albw

#endif
