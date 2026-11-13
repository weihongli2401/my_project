#include "ledger/domain/validation.h"

#include <algorithm>
#include <cctype>
#include <regex>

namespace ledger::domain {

namespace {

std::string trim(std::string value) {
    const auto isSpace = [](unsigned char ch) { return std::isspace(ch) != 0; };
    while (!value.empty() && isSpace(static_cast<unsigned char>(value.front()))) {
        value.erase(value.begin());
    }
    while (!value.empty() && isSpace(static_cast<unsigned char>(value.back()))) {
        value.pop_back();
    }
    return value;
}

}  // namespace

core::Result<std::string> normalizeUsername(std::string_view value) {
    const std::string text = trim(std::string(value));
    const std::regex pattern("^[A-Za-z][A-Za-z0-9_]{2,31}$");
    if (!std::regex_match(text, pattern)) {
        return core::fail<std::string>(
            core::ErrorCode::Validation,
            "用户名必须以字母开头，由 3 至 32 位字母、数字或下划线组成。",
            "username");
    }
    return core::Result<std::string>::success(text);
}

core::Result<std::string> validatePassword(std::string_view value) {
    const std::string text(value);
    if (text.size() < 6) {
        return core::fail<std::string>(core::ErrorCode::Validation,
                                       "密码至少需要 6 个字符。", "password");
    }
    if (text.size() > 128) {
        return core::fail<std::string>(core::ErrorCode::Validation,
                                       "密码不能超过 128 个字符。", "password");
    }
    return core::Result<std::string>::success(text);
}

core::Result<std::string> normalizeProjectCode(std::string_view value) {
    std::string text = trim(std::string(value));
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char ch) {
        return static_cast<char>(std::toupper(ch));
    });
    const std::regex pattern("^[A-Za-z0-9][A-Za-z0-9_-]{1,19}$");
    if (!std::regex_match(text, pattern)) {
        return core::fail<std::string>(
            core::ErrorCode::Validation,
            "项目编号必须以字母或数字开头，由 2 至 20 位字母、数字、下划线或短横线组成。",
            "project_code");
    }
    return core::Result<std::string>::success(text);
}

core::Result<std::string> normalizeText(std::string_view value,
                                        std::string_view field,
                                        std::size_t maxLength,
                                        bool required) {
    const std::string text = trim(std::string(value));
    if (required && text.empty()) {
        return core::fail<std::string>(core::ErrorCode::Validation,
                                       "请填写" + std::string(field) + "。",
                                       std::string(field));
    }
    if (text.size() > maxLength) {
        return core::fail<std::string>(
            core::ErrorCode::Validation,
            std::string(field) + "不能超过 " + std::to_string(maxLength) + " 个字符。",
            std::string(field));
    }
    return core::Result<std::string>::success(text);
}

core::Result<std::string> normalizeCategory(std::string_view value) {
    return normalizeText(value, "收支类别", 30, true);
}

core::Result<int> validateAccountLevel(int value) {
    if (value < 1 || value > 3) {
        return core::fail<int>(core::ErrorCode::Validation,
                               "账户级别必须是 1、2 或 3。", "account_level");
    }
    return core::Result<int>::success(value);
}

}  // namespace ledger::domain
