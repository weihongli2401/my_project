#pragma once

#include <string>
#include <string_view>

#include "ledger/core/result.h"

namespace ledger::core {

// Money 以“分”为整数单位保存，避免浮点误差。
// 正数表示收入/增加余额，负数表示支出/减少余额。
class Money {
public:
    Money() = default;

    static Money fromCents(long long cents);
    static Result<Money> parse(std::string_view text,
                               std::string_view field = "金额");

    long long cents() const { return cents_; }
    bool isZero() const { return cents_ == 0; }
    bool isNegative() const { return cents_ < 0; }
    bool isPositive() const { return cents_ > 0; }

    std::string format() const;

    Money operator+(const Money& other) const;
    Money operator-(const Money& other) const;
    Money operator-() const;

    bool operator==(const Money& other) const { return cents_ == other.cents_; }
    bool operator!=(const Money& other) const { return cents_ != other.cents_; }
    bool operator<(const Money& other) const { return cents_ < other.cents_; }
    bool operator<=(const Money& other) const { return cents_ <= other.cents_; }
    bool operator>(const Money& other) const { return cents_ > other.cents_; }
    bool operator>=(const Money& other) const { return cents_ >= other.cents_; }

private:
    explicit Money(long long cents) : cents_(cents) {}

    long long cents_ = 0;
};

}  // namespace ledger::core
