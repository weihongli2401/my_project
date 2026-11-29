#pragma once

#include <string>

namespace ledger::core {

// ErrorCode 是跨层错误分类。界面层只负责把 code + message 展示给用户，
// 不根据具体异常类型猜测业务含义。
enum class ErrorCode {
    None = 0,
    Validation,
    Authentication,
    PermissionDenied,
    NotFound,
    Conflict,
    DuplicateRequest,
    NotImplemented,
    Database,
    Internal,
};

struct Error {
    ErrorCode code = ErrorCode::None;
    std::string message;
    std::string field;

    static Error make(ErrorCode code,
                      std::string message,
                      std::string field = {});
};

std::string errorCodeName(ErrorCode code);

}  // namespace ledger::core
