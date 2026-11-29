#pragma once

#include <stdexcept>
#include <string>
#include <utility>
#include <variant>

#include "ledger/core/error.h"

namespace ledger::core {

struct Unit {};

// Result<T> 用于表达“可预期的业务失败”，例如校验失败、权限不足、
// 数据不存在。异常只用于程序错误（越界、空指针等）。
template <typename T>
class Result {
public:
    static Result success(T value) { return Result(std::move(value)); }
    static Result failure(Error error) { return Result(std::move(error)); }

    bool hasValue() const { return storage_.index() == 0; }
    explicit operator bool() const { return hasValue(); }

    T& value() {
        if (!hasValue()) {
            throw std::logic_error("Result::value() called on an error");
        }
        return std::get<0>(storage_);
    }

    const T& value() const {
        if (!hasValue()) {
            throw std::logic_error("Result::value() called on an error");
        }
        return std::get<0>(storage_);
    }

    const Error& error() const {
        if (hasValue()) {
            throw std::logic_error("Result::error() called on a success");
        }
        return std::get<1>(storage_);
    }

private:
    explicit Result(T value) : storage_(std::in_place_index<0>, std::move(value)) {}
    explicit Result(Error error) : storage_(std::in_place_index<1>, std::move(error)) {}

    std::variant<T, Error> storage_;
};

using Status = Result<Unit>;

inline Status ok() {
    return Status::success(Unit{});
}

template <typename T>
Result<T> fail(ErrorCode code,
               std::string message,
               std::string field = {}) {
    return Result<T>::failure(Error::make(code, std::move(message), std::move(field)));
}

inline Status fail(ErrorCode code,
                   std::string message,
                   std::string field = {}) {
    return Status::failure(Error::make(code, std::move(message), std::move(field)));
}

}  // namespace ledger::core
