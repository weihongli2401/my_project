#include "common.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <limits>
#include <random>
#include <sstream>

namespace ledger {

std::string trim(const std::string& value) {
    std::size_t begin = 0;
    while (begin < value.size() &&
           std::isspace(static_cast<unsigned char>(value[begin])) != 0) {
        ++begin;
    }
    std::size_t end = value.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(value[end - 1])) != 0) {
        --end;
    }
    return value.substr(begin, end - begin);
}

std::string toLower(const std::string& value) {
    std::string result = value;
    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return result;
}

std::string toUpper(const std::string& value) {
    std::string result = value;
    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char ch) {
        return static_cast<char>(std::toupper(ch));
    });
    return result;
}

bool startsWith(const std::string& value, const std::string& prefix) {
    return value.size() >= prefix.size() &&
           value.compare(0, prefix.size(), prefix) == 0;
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

std::string join(const std::vector<std::string>& values, const std::string& delimiter) {
    std::ostringstream stream;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i > 0) {
            stream << delimiter;
        }
        stream << values[i];
    }
    return stream.str();
}

std::string replaceAll(std::string value, const std::string& from, const std::string& to) {
    if (from.empty()) {
        return value;
    }
    std::size_t position = 0;
    while ((position = value.find(from, position)) != std::string::npos) {
        value.replace(position, from.size(), to);
        position += to.size();
    }
    return value;
}

bool isBlank(const std::string& value) {
    return trim(value).empty();
}

long long parseLongLong(const std::string& value, const std::string& field) {
    const std::string text = trim(value);
    if (text.empty()) {
        throw ValidationError("请输入" + field + "。");
    }
    try {
        std::size_t consumed = 0;
        const long long result = std::stoll(text, &consumed);
        if (consumed != text.size()) {
            throw ValidationError(field + "必须是整数。");
        }
        return result;
    } catch (const std::invalid_argument&) {
        throw ValidationError(field + "必须是整数。");
    } catch (const std::out_of_range&) {
        throw ValidationError(field + "超出允许范围。");
    }
}

int parseInt(const std::string& value, const std::string& field) {
    const long long result = parseLongLong(value, field);
    if (result < std::numeric_limits<int>::min() ||
        result > std::numeric_limits<int>::max()) {
        throw ValidationError(field + "超出允许范围。");
    }
    return static_cast<int>(result);
}

long long parseMoneyCents(const std::string& value, const std::string& field) {
    std::string text = trim(value);
    if (text.empty()) {
        throw ValidationError("请输入" + field + "。");
    }

    text = replaceAll(text, ",", "");
    text = replaceAll(text, "¥", "");
    text = replaceAll(text, "￥", "");
    text = replaceAll(text, "元", "");
    text = trim(text);

    bool negative = false;
    if (!text.empty() && (text.front() == '+' || text.front() == '-')) {
        negative = text.front() == '-';
        text.erase(text.begin());
    }
    if (text.empty()) {
        throw ValidationError(field + "格式不正确。");
    }

    const std::size_t dot = text.find('.');
    if (dot != std::string::npos && text.find('.', dot + 1) != std::string::npos) {
        throw ValidationError(field + "只能包含一个小数点。");
    }

    std::string whole = dot == std::string::npos ? text : text.substr(0, dot);
    std::string fraction = dot == std::string::npos ? "" : text.substr(dot + 1);
    if (whole.empty()) {
        whole = "0";
    }
    if (fraction.size() > 2) {
        throw ValidationError(field + "最多保留两位小数。");
    }
    while (fraction.size() < 2) {
        fraction.push_back('0');
    }

    if (whole.size() > 13) {
        throw ValidationError(field + "超出允许范围。");
    }
    for (char ch : whole) {
        if (std::isdigit(static_cast<unsigned char>(ch)) == 0) {
            throw ValidationError(field + "必须是数字。");
        }
    }
    for (char ch : fraction) {
        if (std::isdigit(static_cast<unsigned char>(ch)) == 0) {
            throw ValidationError(field + "必须是数字。");
        }
    }

    long long wholeValue = 0;
    for (char ch : whole) {
        const int digit = ch - '0';
        if (wholeValue > (std::numeric_limits<long long>::max() - digit) / 10) {
            throw ValidationError(field + "超出允许范围。");
        }
        wholeValue = wholeValue * 10 + digit;
    }
    const long long fractionValue = (fraction[0] - '0') * 10 + (fraction[1] - '0');
    if (wholeValue > (std::numeric_limits<long long>::max() - fractionValue) / 100) {
        throw ValidationError(field + "超出允许范围。");
    }

    const long long cents = wholeValue * 100 + fractionValue;
    if (cents > 1000000000000000LL) {
        throw ValidationError(field + "超出允许范围。");
    }
    return negative ? -cents : cents;
}

std::string formatMoney(long long cents) {
    const bool negative = cents < 0;
    unsigned long long absolute = negative
        ? static_cast<unsigned long long>(-(cents + 1)) + 1ULL
        : static_cast<unsigned long long>(cents);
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
    stream << grouped << '.' << std::setw(2) << std::setfill('0') << fraction;
    return stream.str();
}

std::string formatMoneyYuan(long long cents) {
    return formatMoney(cents) + " 元";
}

namespace {

struct DateTimeParts {
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    bool dateOnly = false;
    bool minuteOnly = false;
};

DateTimeParts parseDateTimeParts(const std::string& input, const std::string& field) {
    std::string text = trim(input);
    std::replace(text.begin(), text.end(), 'T', ' ');
    if (text.empty()) {
        throw ValidationError("请输入" + field + "。");
    }

    std::string datePart = text;
    std::string timePart;
    const std::size_t space = text.find(' ');
    if (space != std::string::npos) {
        datePart = text.substr(0, space);
        timePart = trim(text.substr(space + 1));
    }

    const char dateSeparator = datePart.find('/') != std::string::npos ? '/' : '-';
    const std::vector<std::string> dateItems = split(datePart, dateSeparator);
    if (dateItems.size() != 3) {
        throw ValidationError(field + "格式应为 YYYY-MM-DD HH:MM:SS。");
    }

    DateTimeParts parts;
    parts.year = parseInt(dateItems[0], field + "年份");
    parts.month = parseInt(dateItems[1], field + "月份");
    parts.day = parseInt(dateItems[2], field + "日期");
    parts.dateOnly = timePart.empty();

    if (!timePart.empty()) {
        const std::vector<std::string> timeItems = split(timePart, ':');
        if (timeItems.size() != 2 && timeItems.size() != 3) {
            throw ValidationError(field + "格式应为 YYYY-MM-DD HH:MM:SS。");
        }
        parts.hour = parseInt(timeItems[0], field + "小时");
        parts.minute = parseInt(timeItems[1], field + "分钟");
        if (timeItems.size() == 3) {
            parts.second = parseInt(timeItems[2], field + "秒");
        } else {
            parts.minuteOnly = true;
        }
    }

    if (parts.year < 1970 || parts.year > 9999 ||
        parts.month < 1 || parts.month > 12 ||
        parts.day < 1 || parts.day > 31 ||
        parts.hour < 0 || parts.hour > 23 ||
        parts.minute < 0 || parts.minute > 59 ||
        parts.second < 0 || parts.second > 59) {
        throw ValidationError(field + "不是有效的时间。");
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
    if (timestamp == static_cast<std::time_t>(-1)) {
        throw ValidationError(field + "不是有效的时间。");
    }
    if (tmValue.tm_year != parts.year - 1900 ||
        tmValue.tm_mon != parts.month - 1 ||
        tmValue.tm_mday != parts.day ||
        tmValue.tm_hour != parts.hour ||
        tmValue.tm_min != parts.minute ||
        tmValue.tm_sec != parts.second) {
        throw ValidationError(field + "不是有效的日历时间。");
    }
    return parts;
}

std::string formatDateTime(const DateTimeParts& parts) {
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

std::string nowTimestamp() {
    const std::time_t current = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &current);
#else
    localtime_r(&current, &local);
#endif
    std::ostringstream stream;
    stream << std::setfill('0') << std::setw(4) << (local.tm_year + 1900) << '-'
           << std::setw(2) << (local.tm_mon + 1) << '-'
           << std::setw(2) << local.tm_mday << ' '
           << std::setw(2) << local.tm_hour << ':'
           << std::setw(2) << local.tm_min << ':'
           << std::setw(2) << local.tm_sec;
    return stream.str();
}

std::string normalizeTimestamp(const std::string& value, const std::string& field) {
    return formatDateTime(parseDateTimeParts(value, field));
}

std::pair<std::string, std::string> normalizeDateRange(
    const std::string& start,
    const std::string& end) {
    std::string startValue;
    std::string endValue;

    if (!isBlank(start)) {
        const DateTimeParts parts = parseDateTimeParts(start, "开始时间");
        startValue = formatDateTime(parts);
        if (parts.dateOnly) {
            startValue = startValue.substr(0, 10) + " 00:00:00";
        }
    }

    if (!isBlank(end)) {
        const DateTimeParts parts = parseDateTimeParts(end, "结束时间");
        endValue = formatDateTime(parts);
        if (parts.dateOnly) {
            endValue = endValue.substr(0, 10) + " 23:59:59";
        } else if (parts.minuteOnly) {
            endValue = endValue.substr(0, 16) + ":59";
        }
    }

    if (!startValue.empty() && !endValue.empty() && startValue > endValue) {
        throw ValidationError("开始时间不能晚于结束时间。");
    }
    return {startValue, endValue};
}

std::string dateOnly(const std::string& timestamp) {
    return timestamp.size() >= 10 ? timestamp.substr(0, 10) : timestamp;
}

std::string jsonEscape(const std::string& value) {
    std::ostringstream stream;
    for (unsigned char ch : value) {
        switch (ch) {
            case '"':
                stream << "\\\"";
                break;
            case '\\':
                stream << "\\\\";
                break;
            case '\b':
                stream << "\\b";
                break;
            case '\f':
                stream << "\\f";
                break;
            case '\n':
                stream << "\\n";
                break;
            case '\r':
                stream << "\\r";
                break;
            case '\t':
                stream << "\\t";
                break;
            default:
                if (ch < 0x20) {
                    stream << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                           << static_cast<int>(ch) << std::dec;
                } else {
                    stream << static_cast<char>(ch);
                }
        }
    }
    return stream.str();
}

std::string makeRequestKey() {
    static std::atomic<unsigned long long> counter{0};
    const auto now = std::chrono::high_resolution_clock::now().time_since_epoch();
    const long long nanos =
        std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
    std::random_device device;
    std::mt19937_64 generator(device());
    std::uniform_int_distribution<unsigned long long> distribution;
    std::ostringstream stream;
    stream << std::hex << nanos << '-' << distribution(generator) << '-'
           << counter.fetch_add(1);
    return stream.str();
}

std::string generateSalt() {
    std::random_device device;
    std::mt19937_64 generator(device());
    std::uniform_int_distribution<int> distribution(0, 255);
    static const char* hex = "0123456789abcdef";
    std::string salt;
    salt.reserve(32);
    for (int i = 0; i < 16; ++i) {
        const int value = distribution(generator);
        salt.push_back(hex[value >> 4]);
        salt.push_back(hex[value & 0x0F]);
    }
    return salt;
}

std::size_t utf8DisplayWidth(const std::string& value) {
    std::size_t width = 0;
    std::size_t index = 0;
    while (index < value.size()) {
        const unsigned char first = static_cast<unsigned char>(value[index]);
        unsigned int codepoint = 0;
        std::size_t length = 1;
        if ((first & 0x80) == 0) {
            codepoint = first;
            length = 1;
        } else if ((first & 0xE0) == 0xC0) {
            codepoint = first & 0x1F;
            length = 2;
        } else if ((first & 0xF0) == 0xE0) {
            codepoint = first & 0x0F;
            length = 3;
        } else if ((first & 0xF8) == 0xF0) {
            codepoint = first & 0x07;
            length = 4;
        } else {
            ++index;
            ++width;
            continue;
        }
        if (index + length > value.size()) {
            ++index;
            ++width;
            continue;
        }
        for (std::size_t offset = 1; offset < length; ++offset) {
            const unsigned char next = static_cast<unsigned char>(value[index + offset]);
            if ((next & 0xC0) != 0x80) {
                codepoint = 0xFFFD;
                break;
            }
            codepoint = (codepoint << 6) | (next & 0x3F);
        }
        index += length;

        if ((codepoint >= 0x0300 && codepoint <= 0x036F) ||
            (codepoint >= 0x200B && codepoint <= 0x200F)) {
            continue;
        }
        const bool wide =
            (codepoint >= 0x1100 && codepoint <= 0x115F) ||
            (codepoint >= 0x2E80 && codepoint <= 0xA4CF) ||
            (codepoint >= 0xAC00 && codepoint <= 0xD7A3) ||
            (codepoint >= 0xF900 && codepoint <= 0xFAFF) ||
            (codepoint >= 0xFE10 && codepoint <= 0xFE6F) ||
            (codepoint >= 0xFF00 && codepoint <= 0xFF60) ||
            (codepoint >= 0xFFE0 && codepoint <= 0xFFE6) ||
            (codepoint >= 0x1F300 && codepoint <= 0x1F64F) ||
            (codepoint >= 0x1F900 && codepoint <= 0x1F9FF);
        width += wide ? 2 : 1;
    }
    return width;
}

std::string truncateDisplay(const std::string& value, std::size_t maxWidth) {
    std::size_t width = 0;
    std::size_t index = 0;
    while (index < value.size()) {
        const unsigned char first = static_cast<unsigned char>(value[index]);
        std::size_t length = 1;
        unsigned int codepoint = first;
        if ((first & 0xE0) == 0xC0) {
            length = 2;
            codepoint = first & 0x1F;
        } else if ((first & 0xF0) == 0xE0) {
            length = 3;
            codepoint = first & 0x0F;
        } else if ((first & 0xF8) == 0xF0) {
            length = 4;
            codepoint = first & 0x07;
        }
        if (index + length > value.size()) {
            break;
        }
        for (std::size_t offset = 1; offset < length; ++offset) {
            codepoint = (codepoint << 6) |
                        (static_cast<unsigned char>(value[index + offset]) & 0x3F);
        }
        const bool wide =
            (codepoint >= 0x1100 && codepoint <= 0x115F) ||
            (codepoint >= 0x2E80 && codepoint <= 0xA4CF) ||
            (codepoint >= 0xAC00 && codepoint <= 0xD7A3) ||
            (codepoint >= 0xF900 && codepoint <= 0xFAFF) ||
            (codepoint >= 0xFE10 && codepoint <= 0xFE6F) ||
            (codepoint >= 0xFF00 && codepoint <= 0xFF60) ||
            (codepoint >= 0xFFE0 && codepoint <= 0xFFE6) ||
            (codepoint >= 0x1F300 && codepoint <= 0x1F64F) ||
            (codepoint >= 0x1F900 && codepoint <= 0x1F9FF);
        const std::size_t nextWidth = width + (wide ? 2 : 1);
        if (nextWidth > maxWidth) {
            break;
        }
        width = nextWidth;
        index += length;
    }
    return value.substr(0, index);
}

std::string padRight(const std::string& value, std::size_t width) {
    const std::size_t current = utf8DisplayWidth(value);
    if (current >= width) {
        return value;
    }
    return value + std::string(width - current, ' ');
}

std::string repeat(char value, std::size_t count) {
    return std::string(count, value);
}

std::string joinIds(const std::vector<long long>& ids) {
    std::ostringstream stream;
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (i > 0) {
            stream << ',';
        }
        stream << ids[i];
    }
    return stream.str();
}

std::vector<long long> parseIds(const std::string& value, const std::string& field) {
    std::string text = replaceAll(value, "，", ",");
    std::replace(text.begin(), text.end(), ' ', ',');
    const std::vector<std::string> parts = split(text, ',');
    std::vector<long long> ids;
    for (const std::string& part : parts) {
        std::string item = trim(part);
        if (item.empty()) {
            continue;
        }
        if (item.front() == '#') {
            item.erase(item.begin());
        }
        const long long id = parseLongLong(item, field);
        if (id <= 0) {
            throw ValidationError(field + "必须是正整数。");
        }
        if (std::find(ids.begin(), ids.end(), id) == ids.end()) {
            ids.push_back(id);
        }
    }
    if (ids.empty()) {
        throw ValidationError("请至少填写一个" + field + "。");
    }
    return ids;
}

}  // namespace ledger
