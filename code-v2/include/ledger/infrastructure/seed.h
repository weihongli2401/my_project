#pragma once

#include "ledger/application/ports.h"

namespace ledger::infrastructure {

// 首次启动写入默认账户和项目；已有用户时直接返回，不覆盖数据。
// 默认账户：boss/Boss@123、finance/Finance@123、alice/Alice@123、bob/Bob@123。
core::Status seedDefaults(application::UnitOfWorkFactory& unitOfWorkFactory,
                          application::PasswordHasher& passwordHasher,
                          application::Clock& clock);

}  // namespace ledger::infrastructure
