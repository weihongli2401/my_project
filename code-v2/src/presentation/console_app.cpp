#include "ledger/presentation/console_app.h"

#include <utility>

namespace ledger::presentation {

ConsoleApp::ConsoleApp(ConsoleIO& io,
                       application::ApplicationServices& services,
                       std::string version,
                       std::string databasePath,
                       bool databaseReady)
    : io_(io),
      services_(services),
      version_(std::move(version)),
      databasePath_(std::move(databasePath)),
      databaseReady_(databaseReady) {}

int ConsoleApp::run() {
    printBanner();
    printStatus();
    printModules();
    printNextSteps();
    return 0;
}

void ConsoleApp::printBanner() const {
    io_.writeLine("============================================================");
    io_.writeLine("             多人共享记账系统 v2 · 框架阶段");
    io_.writeLine("============================================================");
}

void ConsoleApp::printStatus() const {
    io_.writeLine("版本：" + version_);
    io_.writeLine("数据库：" + databasePath_ +
                  (databaseReady_ ? "（已打开并建表）" : "（未就绪）"));
    io_.writeLine("当前阶段：框架已装配，业务用例返回 NotImplemented。");
    io_.writeLine("说明：这不是可用的业务版本，只用于验证分层和编译。");
    io_.writeLine("");
}

void ConsoleApp::printModules() const {
    io_.writeLine("已装配模块：");
    io_.writeLine("  1. AuthService         登录 / 注册 / 登出");
    io_.writeLine("  2. AdminService        账户 / 项目管理");
    io_.writeLine("  3. RecordService       收支记录 / 余额");
    io_.writeLine("  4. BudgetService       预算提交 / 审批 / 执行");
    io_.writeLine("  5. ReportService       财务异常报告");
    io_.writeLine("  6. AnalyticsService    查询 / 统计 / 公司余额");
    io_.writeLine("  7. LogService          操作日志查询");
    io_.writeLine("");
    (void)services_;
}

void ConsoleApp::printNextSteps() const {
    io_.writeLine("下一步按垂直切片实现：");
    io_.writeLine("  认证/账户 -> 收支/余额 -> 预算/执行 -> 财务/统计/日志 -> 控制台菜单");
    io_.writeLine("");
    io_.writeLine("框架自检：ledger_v2 --check");
    io_.writeLine("完整设计：docs/02-architecture.md、docs/05-file-class-function-reference.md");
}

}  // namespace ledger::presentation
