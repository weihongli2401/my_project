#pragma once

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ledger {

// ---------------------------------------------------------------------------
// 业务异常
// ---------------------------------------------------------------------------
class AppError : public std::runtime_error {
public:
    explicit AppError(const std::string& message) : std::runtime_error(message) {}
};

class ValidationError : public AppError {
public:
    explicit ValidationError(const std::string& message) : AppError(message) {}
};

class AuthenticationError : public AppError {
public:
    explicit AuthenticationError(const std::string& message) : AppError(message) {}
};

class PermissionDenied : public AppError {
public:
    explicit PermissionDenied(const std::string& message) : AppError(message) {}
};

class NotFoundError : public AppError {
public:
    explicit NotFoundError(const std::string& message) : AppError(message) {}
};

class ConflictError : public AppError {
public:
    explicit ConflictError(const std::string& message) : AppError(message) {}
};

class DuplicateRequest : public AppError {
public:
    explicit DuplicateRequest(const std::string& message) : AppError(message) {}
};

// ---------------------------------------------------------------------------
// 字符串与输入工具
// ---------------------------------------------------------------------------
std::string trim(const std::string& value);
std::string toLower(const std::string& value);
std::string toUpper(const std::string& value);
bool startsWith(const std::string& value, const std::string& prefix);
std::vector<std::string> split(const std::string& value, char delimiter);
std::string join(const std::vector<std::string>& values, const std::string& delimiter);
std::string replaceAll(std::string value, const std::string& from, const std::string& to);
bool isBlank(const std::string& value);

long long parseLongLong(const std::string& value, const std::string& field);
int parseInt(const std::string& value, const std::string& field);
long long parseMoneyCents(const std::string& value, const std::string& field);
std::string formatMoney(long long cents);
std::string formatMoneyYuan(long long cents);

std::string nowTimestamp();
std::string normalizeTimestamp(const std::string& value, const std::string& field);
std::pair<std::string, std::string> normalizeDateRange(
    const std::string& start,
    const std::string& end);
std::string dateOnly(const std::string& timestamp);

std::string jsonEscape(const std::string& value);
std::string makeRequestKey();
std::string generateSalt();

std::size_t utf8DisplayWidth(const std::string& value);
std::string truncateDisplay(const std::string& value, std::size_t maxWidth);
std::string padRight(const std::string& value, std::size_t width);
std::string repeat(char value, std::size_t count);

std::string joinIds(const std::vector<long long>& ids);
std::vector<long long> parseIds(const std::string& value, const std::string& field);

}  // namespace ledger
