#pragma once

#include "ledger/application/ports.h"

namespace ledger::infrastructure {

// 生产时钟：使用本地时间，精确到秒。
class SystemClock : public application::Clock {
public:
    core::Timestamp now() const override;
};

}  // namespace ledger::infrastructure
