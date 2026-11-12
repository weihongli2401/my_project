#pragma once

#include <algorithm>
#include <cctype>
#include <regex>
#include <string>

#include "common.h"

namespace ledger {
namespace validation {

inline std::string requireText(const std::string& value,
                               const std::string& field,
                               std::size_t maxLength,
                               bool required = true) {
    const std::string text = trim(value);
    if (required && text.empty()) {
        throw ValidationError("请填写" + field + "。");
    }
    if (text.size() > maxLength) {
        throw ValidationError(field + "不能超过 " + std::to_string(maxLength) + " 个字符。");
    }
    return text;
}

inline std::string username(const std::string& value) {
    const std::string text = trim(value);
    const std::regex pattern("^[A-Za-z][A-Za-z0-9_]{2,31}$");
    if (!std::regex_match(text, pattern)) {
        throw ValidationError(
            "用户名必须以字母开头，由 3 至 32 位字母、数字或下划线组成。");
    }
    return text;
}

inline std::string password(const std::string& value) {
    if (value.size() < 6) {
        throw ValidationError("密码至少需要 6 个字符。");
    }
    if (value.size() > 128) {
        throw ValidationError("密码不能超过 128 个字符。");
    }
    return value;
}

inline int level(const std::string& value, const std::string& field) {
    const int result = parseInt(value, field);
    if (result < 1 || result > 3) {
        throw ValidationError(field + "必须是 1、2 或 3。");
    }
    return result;
}

inline std::string projectCode(const std::string& value) {
    std::string text = trim(value);
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char ch) {
        return static_cast<char>(std::toupper(ch));
    });
    const std::regex pattern("^[A-Za-z0-9][A-Za-z0-9_-]{1,19}$");
    if (!std::regex_match(text, pattern)) {
        throw ValidationError(
            "项目编号必须以字母或数字开头，由 2 至 20 位字母、数字、下划线或短横线组成。");
    }
    return text;
}

inline std::string category(const std::string& value) {
    return requireText(value, "收支类别", 30);
}

inline std::string roleText(Role role) {
    return roleLabel(role);
}

}  // namespace validation
}  // namespace ledger
