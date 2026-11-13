#include "ledger/infrastructure/stub_password_hasher.h"

namespace ledger::infrastructure {

core::Result<domain::PasswordHash> StubPasswordHasher::hash(
    std::string_view password) const {
    (void)password;
    return core::fail<domain::PasswordHash>(
        core::ErrorCode::NotImplemented,
        "PasswordHasher 尚未实现；认证垂直切片会接入加盐散列。");
}

bool StubPasswordHasher::verify(std::string_view password,
                                const domain::PasswordHash& hash) const {
    (void)password;
    (void)hash;
    return false;
}

}  // namespace ledger::infrastructure
