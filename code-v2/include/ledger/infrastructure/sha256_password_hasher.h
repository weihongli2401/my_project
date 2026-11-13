#pragma once

#include "ledger/application/ports.h"

namespace ledger::infrastructure {

// 课程项目使用的加盐迭代 SHA-256。
// 注意：生产环境应使用 Argon2/bcrypt/PBKDF2 等专用口令散列。
class Sha256PasswordHasher : public application::PasswordHasher {
public:
    core::Result<domain::PasswordHash> hash(
        std::string_view password) const override;

    bool verify(std::string_view password,
                const domain::PasswordHash& hash) const override;
};

}  // namespace ledger::infrastructure
