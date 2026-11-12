#include <cstdio>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "common.h"
#include "security.h"
#include "services.h"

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

template <typename Exception, typename Function>
void expectThrows(Function function, const std::string& name) {
    try {
        function();
    } catch (const Exception&) {
        check(true, name);
        return;
    } catch (const std::exception& error) {
        std::cerr << "[FAIL] " << name << "：抛出了其他异常 " << error.what() << "\n";
        ++failures;
        return;
    }
    std::cerr << "[FAIL] " << name << "：没有抛出异常\n";
    ++failures;
}

std::string key(const std::string& name) {
    return name + "-" + makeRequestKey();
}

}  // namespace

int main() {
    const std::string databasePath = "data/test_ledger.db";
    std::remove(databasePath.c_str());

    check(security::sha256("abc") ==
              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "SHA-256 已知向量");
    check(parseMoneyCents("1,234.56", "金额") == 123456, "金额解析");
    check(formatMoney(-5) == "-0.05", "金额格式化");
    check(normalizeTimestamp("2026-01-02", "时间") == "2026-01-02 00:00:00",
          "日期补全");
    const auto range = normalizeDateRange("2026-01-01", "2026-01-31");
    check(range.first == "2026-01-01 00:00:00" &&
              range.second == "2026-01-31 23:59:59",
          "查询日期范围");

    {
        Application app(databasePath, false);
        User boss = app.auth().login("boss", "Boss@123");
        User finance = app.auth().login("finance", "Finance@123");
        User alice = app.auth().login("alice", "Alice@123");
        User bob = app.auth().login("bob", "Bob@123");

        check(boss.role == Role::Boss && boss.accountLevel == 3, "老板种子账户");
        check(finance.role == Role::Finance, "财务种子账户");
        check(alice.role == Role::Employee, "员工种子账户");

        expectThrows<AuthenticationError>(
            [&]() { app.auth().login("alice", "wrong-password"); },
            "错误密码被拒绝");

        const User charlie = app.admin().createUser(
            boss, "charlie", "Charlie@123", "赵小刚", Role::Employee, 3,
            key("create-user"));
        check(charlie.username == "charlie" && charlie.accountLevel == 3,
              "老板创建账户");
        const User charlieLogin = app.auth().login("charlie", "Charlie@123");
        check(charlieLogin.id == charlie.id, "新账户可登录");

        const User dave = app.auth().registerUser(
            "dave", "Dave@123", Role::Employee, key("register-dave"));
        check(dave.username == "dave" && dave.accountLevel == 1,
              "注册接口创建员工账户");
        const User daveLogin = app.auth().login("dave", "Dave@123");
        check(daveLogin.id == dave.id, "注册账户可登录");
        expectThrows<ConflictError>(
            [&]() {
                app.auth().registerUser("dave", "Other@123", Role::Employee,
                                        key("register-dup"));
            },
            "重复用户名注册被拒绝");
        const User registeredBoss = app.auth().registerUser(
            "boss2", "Boss2@123", Role::Boss, key("register-boss"));
        check(registeredBoss.accountLevel == 3, "注册权限对应默认账户级别");

        expectThrows<PermissionDenied>(
            [&]() {
                app.admin().createUser(alice, "eve", "Eve@123", "越权账户",
                                       Role::Employee, 1, key("bad-user"));
            },
            "员工不能创建账户");

        // 模拟“插入阶段失败”：created_by 指向不存在的用户，触发外键失败。
        // 事务必须完整回滚，随后同名重试应当成功。
        User fakeBoss = boss;
        fakeBoss.id = 999999;
        expectThrows<AppError>(
            [&]() {
                app.admin().createUser(fakeBoss, "ghost", "Ghost@123", "Ghost",
                                       Role::Employee, 1, key("ghost-fail"));
            },
            "创建过程中的数据库错误被回滚");
        const std::string sameKey = key("ghost-same-key");
        expectThrows<AppError>(
            [&]() {
                app.admin().createUser(fakeBoss, "ghost2", "Ghost2@123", "Ghost2",
                                       Role::Employee, 1, sameKey);
            },
            "同一请求键在失败时被回滚");
        const User ghost = app.admin().createUser(
            boss, "ghost2", "Ghost2@123", "Ghost2", Role::Employee, 1,
            sameKey);
        check(ghost.username == "ghost2", "失败后同名同键重试成功");

        const User updatedGhost = app.admin().updateUser(
            boss, ghost.id, "Ghost2 改名", Role::Finance, 3, true,
            "GhostNew@123", key("update-ghost"));
        check(updatedGhost.role == Role::Finance && updatedGhost.accountLevel == 3,
              "老板修改账户权限");
        const User ghostNewLogin = app.auth().login("ghost2", "GhostNew@123");
        check(ghostNewLogin.id == ghost.id, "修改密码后可用新密码登录");
        expectThrows<PermissionDenied>(
            [&]() {
                app.admin().updateUser(alice, ghost.id, "越权修改", Role::Employee,
                                       1, true, "", key("bad-update"));
            },
            "员工不能修改账户");
        expectThrows<ValidationError>(
            [&]() {
                app.admin().updateUser(boss, boss.id, boss.fullName, Role::Employee,
                                       boss.accountLevel, true, "",
                                       key("self-demote"));
            },
            "老板不能取消自己的权限");

        const Project projectMarketing = app.admin().listProjects(boss)[0];
        const Project projectResearch = app.admin().listProjects(boss)[1];
        const Project projectAdmin = app.admin().listProjects(boss)[2];
        const Project projectTest = app.admin().createProject(
            boss, "PRJ-004", "测试项目", 3, key("create-project"));
        check(projectTest.code == "PRJ-004", "老板创建项目");
        const Project renamedProject = app.admin().updateProject(
            boss, projectTest.id, "测试项目改名", 2, key("update-project"));
        check(renamedProject.name == "测试项目改名" && renamedProject.level == 2,
              "老板修改项目");

        expectThrows<PermissionDenied>(
            [&]() {
                app.admin().createProject(alice, "PRJ-005", "越权项目", 1,
                                          key("bad-project"));
            },
            "员工不能创建项目");

        const Record salary = app.records().create(
            alice, "工资", "1000", "2026-01-01 09:00:00", "本月工资",
            std::nullopt, key("record-salary"));
        const Record travel = app.records().create(
            alice, "差旅", "-200", "2026-01-02 10:00:00", "客户拜访",
            std::nullopt, key("record-travel"));
        const Record bobOffice = app.records().create(
            bob, "办公", "-50", "2026-01-03 11:00:00", "办公用品",
            std::nullopt, key("record-bob"));
        check(app.records().employeeBalance(alice, alice.id) == 80000,
              "员工余额按有符号金额汇总");
        check(app.records().employeeBalance(bob, bob.id) == -5000,
              "负余额允许");

        expectThrows<PermissionDenied>(
            [&]() { app.records().get(alice, bobOffice.id); },
            "员工不能查看他人记录");

        const Record updatedTravel = app.records().update(
            alice, travel.id, "差旅", "-300", travel.occurredAt, "客户拜访与餐费",
            std::nullopt, key("record-travel-update"));
        check(updatedTravel.amountCents == -30000 &&
                  app.records().employeeBalance(alice, alice.id) == 70000,
              "修改记录后余额同步");

        expectThrows<PermissionDenied>(
            [&]() {
                app.records().create(finance, "工资", "10", "2026-01-01 09:00:00",
                                     "财务不能记账", std::nullopt,
                                     key("bad-record"));
            },
            "财务不能新增收支记录");

        const Budget budget = app.budgets().submit(
            alice, projectMarketing.id, "500", "市场活动差旅",
            key("budget-submit"));
        check(budget.status == BudgetStatus::Pending, "预算初始状态为待审批");

        expectThrows<PermissionDenied>(
            [&]() { app.budgets().approve(finance, budget.id, "同意", key("bad-approve")); },
            "财务不能审批预算");

        const Budget approved = app.budgets().approve(
            boss, budget.id, "同意，按预算执行", key("budget-approve"));
        check(approved.status == BudgetStatus::Approved, "老板批准预算");
        expectThrows<ConflictError>(
            [&]() { app.budgets().approve(boss, budget.id, "重复", key("again")); },
            "重复审批被拒绝");

        const Budget rejectedBudget = app.budgets().submit(
            bob, projectResearch.id, "300", "研发物料", key("budget-reject"));
        expectThrows<ValidationError>(
            [&]() { app.budgets().reject(boss, rejectedBudget.id, "", key("bad-reject")); },
            "拒绝理由必填");
        const Budget rejected = app.budgets().reject(
            boss, rejectedBudget.id, "预算依据不足", key("budget-reject-ok"));
        check(rejected.status == BudgetStatus::Rejected, "老板拒绝预算");
        expectThrows<ConflictError>(
            [&]() { app.budgets().approve(boss, rejected.id, "翻案", key("flip")); },
            "已拒绝预算不能转为已批准");

        const Budget priorityAlice = app.budgets().submit(
            alice, projectResearch.id, "100", "优先级测试 A", key("priority-a"));
        const Budget priorityCharlie = app.budgets().submit(
            charlie, projectMarketing.id, "100", "优先级测试 C", key("priority-c"));
        const Budget priorityBob = app.budgets().submit(
            bob, projectAdmin.id, "100", "优先级测试 B", key("priority-b"));
        const auto priorityList = app.budgets().pendingPriority(boss);
        check(!priorityList.empty() && priorityList[0].id == priorityCharlie.id,
              "优先级分数与账户级别排序");
        bool sawAlice = false;
        bool sawBob = false;
        for (const Budget& item : priorityList) {
            if (item.id == priorityAlice.id) {
                sawAlice = true;
            }
            if (item.id == priorityBob.id) {
                sawBob = true;
            }
        }
        check(sawAlice && sawBob, "待审批优先级列表包含全部申请");

        expectThrows<ValidationError>(
            [&]() {
                app.records().create(alice, "差旅", "10", "2026-01-04 10:00:00",
                                     "正数不能关联预算", approved.id,
                                     key("positive-budget-link"));
            },
            "正数记录不能关联预算");

        const Record linkedOne = app.records().create(
            alice, "差旅", "-200", "2026-01-04 10:00:00", "预算内支出 1",
            approved.id, key("linked-1"));
        Budget afterFirst = app.budgets().get(boss, approved.id);
        check(afterFirst.status == BudgetStatus::Partial &&
                  afterFirst.executedCents == 20000,
              "首笔支出后进入部分执行");

        const Record linkedTwo = app.records().create(
            alice, "采购", "-350", "2026-01-05 10:00:00", "预算内支出 2",
            approved.id, key("linked-2"));
        Budget afterSecond = app.budgets().get(boss, approved.id);
        check(afterSecond.status == BudgetStatus::Executed &&
                  afterSecond.executedCents == 55000,
              "累计支出达到额度后进入已执行");

        app.records().update(
            alice, linkedTwo.id, "采购", "-100", linkedTwo.occurredAt,
            "预算内支出 2 改小", approved.id, key("linked-2-update"));
        Budget afterShrink = app.budgets().get(boss, approved.id);
        check(afterShrink.status == BudgetStatus::Partial &&
                  afterShrink.executedCents == 30000,
              "修改支出后预算执行额重算");

        app.records().update(
            alice, linkedOne.id, "差旅", "-200", linkedOne.occurredAt,
            "解除预算关联", std::nullopt, key("linked-1-unlink"));
        app.records().update(
            alice, linkedTwo.id, "采购", "-100", linkedTwo.occurredAt,
            "解除预算关联", std::nullopt, key("linked-2-unlink"));
        Budget afterUnlink = app.budgets().get(boss, approved.id);
        check(afterUnlink.status == BudgetStatus::Approved &&
                  afterUnlink.executedCents == 0,
              "解除全部关联后回到已批准");

        RecordFilter expenseFilter;
        expenseFilter.employeeId = alice.id;
        expenseFilter.direction = "expense";
        expenseFilter.minAmountCents = 10000;
        const auto expenses = app.records().list(boss, expenseFilter);
        check(!expenses.empty(), "多条件查询返回结果");
        for (const Record& item : expenses) {
            check(item.ownerId == alice.id && item.amountCents <= -10000,
                  "查询条件生效");
        }

        const StatsResult stats = app.analytics().stats(
            boss, "", "", std::nullopt, std::nullopt, "", "employee");
        check(stats.summary.count >= 4, "统计记录数");
        check(stats.summary.netCents ==
                  app.analytics().companyBalance(boss),
              "统计净额与公司余额一致");

        const AnomalyReport report = app.reports().create(
            finance, {salary.id, updatedTravel.id}, "请核查这两笔记录的凭证",
            key("report"));
        check(report.recordIds.size() == 2, "财务提交异常报告");
        expectThrows<DuplicateRequest>(
            [&]() {
                app.reports().create(finance, {salary.id, updatedTravel.id},
                                     "请核查这两笔记录的凭证", key("report-dup"));
            },
            "重复异常报告被拒绝");
        expectThrows<PermissionDenied>(
            [&]() {
                app.reports().create(alice, {salary.id}, "员工越权报告",
                                     key("bad-report"));
            },
            "员工不能提交异常报告");
        check(app.reports().list(boss).size() >= 1, "老板可以查看异常报告");
        check(app.reports().list(finance).size() >= 1, "财务可以查看自己的报告");

        const auto aliceLogs = app.logs().list(alice, LogFilter{});
        check(!aliceLogs.empty(), "员工可以查看自己的日志");
        for (const OperationLog& log : aliceLogs) {
            check(log.actorId.has_value() && *log.actorId == alice.id,
                  "员工日志范围仅本人");
        }
        const auto bossLogs = app.logs().list(boss, LogFilter{});
        check(bossLogs.size() > aliceLogs.size(), "老板可以查看全部日志");

        const std::string idempotentKey = key("idem");
        app.records().create(alice, "其他", "1", "2026-01-06 10:00:00",
                             "幂等测试", std::nullopt, idempotentKey);
        expectThrows<DuplicateRequest>(
            [&]() {
                app.records().create(alice, "其他", "1", "2026-01-06 10:00:00",
                                     "幂等测试", std::nullopt, idempotentKey);
            },
            "相同请求键被拒绝");
    }

    std::remove(databasePath.c_str());

    const std::string demoPath = "data/test_demo.db";
    std::remove(demoPath.c_str());
    {
        Application demoApp(demoPath, true);
        User demoBoss = demoApp.auth().login("boss", "Boss@123");
        check(demoApp.analytics().companyBalance(demoBoss) != 0,
              "演示数据写入成功");
    }
    std::remove(demoPath.c_str());

    if (failures == 0) {
        std::cout << "\n全部测试通过。\n";
        return 0;
    }
    std::cerr << "\n失败数：" << failures << "\n";
    return 1;
}
