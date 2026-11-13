#include "ledger/core/timestamp.h"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <utility>
#include <vector>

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

std::vector<std::string> split(const std::string& value, char delimiter) {
    std::vector<std::string> parts;
    std::string current;
    for (char ch : value) {
        if (ch == delimiter) {
            parts.push_back(current);
            current.clear();
        } else {
            current.push_back(ch);
        }
    }
    parts.push_back(current);
    return parts;
}

Result<int> parsePart(const std::string& text, const std::string& field) {
    if (text.empty()) {
        return fail<int>(ErrorCode::Validation, field + "不能为空。", field);
    }
    for (char ch : text) {
        if (std::isdigit(static_cast<unsigned char>(ch)) == 0) {
            return fail<int>(ErrorCode::Validation, field + "必须是数字。", field);
        }
    }
    try {
        return Result<int>::success(std::stoi(text));
    } catch (const std::exception&) {
        return fail<int>(ErrorCode::Validation, field + "超出范围。", field);
    }
}

struct Parts {
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    bool dateOnly = false;
    bool hasSeconds = false;
};

Result<Parts> parseParts(std::string text, const std::string& field) {
    text = trim(std::move(text));
    std::replace(text.begin(), text.end(), 'T', ' ');
    if (text.empty()) {
        return fail<Parts>(ErrorCode::Validation, "请输入" + field + "。", field);
    }

    std::string datePart = text;
    std::string timePart;
    const std::size_t space = text.find(' ');
    if (space != std::string::npos) {
        datePart = text.substr(0, space);
        timePart = trim(text.substr(space + 1));
    }

    const char separator = datePart.find('/') != std::string::npos ? '/' : '-';
    const auto dateItems = split(datePart, separator);
    if (dateItems.size() != 3) {
        return fail<Parts>(ErrorCode::Validation,
                           field + "格式应为 YYYY-MM-DD HH:MM:SS。", field);
    }

    Parts parts;
    auto year = parsePart(dateItems[0], field + "年份");
    auto month = parsePart(dateItems[1], field + "月份");
    auto day = parsePart(dateItems[2], field + "日期");
    if (!year) {
        return Result<Parts>::failure(year.error());
    }
    if (!month) {
        return Result<Parts>::failure(month.error());
    }
    if (!day) {
        return Result<Parts>::failure(day.error());
    }
    parts.year = year.value();
    parts.month = month.value();
    parts.day = day.value();
    parts.dateOnly = timePart.empty();

    if (!timePart.empty()) {
        const auto timeItems = split(timePart, ':');
        if (timeItems.size() != 2 && timeItems.size() != 3) {
            return fail<Parts>(ErrorCode::Validation,
                               field + "格式应为 YYYY-MM-DD HH:MM:SS。", field);
        }
        auto hour = parsePart(timeItems[0], field + "小时");
        auto minute = parsePart(timeItems[1], field + "分钟");
        if (!hour) {
            return Result<Parts>::failure(hour.error());
        }
        if (!minute) {
            return Result<Parts>::failure(minute.error());
        }
        parts.hour = hour.value();
        parts.minute = minute.value();
        if (timeItems.size() == 3) {
            auto second = parsePart(timeItems[2], field + "秒");
            if (!second) {
                return Result<Parts>::failure(second.error());
            }
            parts.second = second.value();
            parts.hasSeconds = true;
        }
    }

    if (parts.year < 1970 || parts.year > 9999 ||
        parts.month < 1 || parts.month > 12 ||
        parts.day < 1 || parts.day > 31 ||
        parts.hour < 0 || parts.hour > 23 ||
        parts.minute < 0 || parts.minute > 59 ||
        parts.second < 0 || parts.second > 59) {
        return fail<Parts>(ErrorCode::Validation, field + "不是有效的时间。", field);
    }

    std::tm tmValue{};
    tmValue.tm_year = parts.year - 1900;
    tmValue.tm_mon = parts.month - 1;
    tmValue.tm_mday = parts.day;
    tmValue.tm_hour = parts.hour;
    tmValue.tm_min = parts.minute;
    tmValue.tm_sec = parts.second;
    tmValue.tm_isdst = -1;
    const std::time_t timestamp = std::mktime(&tmValue);
    if (timestamp == static_cast<std::time_t>(-1) ||
        tmValue.tm_year != parts.year - 1900 ||
        tmValue.tm_mon != parts.month - 1 ||
        tmValue.tm_mday != parts.day ||
        tmValue.tm_hour != parts.hour ||
        tmValue.tm_min != parts.minute ||
        tmValue.tm_sec != parts.second) {
        return fail<Parts>(ErrorCode::Validation, field + "不是有效的日历时间。", field);
    }
    return Result<Parts>::success(parts);
}

std::string formatParts(const Parts& parts) {
    std::ostringstream stream;
    stream << std::setfill('0') << std::setw(4) << parts.year << '-'
           << std::setw(2) << parts.month << '-'
           << std::setw(2) << parts.day << ' '
           << std::setw(2) << parts.hour << ':'
           << std::setw(2) << parts.minute << ':'
           << std::setw(2) << parts.second;
    return stream.str();
}

}  // namespace

Result<Timestamp> Timestamp::parse(std::string_view text, std::string_view field) {
    auto parts = parseParts(std::string(text), std::string(field));
    if (!parts) {
        return Result<Timestamp>::failure(parts.error());
    }
    return Result<Timestamp>::success(Timestamp(formatParts(parts.value())));
}

Timestamp Timestamp::fromNow() {
    const std::time_t current = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &current);
#else
    localtime_r(&current, &local);
#endif
    Parts parts;
    parts.year = local.tm_year + 1900;
    parts.month = local.tm_mon + 1;
    parts.day = local.tm_mday;
    parts.hour = local.tm_hour;
    parts.minute = local.tm_min;
    parts.second = local.tm_sec;
    return Timestamp(formatParts(parts));
}

Result<TimeRange> parseTimeRange(std::string_view start, std::string_view end) {
    TimeRange range;
    if (!trim(std::string(start)).empty()) {
        auto parsed = Timestamp::parse(start, "开始时间");
        if (!parsed) {
            return Result<TimeRange>::failure(parsed.error());
        }
        range.start = parsed.value().toString();
        const std::string raw = trim(std::string(start));
        if (raw.find(':') == std::string::npos) {
            range.start = range.start.substr(0, 10) + " 00:00:00";
        }
    }
    if (!trim(std::string(end)).empty()) {
        auto parsed = Timestamp::parse(end, "结束时间");
        if (!parsed) {
            return Result<TimeRange>::failure(parsed.error());
        }
        range.end = parsed.value().toString();
        const std::string raw = trim(std::string(end));
        const std::size_t firstColon = raw.find(':');
        const std::size_t secondColon =
            firstColon == std::string::npos ? std::string::npos
                                            : raw.find(':', firstColon + 1);
        if (firstColon == std::string::npos) {
            range.end = range.end.substr(0, 10) + " 23:59:59";
        } else if (secondColon == std::string::npos) {
            range.end = range.end.substr(0, 16) + ":59";
        }
    }
    if (!range.start.empty() && !range.end.empty() && range.start > range.end) {
        return fail<TimeRange>(ErrorCode::Validation,
                               "开始时间不能晚于结束时间。");
    }
    return Result<TimeRange>::success(range);
}

}  // namespace ledger::core
