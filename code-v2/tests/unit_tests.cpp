#include <iostream>
#include <string>

#include "ledger/core/money.h"
#include "ledger/core/timestamp.h"
#include "ledger/domain/authorization.h"
#include "ledger/domain/budget_state_machine.h"
#include "ledger/domain/validation.h"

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

domain::User makeUser(domain::Role role, bool active = true) {
    domain::User user;
    user.id = 1;
    user.role = role;
    user.active = active;
    user.accountLevel = domain::defaultAccountLevel(role);
    return user;
}

}  // namespace

int main() {
    // Money 单元
    auto money = core::Money::parse("1,234.56", "金额");
    check(money.hasValue() && money.value().cents() == 123456,
          "U01 Money::parse 千分位与两位小数");
    check(money.hasValue() && money.value().format() == "1,234.56",
          "U02 Money::format 千分位");
    auto negative = core::Money::parse("-20.5", "金额");
    check(negative.hasValue() && negative.value().cents() == -2050,
          "U03 Money::parse 负数");
    auto badMoney = core::Money::parse("1.234", "金额");
    check(!badMoney && badMoney.error().code == core::ErrorCode::Validation,
          "U04 Money::parse 拒绝三位小数");

    // Timestamp 单元
    auto timestamp = core::Timestamp::parse("2026-01-02", "日期");
    check(timestamp.hasValue() &&
              timestamp.value().toString() == "2026-01-02 00:00:00",
          "U05 Timestamp::parse 日期补全");
    auto range = core::parseTimeRange("2026-01-01", "2026-01-31");
    check(range.hasValue() &&
              range.value().start == "2026-01-01 00:00:00" &&
              range.value().end == "2026-01-31 23:59:59",
          "U06 parseTimeRange 起止补全");
    auto badTimestamp = core::Timestamp::parse("2026-02-30", "日期");
    check(!badTimestamp, "U07 Timestamp::parse 拒绝非法日历日期");

    // 预算状态机单元
    auto approve = domain::BudgetStateMachine::approve(
        domain::BudgetStatus::Pending);
    check(approve.hasValue() &&
              approve.value() == domain::BudgetStatus::Approved,
          "U08 待审批 -> 已批准");
    auto reject = domain::BudgetStateMachine::reject(
        domain::BudgetStatus::Pending);
    check(reject.hasValue() &&
              reject.value() == domain::BudgetStatus::Rejected,
          "U09 待审批 -> 已拒绝");
    auto repeat = domain::BudgetStateMachine::approve(
        domain::BudgetStatus::Approved);
    check(!repeat && repeat.error().code == core::ErrorCode::Conflict,
          "U10 已批准不能重复审批");
    auto rejectApproved = domain::BudgetStateMachine::reject(
        domain::BudgetStatus::Approved);
    check(!rejectApproved &&
              rejectApproved.error().code == core::ErrorCode::Conflict,
          "U10a 已批准不能拒绝");

    domain::Budget budget;
    budget.amount = core::Money::fromCents(50000);
    budget.status = domain::BudgetStatus::Approved;
    budget.executed = core::Money::fromCents(0);
    auto zero = domain::BudgetStateMachine::fromExecution(budget);
    check(zero.hasValue() && zero.value() == domain::BudgetStatus::Approved,
          "U11 执行额为 0 -> 已批准");
    budget.executed = core::Money::fromCents(20000);
    auto partial = domain::BudgetStateMachine::fromExecution(budget);
    check(partial.hasValue() &&
              partial.value() == domain::BudgetStatus::Partial,
          "U12 部分执行");
    budget.executed = core::Money::fromCents(60000);
    auto executed = domain::BudgetStateMachine::fromExecution(budget);
    check(executed.hasValue() &&
              executed.value() == domain::BudgetStatus::Executed,
          "U13 超额执行 -> 已执行");
    domain::Budget rejectedBudget;
    rejectedBudget.amount = core::Money::fromCents(50000);
    rejectedBudget.status = domain::BudgetStatus::Rejected;
    auto invalidState =
        domain::BudgetStateMachine::fromExecution(rejectedBudget);
    check(!invalidState &&
              invalidState.error().code == core::ErrorCode::Conflict,
          "U13a 已拒绝状态不能推导执行状态");
    domain::Budget zeroBudget;
    zeroBudget.amount = core::Money::fromCents(0);
    zeroBudget.status = domain::BudgetStatus::Approved;
    auto invalidAmount =
        domain::BudgetStateMachine::fromExecution(zeroBudget);
    check(!invalidAmount &&
              invalidAmount.error().code == core::ErrorCode::Validation,
          "U13b 零额度不能推导执行状态");
    check(!domain::BudgetStateMachine::isReviewFinal(
              domain::BudgetStatus::Pending) &&
              domain::BudgetStateMachine::isReviewFinal(
                  domain::BudgetStatus::Approved),
          "U13c 审批终态判断");

    // 权限矩阵单元
    auto employee = makeUser(domain::Role::Employee);
    auto boss = makeUser(domain::Role::Boss);
    auto finance = makeUser(domain::Role::Finance);
    check(domain::AuthorizationPolicy::allows(
              employee, domain::Permission::UpdateOwnRecord, 1),
          "U14 员工可修改本人记录");
    check(!domain::AuthorizationPolicy::allows(
              employee, domain::Permission::UpdateOwnRecord, 2),
          "U15 员工不能修改他人记录");
    check(domain::AuthorizationPolicy::allows(
              boss, domain::Permission::ReviewBudget),
          "U16 老板可审批预算");
    check(!domain::AuthorizationPolicy::allows(
              finance, domain::Permission::ReviewBudget),
          "U17 财务不能审批预算");
    auto inactiveBoss = makeUser(domain::Role::Boss, false);
    check(!domain::AuthorizationPolicy::allows(
              inactiveBoss, domain::Permission::ReviewBudget),
          "U18 停用账户无权限");

    // 输入校验单元
    auto validUsername = domain::normalizeUsername("alice_01");
    check(validUsername.hasValue(), "U19 合法用户名");
    auto invalidUsername = domain::normalizeUsername("1alice");
    check(!invalidUsername, "U20 非法用户名");
    auto validPassword = domain::validatePassword("secret1");
    check(validPassword.hasValue(), "U21 合法密码");
    auto invalidPassword = domain::validatePassword("123");
    check(!invalidPassword, "U22 过短密码");
    auto projectCode = domain::normalizeProjectCode("prj-001");
    check(projectCode.hasValue() && projectCode.value() == "PRJ-001",
          "U23 项目编号规范化");
    auto level = domain::validateAccountLevel(3);
    check(level.hasValue() && level.value() == 3, "U24 合法级别");
    auto badLevel = domain::validateAccountLevel(4);
    check(!badLevel, "U25 非法级别");

    if (failures == 0) {
        std::cout << "\n单元测试全部通过。\n";
        return 0;
    }
    std::cerr << "\n单元测试失败数：" << failures << "\n";
    return 1;
}
