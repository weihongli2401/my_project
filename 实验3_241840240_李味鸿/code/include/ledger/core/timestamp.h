#pragma once

#include <string>
#include <string_view>

#include "ledger/core/result.h"

namespace ledger::core {

// Timestamp 统一保存为 "YYYY-MM-DD HH:MM:SS"。
// 业务记录精确到秒，查询范围精确到分钟。
class Timestamp {
public:
    Timestamp() = default;

    static Result<Timestamp> parse(std::string_view text,
                                   std::string_view field = "时间");
    static Timestamp fromNow();

    const std::string& toString() const { return value_; }
    bool empty() const { return value_.empty(); }

    bool operator==(const Timestamp& other) const { return value_ == other.value_; }
    bool operator!=(const Timestamp& other) const { return value_ != other.value_; }
    bool operator<(const Timestamp& other) const { return value_ < other.value_; }
    bool operator<=(const Timestamp& other) const { return value_ <= other.value_; }

private:
    explicit Timestamp(std::string value) : value_(std::move(value)) {}

    std::string value_;
};

struct TimeRange {
    std::string start;
    std::string end;
};

// 空字符串表示不限；只填日期时，开始补 00:00:00，结束补 23:59:59。
Result<TimeRange> parseTimeRange(std::string_view start, std::string_view end);

}  // namespace ledger::core
