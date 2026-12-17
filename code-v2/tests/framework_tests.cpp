#include <cstdio>
#include <iostream>
#include <string>

#include "ledger/core/money.h"
#include "ledger/core/timestamp.h"
#include "ledger/application/services.h"
#include "ledger/domain/authorization.h"
#include "ledger/domain/budget_state_machine.h"
#include "ledger/infrastructure/seed.h"
#include "ledger/infrastructure/sha256_password_hasher.h"
#include "ledger/infrastructure/sqlite_database.h"
#include "ledger/infrastructure/sqlite_unit_of_work.h"
#include "ledger/infrastructure/system_clock.h"

using namespace ledger;

namespace {

int failures = 0;

void check(bool condition, const std::string& name) {
    if (condition) {
        std::cout << "[ok] " << name << "\n";
    } else {
        std::cerr << "[FAIL] " << name << "\n";
        ++failures;
    }
}

domain::User employee(int id) {
    domain::User user;
    user.id = id;
    user.role = domain::Role::Employee;
    user.active = true;
    return user;
}

}  // namespace

int main() {
    auto money = core::Money::parse("1,234.56");
    check(money.hasValue(), "Money::parse 合法金额");
    if (money) {
        check(money.value().cents() == 123456, "Money::parse 转分");
        check(money.value().format() == "1,234.56", "Money::format");
    }
    auto badMoney = core::Money::parse("1.234");
    check(!badMoney, "Money::parse 拒绝三位小数");
    check(badMoney.error().code == core::ErrorCode::Validation,
          "Money 错误类型为 Validation");

    auto timestamp = core::Timestamp::parse("2026-01-02");
    check(timestamp.hasValue(), "Timestamp::parse 日期");
    if (timestamp) {
        check(timestamp.value().toString() == "2026-01-02 00:00:00",
              "Timestamp 补全到秒");
    }
    auto range = core::parseTimeRange("2026-01-01", "2026-01-31");
    check(range.hasValue(), "parseTimeRange 成功");
    if (range) {
        check(range.value().start == "2026-01-01 00:00:00" &&
                  range.value().end == "2026-01-31 23:59:59",
              "parseTimeRange 日期范围补全");
    }

    auto approved = domain::BudgetStateMachine::approve(domain::BudgetStatus::Pending);
    check(approved.hasValue() && approved.value() == domain::BudgetStatus::Approved,
          "待审批可以批准");
    auto duplicateApprove =
        domain::BudgetStateMachine::approve(domain::BudgetStatus::Approved);
    check(!duplicateApprove &&
              duplicateApprove.error().code == core::ErrorCode::Conflict,
          "已批准不能重复批准");

    domain::Budget budget;
    budget.amount = core::Money::fromCents(50000);
    budget.status = domain::BudgetStatus::Approved;
    budget.executed = core::Money::fromCents(0);
    auto status0 = domain::BudgetStateMachine::fromExecution(budget);
    check(status0.hasValue() && status0.value() == domain::BudgetStatus::Approved,
          "执行额为 0 时保持已批准");
    budget.executed = core::Money::fromCents(20000);
    auto status1 = domain::BudgetStateMachine::fromExecution(budget);
    check(status1.hasValue() && status1.value() == domain::BudgetStatus::Partial,
          "部分执行");
    budget.executed = core::Money::fromCents(50000);
    auto status2 = domain::BudgetStateMachine::fromExecution(budget);
    check(status2.hasValue() && status2.value() == domain::BudgetStatus::Executed,
          "达到额度为已执行");

    domain::User alice = employee(1);
    domain::User boss = employee(2);
    boss.role = domain::Role::Boss;
    domain::User finance = employee(3);
    finance.role = domain::Role::Finance;

    check(domain::AuthorizationPolicy::allows(
              alice, domain::Permission::UpdateOwnRecord, 1),
          "员工可以修改自己的记录");
    check(!domain::AuthorizationPolicy::allows(
              alice, domain::Permission::UpdateOwnRecord, 2),
          "员工不能修改他人记录");
    check(domain::AuthorizationPolicy::allows(
              boss, domain::Permission::ReviewBudget),
          "老板可以审批预算");
    check(!domain::AuthorizationPolicy::allows(
              finance, domain::Permission::ReviewBudget),
          "财务不能审批预算");
    check(!domain::AuthorizationPolicy::allows(
              alice, domain::Permission::ViewAllRecords),
          "员工不能查看全部记录");

    auto database = infrastructure::SqliteDatabase::open("data/framework-test.db");
    check(database.hasValue(), "SQLite 打开并初始化 schema");
    if (database) {
        auto factory = std::make_shared<infrastructure::SqliteUnitOfWorkFactory>(
            database.value());
        auto unitOfWork = factory->create();
        check(unitOfWork.hasValue(), "UnitOfWork 创建");
        if (unitOfWork) {
            auto begin = unitOfWork.value()->begin();
            check(begin.hasValue(), "事务开始");
            auto rollback = unitOfWork.value()->rollback();
            check(rollback.hasValue(), "事务回滚");
        }
    }
    std::remove("data/framework-test.db");

    const std::string integrationPath = "data/integration-test.db";
    std::remove(integrationPath.c_str());
    {
        auto integrationDb =
            infrastructure::SqliteDatabase::open(integrationPath);
        check(integrationDb.hasValue(), "集成测试数据库打开");
        if (integrationDb) {
            auto factory =
                std::make_shared<infrastructure::SqliteUnitOfWorkFactory>(
                    integrationDb.value());
            infrastructure::Sha256PasswordHasher hasher;
            infrastructure::SystemClock clock;
            auto seeded = infrastructure::seedDefaults(*factory, hasher, clock);
            check(seeded.hasValue(), "默认账户和项目种子数据");

            application::ApplicationServices services(*factory, hasher, clock);
            auto boss = services.auth().login({"boss", "Boss@123"});
            auto finance = services.auth().login({"finance", "Finance@123"});
            auto alice = services.auth().login({"alice", "Alice@123"});
            auto bob = services.auth().login({"bob", "Bob@123"});
            check(boss.hasValue() && finance.hasValue() && alice.hasValue() &&
                      bob.hasValue(),
                  "默认账户可登录");
            if (boss && finance && alice && bob) {
                const domain::User bossUser = boss.value().user;
                const domain::User financeUser = finance.value().user;
                const domain::User aliceUser = alice.value().user;
                const domain::User bobUser = bob.value().user;
                auto projects = services.admin().listProjects(aliceUser);
                check(projects.hasValue() && !projects.value().empty(),
                      "员工可以读取项目");
                const auto projectId = projects.value().front().id;

                auto income = services.records().createRecord(
                    aliceUser,
                    {"工资", "1000", clock.now().toString(), "本月工资",
                     std::nullopt});
                auto expense = services.records().createRecord(
                    aliceUser,
                    {"差旅", "-200", clock.now().toString(), "客户拜访",
                     std::nullopt});
                check(income.hasValue() && expense.hasValue(), "员工新增收支");
                auto balance =
                    services.records().employeeBalance(aliceUser, aliceUser.id);
                check(balance.hasValue() && balance.value().cents() == 80000,
                      "员工余额为 800.00");

                auto budget = services.budgets().submitBudget(
                    aliceUser, {projectId, "500", "客户会议差旅"});
                check(budget.hasValue() &&
                          budget.value().budget.status == domain::BudgetStatus::Pending,
                      "预算初始为待审批");

                auto financeReview = services.budgets().reviewBudget(
                    financeUser,
                    {budget.value().budget.id, domain::ApprovalDecision::Approved, ""});
                check(!financeReview &&
                          financeReview.error().code ==
                              core::ErrorCode::PermissionDenied,
                      "财务不能审批预算");
                auto approved = services.budgets().reviewBudget(
                    bossUser,
                    {budget.value().budget.id, domain::ApprovalDecision::Approved,
                     "同意"});
                check(approved.hasValue() &&
                          approved.value().budget.status ==
                              domain::BudgetStatus::Approved,
                      "老板批准预算");
                auto repeatApproval = services.budgets().reviewBudget(
                    bossUser,
                    {budget.value().budget.id, domain::ApprovalDecision::Approved,
                     "重复"});
                check(!repeatApproval &&
                          repeatApproval.error().code == core::ErrorCode::Conflict,
                      "重复审批被拒绝");

                auto linkedExpense = services.records().createRecord(
                    aliceUser,
                    {"差旅", "-200", clock.now().toString(), "预算内机票",
                     budget.value().budget.id});
                check(linkedExpense.hasValue(), "关联预算支出");
                auto secondExpense = services.records().createRecord(
                    aliceUser,
                    {"采购", "-300", clock.now().toString(), "预算内采购",
                     budget.value().budget.id});
                check(secondExpense.hasValue(), "第二笔关联支出");

                auto budgetList = services.budgets().queryBudgets(bossUser, {});
                check(budgetList.hasValue(), "老板查询预算");
                if (budgetList) {
                    bool found = false;
                    for (const auto& item : budgetList.value()) {
                        if (item.budget.id == budget.value().budget.id) {
                            found = true;
                            check(item.budget.status == domain::BudgetStatus::Executed &&
                                      item.budget.executed.cents() == 50000,
                                  "预算累计达到额度后已执行");
                        }
                    }
                    check(found, "预算列表包含目标申请");
                }

                auto updatedExpense = services.records().updateRecord(
                    aliceUser,
                    {secondExpense.value().record.id, "采购", "-100",
                     clock.now().toString(), "预算内采购改小",
                     budget.value().budget.id});
                check(updatedExpense.hasValue(), "修改关联支出");
                auto budgetAfterUpdate =
                    services.budgets().queryBudgets(bossUser, {});
                if (budgetAfterUpdate) {
                    for (const auto& item : budgetAfterUpdate.value()) {
                        if (item.budget.id == budget.value().budget.id) {
                            check(item.budget.status == domain::BudgetStatus::Partial &&
                                      item.budget.executed.cents() == 30000,
                                  "修改支出后预算回到部分执行");
                        }
                    }
                }

                auto stats = services.analytics().stats(
                    aliceUser, {"", "", std::nullopt, std::nullopt, "", "employee"});
                check(stats.hasValue() && stats.value().net.cents() == 50000,
                      "员工统计净额正确");
                auto company = services.analytics().companyBalance(bossUser);
                check(company.hasValue() && company.value().cents() == 50000,
                      "公司余额与统计一致");

                auto financeRecord = services.records().createRecord(
                    financeUser,
                    {"工资", "10", clock.now().toString(), "财务越权", std::nullopt});
                check(!financeRecord &&
                          financeRecord.error().code ==
                              core::ErrorCode::PermissionDenied,
                      "财务不能新增收支记录");
                auto aliceAccounts = services.admin().listUsers(aliceUser);
                check(!aliceAccounts &&
                          aliceAccounts.error().code ==
                              core::ErrorCode::PermissionDenied,
                      "员工不能管理账户");

                auto report = services.reports().createReport(
                    financeUser,
                    {{income.value().record.id, expense.value().record.id},
                     "请核查凭证"});
                check(report.hasValue(), "财务提交异常报告");
                auto reports = services.reports().queryReports(bossUser);
                check(reports.hasValue() && !reports.value().empty(),
                      "老板可以查看异常报告");
                auto duplicateReport = services.reports().createReport(
                    financeUser,
                    {{income.value().record.id, expense.value().record.id},
                     "请核查凭证"});
                check(!duplicateReport &&
                          duplicateReport.error().code ==
                              core::ErrorCode::DuplicateRequest,
                      "重复异常报告被拒绝");

                auto logs = services.logs().queryLogs(bossUser, {});
                check(logs.hasValue() && logs.value().size() > 10,
                      "关键操作产生日志");
                auto employeeLogs = services.logs().queryLogs(aliceUser, {});
                check(employeeLogs.hasValue(), "员工可以查看自己的日志");
                for (const auto& log : employeeLogs.value()) {
                    check(log.actorId.has_value() &&
                              *log.actorId == aliceUser.id,
                          "员工日志范围仅本人");
                }

                auto charlie = services.admin().createUser(
                    bossUser, {"charlie", "Charlie@123", "赵小刚",
                                   domain::Role::Employee, 2});
                check(charlie.hasValue(), "老板创建账户");
                auto charlieLogin =
                    services.auth().login({"charlie", "Charlie@123"});
                check(charlieLogin.hasValue(), "新建账户可登录");
                auto updatedCharlie = services.admin().updateUser(
                    bossUser,
                    {charlie.value().id, "赵小刚改", domain::Role::Finance, 3,
                     true, "NewCharlie@123"});
                check(updatedCharlie.hasValue(), "老板修改账户权限和密码");
                auto charlieNewLogin =
                    services.auth().login({"charlie", "NewCharlie@123"});
                check(charlieNewLogin.hasValue(), "修改密码后可用新密码登录");

                auto dave = services.auth().registerUser(
                    {"dave", "Dave@123", domain::Role::Employee});
                check(dave.hasValue() && dave.value().accountLevel == 1,
                      "注册员工账户");
                auto daveLogin = services.auth().login({"dave", "Dave@123"});
                check(daveLogin.hasValue(), "注册账户可登录");
                auto registerBoss = services.auth().registerUser(
                    {"malicious", "Malicious@123", domain::Role::Boss});
                check(!registerBoss &&
                          registerBoss.error().code ==
                              core::ErrorCode::PermissionDenied,
                      "公开注册不能创建老板账户");
                auto registerFinance = services.auth().registerUser(
                    {"malicious2", "Malicious@123", domain::Role::Finance});
                check(!registerFinance &&
                          registerFinance.error().code ==
                              core::ErrorCode::PermissionDenied,
                      "公开注册不能创建财务账户");

                auto financeList = services.admin().listUsers(financeUser);
                check(!financeList &&
                          financeList.error().code ==
                              core::ErrorCode::PermissionDenied,
                      "财务不能管理账户");

                auto alicePriority = services.budgets().submitBudget(
                    aliceUser,
                    {projects.value().front().id, "100", "优先级测试 A"});
                auto bobPriority = services.budgets().submitBudget(
                    bobUser,
                    {projects.value().back().id, "100", "优先级测试 B"});
                check(alicePriority.hasValue() && bobPriority.hasValue(),
                      "创建优先级测试预算");
                auto priority = services.budgets().pendingPriority(bossUser);
                check(priority.hasValue() && !priority.value().empty(),
                      "待审批优先级列表非空");
                if (priority) {
                    check(priority.value().front().applicantName == "张小明",
                          "优先级高分申请排在前面");
                }
            }
        }
    }
    std::remove(integrationPath.c_str());

    if (failures == 0) {
        std::cout << "\n全部测试通过。\n";
        return 0;
    }
    std::cerr << "\n失败数：" << failures << "\n";
    return 1;
}
