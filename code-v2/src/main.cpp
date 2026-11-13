#include <iostream>
#include <memory>
#include <string>

#include "ledger/application/services.h"
#include "ledger/infrastructure/sqlite_database.h"
#include "ledger/infrastructure/sqlite_unit_of_work.h"
#include "ledger/infrastructure/stub_password_hasher.h"
#include "ledger/infrastructure/system_clock.h"
#include "ledger/presentation/console_app.h"
#include "ledger/presentation/console_io.h"

using namespace ledger;

namespace {

constexpr const char* kVersion = "1.0.0-framework";

void printHelp(presentation::ConsoleIO& io) {
    io.writeLine("多人共享记账系统 v2（框架阶段）");
    io.writeLine("");
    io.writeLine("用法：ledger_v2 [选项]");
    io.writeLine("  --db <路径>        SQLite 文件，默认 data/ledger-v2.db");
    io.writeLine("  --encoding <模式>  auto / utf8 / gbk，默认 auto");
    io.writeLine("  --check            只做数据库和框架自检");
    io.writeLine("  --version          显示版本");
    io.writeLine("  --help             显示帮助");
    io.writeLine("");
    io.writeLine("说明：当前版本只提供框架，业务用例返回 NotImplemented。");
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

    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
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
            databasePath = argv[++i];
            continue;
        }
        if (argument == "--encoding") {
            if (i + 1 >= argc) {
                argumentError = "--encoding 后面需要 auto、utf8 或 gbk。";
                break;
            }
            encodingName = argv[++i];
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

    if (checkOnly) {
        io.writeLine("框架自检通过。");
        io.writeLine(std::string("版本：") + kVersion);
        io.writeLine("数据库：" + databasePath);
        io.writeLine("SQLite schema：已初始化");
        return 0;
    }

    auto factory = std::make_shared<infrastructure::SqliteUnitOfWorkFactory>(
        database.value());
    infrastructure::StubPasswordHasher passwordHasher;
    infrastructure::SystemClock clock;
    application::ApplicationServices services(*factory, passwordHasher, clock);

    presentation::ConsoleApp app(io, services, kVersion, databasePath, true);
    return app.run();
}
