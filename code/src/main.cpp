#include <iostream>
#include <string>

#include "console_output.h"
#include "console_ui.h"
#include "services.h"

namespace {

void printHelp() {
    ledger::console::out << "多人共享记账系统（实验三 C++ 实现）\n\n";
    ledger::console::out << "用法：ledger_app [选项]\n";
    ledger::console::out << "  --db <路径>       指定 SQLite 数据库文件，默认 data/ledger.db\n";
    ledger::console::out << "  --demo            首次创建数据库时写入演示数据\n";
    ledger::console::out << "  --encoding <模式> auto / utf8 / gbk，默认 auto\n";
    ledger::console::out << "  --help            显示帮助\n";
    ledger::console::out << "  --version         显示版本\n\n";
    ledger::console::out << "首次运行会创建默认账户：\n";
    ledger::console::out << "  老板   boss / Boss@123\n";
    ledger::console::out << "  财务   finance / Finance@123\n";
    ledger::console::out << "  员工   alice / Alice@123\n";
    ledger::console::out << "  员工   bob / Bob@123\n\n";
    ledger::console::out << "登录页输入 1 可以注册新用户。\n";
}

}  // namespace

int main(int argc, char** argv) {
    std::string databasePath = "data/ledger.db";
    std::string encoding = "auto";
    bool demo = false;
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
        if (argument == "--demo") {
            demo = true;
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
            encoding = argv[++i];
            if (encoding != "auto" && encoding != "utf8" && encoding != "gbk") {
                argumentError = "--encoding 只支持 auto、utf8 或 gbk。";
                break;
            }
            continue;
        }
        argumentError = "未知参数：" + argument;
        break;
    }

    ledger::console::init(encoding);

    if (!argumentError.empty()) {
        ledger::console::err << argumentError << "\n";
        printHelp();
        return 2;
    }
    if (showHelp) {
        printHelp();
        return 0;
    }
    if (showVersion) {
        ledger::console::out << "ledger_app 1.0.0\n";
        return 0;
    }

    try {
        ledger::Application application(databasePath, demo);
        ledger::ConsoleUI ui(application);
        return ui.run();
    } catch (const ledger::AppError& error) {
        ledger::console::err << "[错误] " << error.what() << "\n";
        return 1;
    } catch (const std::exception& error) {
        ledger::console::err << "[异常] " << error.what() << "\n";
        return 1;
    }
}
