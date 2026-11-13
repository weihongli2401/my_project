#pragma once

#include "ledger/application/ports.h"

namespace ledger::infrastructure {

// 框架阶段的密码散列占位实现。
// 后续实现应使用加盐、迭代 SHA-256 或专用库；
// 当前返回 NotImplemented，避免误以为认证已经可用。
class StubPasswordHasher : public application::PasswordHasher {
public:
    core::Result<domain::PasswordHash> hash(
        std::string_view password) const override;

    bool verify(std::string_view password,
                const domain::PasswordHash& hash) const override;
};

}  // namespace ledger::infrastructure
