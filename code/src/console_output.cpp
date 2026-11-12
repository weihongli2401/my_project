#include "console_output.h"

#include <iostream>

#ifdef _WIN32
#include <io.h>
#include <stdio.h>
#include <windows.h>
#endif

namespace ledger {
namespace console {

namespace {

int outputCodePage = 65001;
int inputCodePage = 65001;

#ifdef _WIN32

std::wstring utf8ToWide(const std::string& value) {
    if (value.empty()) {
        return std::wstring();
    }
    const int length = MultiByteToWideChar(
        CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
    if (length <= 0) {
        return std::wstring();
    }
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(
        CP_UTF8, 0, value.data(), static_cast<int>(value.size()), wide.data(), length);
    return wide;
}

std::string wideToCodePage(const std::wstring& wide, int codePage) {
    if (wide.empty()) {
        return std::string();
    }
    const int length = WideCharToMultiByte(
        codePage, 0, wide.data(), static_cast<int>(wide.size()),
        nullptr, 0, nullptr, nullptr);
    if (length <= 0) {
        return std::string();
    }
    std::string result(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(
        codePage, 0, wide.data(), static_cast<int>(wide.size()),
        result.data(), length, nullptr, nullptr);
    return result;
}

std::string codePageToUtf8(const std::string& value, int codePage) {
    if (value.empty()) {
        return std::string();
    }
    const int wideLength = MultiByteToWideChar(
        codePage, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
    if (wideLength <= 0) {
        return value;
    }
    std::wstring wide(static_cast<std::size_t>(wideLength), L'\0');
    MultiByteToWideChar(
        codePage, 0, value.data(), static_cast<int>(value.size()),
        wide.data(), wideLength);
    return wideToCodePage(wide, CP_UTF8);
}

bool stdoutIsConsole() {
    return _isatty(_fileno(stdout)) != 0;
}

bool stdinIsConsole() {
    return _isatty(_fileno(stdin)) != 0;
}

#endif

}  // namespace

void init(const std::string& mode) {
    outputCodePage = 65001;
    inputCodePage = 65001;

#ifdef _WIN32
    if (mode == "utf8" || mode == "UTF-8" || mode == "65001") {
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleCP(CP_UTF8);
        outputCodePage = CP_UTF8;
        inputCodePage = CP_UTF8;
        return;
    }
    if (mode == "gbk" || mode == "GBK" || mode == "936") {
        SetConsoleOutputCP(936);
        SetConsoleCP(936);
        outputCodePage = 936;
        inputCodePage = 936;
        return;
    }

    // auto：真实控制台按当前代码页转换，管道/重定向使用 UTF-8。
    if (stdoutIsConsole()) {
        const UINT codePage = GetConsoleOutputCP();
        outputCodePage = codePage == 0 ? 936 : static_cast<int>(codePage);
    }
    if (stdinIsConsole()) {
        const UINT codePage = GetConsoleCP();
        inputCodePage = codePage == 0 ? 936 : static_cast<int>(codePage);
    }
#else
    (void)mode;
#endif
}

std::string toConsole(const std::string& utf8) {
#ifdef _WIN32
    if (outputCodePage == CP_UTF8 || outputCodePage == 0) {
        return utf8;
    }
    return wideToCodePage(utf8ToWide(utf8), outputCodePage);
#else
    return utf8;
#endif
}

std::string fromConsole(const std::string& native) {
#ifdef _WIN32
    if (inputCodePage == CP_UTF8 || inputCodePage == 0) {
        return native;
    }
    return codePageToUtf8(native, inputCodePage);
#else
    return native;
#endif
}

Out::Out(bool error) : error_(error) {}

std::ostream& Out::stream() {
    return error_ ? std::cerr : std::cout;
}

Out& Out::operator<<(const std::string& value) {
    const std::string converted = toConsole(value);
    stream().write(converted.data(), static_cast<std::streamsize>(converted.size()));
    return *this;
}

Out& Out::operator<<(const char* value) {
    if (value == nullptr) {
        return *this;
    }
    return *this << std::string(value);
}

Out& Out::operator<<(char value) {
    stream().put(value);
    if (value == '\n') {
        stream().flush();
    }
    return *this;
}

Out out(false);
Out err(true);

}  // namespace console
}  // namespace ledger
