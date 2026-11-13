#include "ledger/presentation/console_io.h"

#include <iostream>

#ifdef _WIN32
#include <conio.h>
#include <io.h>
#include <stdio.h>
#include <windows.h>
#endif

namespace ledger::presentation {

namespace {

#ifdef _WIN32

std::wstring utf8ToWide(std::string_view value) {
    if (value.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(
        CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
    if (length <= 0) {
        return {};
    }
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
                        wide.data(), length);
    return wide;
}

std::string wideToCodePage(const std::wstring& value, int codePage) {
    if (value.empty()) {
        return {};
    }
    const int length = WideCharToMultiByte(
        codePage, 0, value.data(), static_cast<int>(value.size()),
        nullptr, 0, nullptr, nullptr);
    if (length <= 0) {
        return {};
    }
    std::string result(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(codePage, 0, value.data(), static_cast<int>(value.size()),
                        result.data(), length, nullptr, nullptr);
    return result;
}

std::string codePageToUtf8(std::string_view value, int codePage) {
    if (value.empty()) {
        return {};
    }
    const int wideLength = MultiByteToWideChar(
        codePage, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
    if (wideLength <= 0) {
        return std::string(value);
    }
    std::wstring wide(static_cast<std::size_t>(wideLength), L'\0');
    MultiByteToWideChar(codePage, 0, value.data(), static_cast<int>(value.size()),
                        wide.data(), wideLength);
    return wideToCodePage(wide, CP_UTF8);
}

bool isConsoleFile(FILE* file) {
    return _isatty(_fileno(file)) != 0;
}

#endif

}  // namespace

StdConsoleIO::StdConsoleIO(Encoding encoding) {
#ifdef _WIN32
    if (encoding == Encoding::Utf8) {
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleCP(CP_UTF8);
        outputCodePage_ = CP_UTF8;
        inputCodePage_ = CP_UTF8;
        return;
    }
    if (encoding == Encoding::Gbk) {
        SetConsoleOutputCP(936);
        SetConsoleCP(936);
        outputCodePage_ = 936;
        inputCodePage_ = 936;
        return;
    }

    if (isConsoleFile(stdout)) {
        const UINT codePage = GetConsoleOutputCP();
        outputCodePage_ = codePage == 0 ? 936 : static_cast<int>(codePage);
    }
    if (isConsoleFile(stdin)) {
        const UINT codePage = GetConsoleCP();
        inputCodePage_ = codePage == 0 ? 936 : static_cast<int>(codePage);
    }
#else
    (void)encoding;
#endif
}

std::string StdConsoleIO::toConsole(std::string_view utf8) const {
#ifdef _WIN32
    if (outputCodePage_ == CP_UTF8 || outputCodePage_ == 0) {
        return std::string(utf8);
    }
    return wideToCodePage(utf8ToWide(utf8), outputCodePage_);
#else
    return std::string(utf8);
#endif
}

std::string StdConsoleIO::fromConsole(std::string_view native) const {
#ifdef _WIN32
    if (inputCodePage_ == CP_UTF8 || inputCodePage_ == 0) {
        return std::string(native);
    }
    return codePageToUtf8(native, inputCodePage_);
#else
    return std::string(native);
#endif
}

void StdConsoleIO::write(std::string_view text) {
    const std::string converted = toConsole(text);
    std::cout.write(converted.data(), static_cast<std::streamsize>(converted.size()));
    std::cout.flush();
}

void StdConsoleIO::writeLine(std::string_view text) {
    write(text);
    write("\n");
}

std::string StdConsoleIO::readLine(std::string_view prompt) {
    write(prompt);
    std::string line;
    if (!std::getline(std::cin, line)) {
        eof_ = true;
        return {};
    }
    return fromConsole(line);
}

std::string StdConsoleIO::readPassword(std::string_view prompt) {
#ifdef _WIN32
    if (!isConsoleFile(stdin)) {
        return readLine(prompt);
    }
    write(prompt);
    std::string password;
    while (true) {
        const int ch = _getch();
        if (ch == 13) {
            writeLine("");
            break;
        }
        if (ch == 8) {
            if (!password.empty()) {
                password.pop_back();
                write("\b \b");
            }
            continue;
        }
        if (ch == 3) {
            return {};
        }
        if (ch >= 32 && ch <= 126) {
            password.push_back(static_cast<char>(ch));
            write("*");
        }
    }
    return fromConsole(password);
#else
    return readLine(prompt);
#endif
}

}  // namespace ledger::presentation
