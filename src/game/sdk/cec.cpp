// The StreetPass service's side as the game reaches it (game/sdk/cec.h).
#include "game/sdk/cec.h"

#include "game/common/not_ported.h"

namespace albw {

namespace {

// The service when none is set: each call stops the program at the SDK function it stands for.
class NoCecService final : public CecService {
public:
    void start() override { noLibrary(0x003CE8AC, "StreetPass service"); }
    void restart() override { noLibrary(0x003CE91C, "StreetPass service"); }
    uint32_t open(uint32_t, uint32_t, uint32_t*) override { noLibrary(0x003CFBC0, "StreetPass service"); }
    uint32_t deleteBox() override { noLibrary(0x003D0710, "StreetPass service"); }
    void close() override { noLibrary(0x003CFDAC, "StreetPass service"); }
    void finalize() override { noLibrary(0x003CEC70, "StreetPass service"); }
};

NoCecService gNoCecService;
CecService* gCecService = &gNoCecService;

}  // namespace

CecService& cecService() { return *gCecService; }

void setCecService(CecService* service) { gCecService = service ? service : &gNoCecService; }

}  // namespace albw
