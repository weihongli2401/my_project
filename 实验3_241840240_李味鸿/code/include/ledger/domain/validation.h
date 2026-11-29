#pragma once

#include <string>
#include <string_view>

#include "ledger/core/result.h"

namespace ledger::domain {

// 领域输入校验。返回规范化后的值，失败时返回 Validation 错误。
core::Result<std::string> normalizeUsername(std::string_view value);
core::Result<std::string> validatePassword(std::string_view value);
core::Result<std::string> normalizeProjectCode(std::string_view value);
core::Result<std::string> normalizeText(std::string_view value,
                                        std::string_view field,
                                        std::size_t maxLength,
                                        bool required = true);
core::Result<std::string> normalizeCategory(std::string_view value);
core::Result<int> validateAccountLevel(int value);

}  // namespace ledger::domain
