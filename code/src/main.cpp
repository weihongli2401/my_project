#include <iostream>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

#include "console_ui.h"
#include "services.h"

namespace {

void printHelp() {
    std::cout << "多人共享记账系统（实验三 C++ 实现）\n\n";
    std::cout << "用法：ledger_app [选项]\n";
    std::cout << "  --db <路径>   指定 SQLite 数据库文件，默认 data/ledger.db\n";
    std::cout << "  --demo        首次创建数据库时写入演示数据\n";
    std::cout << "  --help        显示帮助\n";
    std::cout << "  --version     显示版本\n\n";
    std::cout << "首次运行会创建默认账户：\n";
    std::cout << "  老板   boss / Boss@123\n";
    std::cout << "  财务   finance / Finance@123\n";
    std::cout << "  员工   alice / Alice@123\n";
    std::cout << "  员工   bob / Bob@123\n";
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    std::string databasePath = "data/ledger.db";
    bool demo = false;

    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--help" || argument == "-h") {
            printHelp();
            return 0;
        }
        if (argument == "--version") {
            std::cout << "ledger_app 1.0.0\n";
            return 0;
        }
        if (argument == "--demo") {
            demo = true;
            continue;
        }
        if (argument == "--db") {
            if (i + 1 >= argc) {
                std::cerr << "--db 后面需要数据库路径。\n";
                return 2;
            }
            databasePath = argv[++i];
            continue;
        }
        std::cerr << "未知参数：" << argument << "\n";
        printHelp();
        return 2;
    }

    try {
        ledger::Application application(databasePath, demo);
        ledger::ConsoleUI ui(application);
        return ui.run();
    } catch (const ledger::AppError& error) {
        std::cerr << "[错误] " << error.what() << "\n";
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "[异常] " << error.what() << "\n";
        return 1;
    }
}
