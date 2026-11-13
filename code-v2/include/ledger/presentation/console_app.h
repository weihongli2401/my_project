#pragma once

#include <string>

#include "ledger/application/services.h"
#include "ledger/presentation/console_io.h"

namespace ledger::presentation {

// 框架阶段的控制台外壳：验证编码、组合根和模块装配，不执行真实业务。
// 后续把登录/员工/老板/财务菜单接到 application 服务上。
class ConsoleApp {
public:
    ConsoleApp(ConsoleIO& io,
               application::ApplicationServices& services,
               std::string version,
               std::string databasePath,
               bool databaseReady);

    int run();

private:
    void printBanner() const;
    void printStatus() const;
    void printModules() const;
    void printNextSteps() const;

    ConsoleIO& io_;
    application::ApplicationServices& services_;
    std::string version_;
    std::string databasePath_;
    bool databaseReady_;
};

}  // namespace ledger::presentation
