#pragma once

#include <optional>

#include "ledger/core/result.h"
#include "ledger/domain/entities.h"

namespace ledger::domain {

// 权限矩阵的唯一实现。服务层只调用 require()，界面层不直接判断角色。
class AuthorizationPolicy {
public:
    static bool allows(const User& actor,
                       Permission permission,
                       std::optional<UserId> ownerId = std::nullopt);

    static core::Status require(const User& actor,
                                Permission permission,
                                std::optional<UserId> ownerId = std::nullopt);
};

}  // namespace ledger::domain
