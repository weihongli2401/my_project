#include "ledger/core/error.h"

#include <utility>

namespace ledger::core {

Error Error::make(ErrorCode code,
                  std::string message,
                  std::string field) {
    Error error;
    error.code = code;
    error.message = std::move(message);
    error.field = std::move(field);
    return error;
}

std::string errorCodeName(ErrorCode code) {
    switch (code) {
        case ErrorCode::None:
            return "none";
        case ErrorCode::Validation:
            return "validation";
        case ErrorCode::Authentication:
            return "authentication";
        case ErrorCode::PermissionDenied:
            return "permission_denied";
        case ErrorCode::NotFound:
            return "not_found";
        case ErrorCode::Conflict:
            return "conflict";
        case ErrorCode::DuplicateRequest:
            return "duplicate_request";
        case ErrorCode::NotImplemented:
            return "not_implemented";
        case ErrorCode::Database:
            return "database";
        case ErrorCode::Internal:
            return "internal";
    }
    return "unknown";
}

}  // namespace ledger::core
