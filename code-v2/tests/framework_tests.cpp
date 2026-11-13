#include <cstdio>
#include <iostream>
#include <string>

#include "ledger/core/money.h"
#include "ledger/core/timestamp.h"
#include "ledger/domain/authorization.h"
#include "ledger/domain/budget_state_machine.h"
#include "ledger/infrastructure/sqlite_database.h"
#include "ledger/infrastructure/sqlite_unit_of_work.h"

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

    if (failures == 0) {
        std::cout << "\n框架测试全部通过。\n";
        return 0;
    }
    std::cerr << "\n失败数：" << failures << "\n";
    return 1;
}
