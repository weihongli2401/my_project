#include <iostream>
#include <memory>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

#include "ledger/application/services.h"
#include "ledger/infrastructure/seed.h"
#include "ledger/infrastructure/sha256_password_hasher.h"
#include "ledger/infrastructure/sqlite_database.h"
#include "ledger/infrastructure/sqlite_unit_of_work.h"
#include "ledger/infrastructure/system_clock.h"
#include "ledger/presentation/console_app.h"
#include "ledger/presentation/console_io.h"

using namespace ledger;

namespace {

constexpr const char* kVersion = "1.0.0";

std::string argumentToUtf8(const char* value) {
    if (value == nullptr) {
        return {};
    }
#ifdef _WIN32
    // MinGW 的 argv 通常是系统 ANSI（中文 Windows 为 GBK）；
    // MSYS2/Git Bash 可能已是 UTF-8。先尝试 UTF-8，失败再按 ACP。
    UINT codePage = CP_UTF8;
    int wideLength = MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS, value, -1, nullptr, 0);
    if (wideLength <= 0) {
        codePage = CP_ACP;
        wideLength = MultiByteToWideChar(codePage, 0, value, -1, nullptr, 0);
    }
    if (wideLength <= 0) {
        return std::string(value);
    }
    std::wstring wide(static_cast<std::size_t>(wideLength), L'\0');
    MultiByteToWideChar(codePage, 0, value, -1, wide.data(), wideLength);
    const int utf8Length = WideCharToMultiByte(
        CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (utf8Length <= 0) {
        return std::string(value);
    }
    std::string result(static_cast<std::size_t>(utf8Length - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, result.data(), utf8Length,
                        nullptr, nullptr);
    return result;
#else
    return std::string(value);
#endif
}

void printHelp(presentation::ConsoleIO& io) {
    io.writeLine("多人共享记账系统 v2（控制台版）");
    io.writeLine("");
    io.writeLine("用法：ledger_v2 [选项]");
    io.writeLine("  --db <路径>        SQLite 文件，默认 data/ledger-v2.db");
    io.writeLine("  --encoding <模式>  auto / utf8 / gbk，默认 auto");
    io.writeLine("  --check            数据库、schema 和默认账户自检");
    io.writeLine("  --version          显示版本");
    io.writeLine("  --help             显示帮助");
    io.writeLine("");
    io.writeLine("默认账户：boss/Boss@123、finance/Finance@123、alice/Alice@123、bob/Bob@123");
}

presentation::StdConsoleIO::Encoding parseEncoding(const std::string& value,
                                                   std::string& error) {
    if (value == "auto") {
        return presentation::StdConsoleIO::Encoding::Auto;
    }
    if (value == "utf8") {
        return presentation::StdConsoleIO::Encoding::Utf8;
    }
    if (value == "gbk") {
        return presentation::StdConsoleIO::Encoding::Gbk;
    }
    error = "--encoding 只支持 auto、utf8 或 gbk。";
    return presentation::StdConsoleIO::Encoding::Auto;
}

}  // namespace

int main(int argc, char** argv) {
    std::string databasePath = "data/ledger-v2.db";
    std::string encodingName = "auto";
    bool checkOnly = false;
    bool showHelp = false;
    bool showVersion = false;
    std::string argumentError;

    std::vector<std::string> arguments;
    arguments.reserve(static_cast<std::size_t>(argc));
    for (int i = 0; i < argc; ++i) {
        arguments.push_back(argumentToUtf8(argv[i]));
    }

    for (int i = 1; i < argc; ++i) {
        const std::string argument = arguments[static_cast<std::size_t>(i)];
        if (argument == "--help" || argument == "-h") {
            showHelp = true;
            continue;
        }
        if (argument == "--version") {
            showVersion = true;
            continue;
        }
        if (argument == "--check") {
            checkOnly = true;
            continue;
        }
        if (argument == "--db") {
            if (i + 1 >= argc) {
                argumentError = "--db 后面需要数据库路径。";
                break;
            }
            databasePath = arguments[static_cast<std::size_t>(++i)];
            continue;
        }
        if (argument == "--encoding") {
            if (i + 1 >= argc) {
                argumentError = "--encoding 后面需要 auto、utf8 或 gbk。";
                break;
            }
            encodingName = arguments[static_cast<std::size_t>(++i)];
            continue;
        }
        argumentError = "未知参数：" + argument;
        break;
    }

    std::string encodingError;
    const auto encoding = parseEncoding(encodingName, encodingError);
    presentation::StdConsoleIO io(encoding);

    if (!encodingError.empty()) {
        io.writeLine(encodingError);
        return 2;
    }
    if (!argumentError.empty()) {
        io.writeLine(argumentError);
        printHelp(io);
        return 2;
    }
    if (showHelp) {
        printHelp(io);
        return 0;
    }
    if (showVersion) {
        io.writeLine(std::string("ledger_v2 ") + kVersion);
        return 0;
    }

    auto database = infrastructure::SqliteDatabase::open(databasePath);
    if (!database) {
        io.writeLine("[错误] " + database.error().message);
        return 1;
    }

    auto factory = std::make_shared<infrastructure::SqliteUnitOfWorkFactory>(
        database.value());
    infrastructure::Sha256PasswordHasher passwordHasher;
    infrastructure::SystemClock clock;

    auto seeded = infrastructure::seedDefaults(*factory, passwordHasher, clock);
    if (!seeded) {
        io.writeLine("[错误] " + seeded.error().message);
        return 1;
    }

    if (checkOnly) {
        io.writeLine("自检通过。");
        io.writeLine(std::string("版本：") + kVersion);
        io.writeLine("数据库：" + databasePath);
        io.writeLine("SQLite schema：已初始化");
        io.writeLine("默认账户：" + std::string("boss / Boss@123、finance / Finance@123、alice / Alice@123、bob / Bob@123"));
        return 0;
    }

    application::ApplicationServices services(*factory, passwordHasher, clock);

    presentation::ConsoleApp app(io, services, kVersion, databasePath, true);
    return app.run();
}
