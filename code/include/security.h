#pragma once

#include <string>

namespace ledger {
namespace security {

std::string sha256(const std::string& input);
std::string hashPassword(const std::string& password, const std::string& salt);
bool verifyPassword(const std::string& password,
                    const std::string& expectedHash,
                    const std::string& salt);

}  // namespace security
}  // namespace ledger
