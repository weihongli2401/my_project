#include "ledger/core/money.h"

#include <algorithm>
#include <cctype>
#include <limits>
#include <sstream>

namespace ledger::core {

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

Money Money::fromCents(long long cents) {
    return Money(cents);
}

Result<Money> Money::parse(std::string_view text, std::string_view field) {
    std::string value(text);
    value = trim(value);
    if (value.empty()) {
        return fail<Money>(ErrorCode::Validation, "请输入" + std::string(field) + "。",
                           std::string(field));
    }

    value.erase(std::remove(value.begin(), value.end(), ','), value.end());
    value.erase(std::remove(value.begin(), value.end(), '\''), value.end());
    value.erase(std::remove(value.begin(), value.end(), ' '), value.end());
    value.erase(std::remove(value.begin(), value.end(), '\t'), value.end());
    if (value.rfind("¥", 0) == 0) {
        value.erase(0, std::string("¥").size());
    }
    if (value.rfind("￥", 0) == 0) {
        value.erase(0, std::string("￥").size());
    }
    if (value.size() >= std::string("元").size() &&
        value.compare(value.size() - std::string("元").size(),
                      std::string("元").size(), "元") == 0) {
        value.erase(value.size() - std::string("元").size());
    }

    bool negative = false;
    if (!value.empty() && (value.front() == '+' || value.front() == '-')) {
        negative = value.front() == '-';
        value.erase(value.begin());
    }
    if (value.empty()) {
        return fail<Money>(ErrorCode::Validation,
                           std::string(field) + "格式不正确。", std::string(field));
    }

    const std::size_t dot = value.find('.');
    if (dot != std::string::npos && value.find('.', dot + 1) != std::string::npos) {
        return fail<Money>(ErrorCode::Validation,
                           std::string(field) + "只能包含一个小数点。",
                           std::string(field));
    }
    std::string whole = dot == std::string::npos ? value : value.substr(0, dot);
    std::string fraction = dot == std::string::npos ? "" : value.substr(dot + 1);
    if (whole.empty()) {
        whole = "0";
    }
    if (fraction.size() > 2) {
        return fail<Money>(ErrorCode::Validation,
                           std::string(field) + "最多保留两位小数。",
                           std::string(field));
    }
    while (fraction.size() < 2) {
        fraction.push_back('0');
    }
    if (whole.size() > 13) {
        return fail<Money>(ErrorCode::Validation,
                           std::string(field) + "超出允许范围。",
                           std::string(field));
    }
    for (char ch : whole) {
        if (std::isdigit(static_cast<unsigned char>(ch)) == 0) {
            return fail<Money>(ErrorCode::Validation,
                               std::string(field) + "必须是数字。",
                               std::string(field));
        }
    }
    for (char ch : fraction) {
        if (std::isdigit(static_cast<unsigned char>(ch)) == 0) {
            return fail<Money>(ErrorCode::Validation,
                               std::string(field) + "必须是数字。",
                               std::string(field));
        }
    }

    long long wholeValue = 0;
    for (char ch : whole) {
        const int digit = ch - '0';
        if (wholeValue > (std::numeric_limits<long long>::max() - digit) / 10) {
            return fail<Money>(ErrorCode::Validation,
                               std::string(field) + "超出允许范围。",
                               std::string(field));
        }
        wholeValue = wholeValue * 10 + digit;
    }
    const long long fractionValue = (fraction[0] - '0') * 10 + (fraction[1] - '0');
    if (wholeValue > (std::numeric_limits<long long>::max() - fractionValue) / 100) {
        return fail<Money>(ErrorCode::Validation,
                           std::string(field) + "超出允许范围。",
                           std::string(field));
    }
    const long long cents = wholeValue * 100 + fractionValue;
    if (cents > 1000000000000000LL) {
        return fail<Money>(ErrorCode::Validation,
                           std::string(field) + "超出允许范围。",
                           std::string(field));
    }
    return Result<Money>::success(Money(negative ? -cents : cents));
}

std::string Money::format() const {
    const bool negative = cents_ < 0;
    const unsigned long long absolute =
        negative ? static_cast<unsigned long long>(-(cents_ + 1)) + 1ULL
                 : static_cast<unsigned long long>(cents_);
    const unsigned long long whole = absolute / 100ULL;
    const unsigned long long fraction = absolute % 100ULL;

    std::string digits = std::to_string(whole);
    std::string grouped;
    int counter = 0;
    for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
        if (counter > 0 && counter % 3 == 0) {
            grouped.push_back(',');
        }
        grouped.push_back(*it);
        ++counter;
    }
    std::reverse(grouped.begin(), grouped.end());

    std::ostringstream stream;
    if (negative) {
        stream << '-';
    }
    stream << grouped << '.';
    if (fraction < 10) {
        stream << '0';
    }
    stream << fraction;
    return stream.str();
}

Money Money::operator+(const Money& other) const {
    return Money(cents_ + other.cents_);
}

Money Money::operator-(const Money& other) const {
    return Money(cents_ - other.cents_);
}

Money Money::operator-() const {
    return Money(-cents_);
}

}  // namespace ledger::core
