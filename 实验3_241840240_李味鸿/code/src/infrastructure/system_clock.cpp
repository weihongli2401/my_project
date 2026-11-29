#include "ledger/infrastructure/system_clock.h"

#include "ledger/core/timestamp.h"

namespace ledger::infrastructure {

core::Timestamp SystemClock::now() const {
    return core::Timestamp::fromNow();
}

}  // namespace ledger::infrastructure
