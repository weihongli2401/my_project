#include "services.h"

#include <algorithm>
#include <optional>
#include <sstream>

#include "common.h"
#include "row_mappers.h"
#include "validation_helpers.h"

namespace ledger {

namespace {

const char* kBudgetSelect =
    "SELECT b.id, b.applicant_id, u.full_name, u.account_level, "
    "b.project_id, p.name, p.level, b.amount_cents, b.executed_cents, "
    "b.purpose, b.status, b.submitted_at, b.decided_at, d.full_name, "
    "b.rejection_reason, b.created_at, b.updated_at "
    "FROM budgets b "
    "JOIN users u ON u.id = b.applicant_id "
    "JOIN projects p ON p.id = b.project_id "
    "LEFT JOIN users d ON d.id = b.decided_by ";

}  // namespace

BudgetService::BudgetService(Database& database, AuditLogger& audit)
    : database_(database), audit_(audit) {}

Budget BudgetService::submit(const User& actor,
                             long long projectId,
                             const std::string& amount,
                             const std::string& purpose,
                             const std::string& requestKey) {
    requireEmployee(actor);
    const long long amountCents = parseMoneyCents(amount, "申请金额");
    if (amountCents <= 0) {
        throw ValidationError("预算申请金额必须大于 0。");
    }
    const std::string purposeValue = validation::requireText(purpose, "用途说明", 200);

    auto projectQuery = database_.prepare(
        "SELECT id FROM projects WHERE id = ? AND active = 1");
    projectQuery.bind(1, projectId);
    if (!projectQuery.step()) {
        throw ValidationError("请选择一个有效的项目。");
    }

    Transaction transaction(database_);
    consumeRequestKey(database_, requestKey, actor.id, "提交预算");
    const std::string now = nowTimestamp();
    auto insert = database_.prepare(
        "INSERT INTO budgets (applicant_id, project_id, amount_cents, executed_cents, "
        "purpose, status, submitted_at, created_at, updated_at) "
        "VALUES (?, ?, ?, 0, ?, 'pending', ?, ?, ?)");
    insert.bind(1, actor.id);
    insert.bind(2, projectId);
    insert.bind(3, amountCents);
    insert.bind(4, purposeValue);
    insert.bind(5, now);
    insert.bind(6, now);
    insert.bind(7, now);
    insert.step();
    const long long budgetId = database_.lastInsertId();

    auto query = database_.prepare(std::string(kBudgetSelect) + "WHERE b.id = ?");
    query.bind(1, budgetId);
    query.step();
    Budget budget = rows::budget(query);

    audit_.log(actor, "提交预算", "预算申请", std::to_string(budgetId), "成功",
               "提交预算申请 " + formatMoneyYuan(amountCents), "",
               auditJson({{"project_id", std::to_string(projectId)},
                          {"amount_cents", std::to_string(amountCents)},
                          {"purpose", purposeValue},
                          {"status", "pending"}}));
    transaction.commit();
    return budget;
}

std::vector<Budget> BudgetService::list(const User& actor, const BudgetFilter& filter) {
    if (!actor.active) {
        throw PermissionDenied("请先登录。");
    }

    std::string sql = kBudgetSelect;
    std::vector<std::string> conditions;
    if (actor.role == Role::Employee) {
        conditions.push_back("b.applicant_id = ?");
    } else if (filter.applicantId.has_value()) {
        conditions.push_back("b.applicant_id = ?");
    }
    if (filter.status.has_value()) {
        conditions.push_back("b.status = ?");
    }
    if (filter.projectId.has_value()) {
        conditions.push_back("b.project_id = ?");
    }
    if (!filter.start.empty()) {
        conditions.push_back("b.submitted_at >= ?");
    }
    if (!filter.end.empty()) {
        conditions.push_back("b.submitted_at <= ?");
    }
    if (filter.minAmountCents.has_value()) {
        conditions.push_back("b.amount_cents >= ?");
    }
    if (filter.maxAmountCents.has_value()) {
        conditions.push_back("b.amount_cents <= ?");
    }
    if (!conditions.empty()) {
        sql += " WHERE ";
        for (std::size_t i = 0; i < conditions.size(); ++i) {
            if (i > 0) {
                sql += " AND ";
            }
            sql += conditions[i];
        }
    }
    sql += " ORDER BY b.submitted_at DESC, b.id DESC LIMIT ?";

    auto statement = database_.prepare(sql);
    int index = 1;
    if (actor.role == Role::Employee) {
        statement.bind(index++, actor.id);
    } else if (filter.applicantId.has_value()) {
        statement.bind(index++, *filter.applicantId);
    }
    if (filter.status.has_value()) {
        statement.bind(index++, budgetStatusToDb(*filter.status));
    }
    if (filter.projectId.has_value()) {
        statement.bind(index++, *filter.projectId);
    }
    if (!filter.start.empty()) {
        statement.bind(index++, filter.start);
    }
    if (!filter.end.empty()) {
        statement.bind(index++, filter.end);
    }
    if (filter.minAmountCents.has_value()) {
        statement.bind(index++, *filter.minAmountCents);
    }
    if (filter.maxAmountCents.has_value()) {
        statement.bind(index++, *filter.maxAmountCents);
    }
    statement.bind(index, std::max(1, std::min(filter.limit, 5000)));

    std::vector<Budget> budgets;
    while (statement.step()) {
        budgets.push_back(rows::budget(statement));
    }
    audit_.log(actor, "查询预算", "预算申请", "", "成功",
               "查询到 " + std::to_string(budgets.size()) + " 条预算申请");
    return budgets;
}

Budget BudgetService::get(const User& actor, long long budgetId) {
    if (!actor.active) {
        throw PermissionDenied("请先登录。");
    }
    auto statement = database_.prepare(std::string(kBudgetSelect) + "WHERE b.id = ?");
    statement.bind(1, budgetId);
    if (!statement.step()) {
        throw NotFoundError("预算申请不存在。");
    }
    Budget budget = rows::budget(statement);
    if (actor.role == Role::Employee && budget.applicantId != actor.id) {
        throw PermissionDenied("员工只能查看自己的预算申请。");
    }
    return budget;
}

std::vector<Budget> BudgetService::pendingPriority(const User& actor) {
    requireBoss(actor);
    auto statement = database_.prepare(
        std::string(kBudgetSelect) +
        "WHERE b.status = 'pending' ORDER BY b.submitted_at ASC, b.id ASC");
    std::vector<Budget> budgets;
    while (statement.step()) {
        budgets.push_back(rows::budget(statement));
    }
    std::sort(budgets.begin(), budgets.end(), [](const Budget& left, const Budget& right) {
        if (left.priorityScore() != right.priorityScore()) {
            return left.priorityScore() > right.priorityScore();
        }
        if (left.applicantLevel != right.applicantLevel) {
            return left.applicantLevel > right.applicantLevel;
        }
        if (left.projectLevel != right.projectLevel) {
            return left.projectLevel > right.projectLevel;
        }
        if (left.submittedAt != right.submittedAt) {
            return left.submittedAt < right.submittedAt;
        }
        return left.id < right.id;
    });
    audit_.log(actor, "查看待审批预算", "预算申请", "", "成功",
               "按优先级查看 " + std::to_string(budgets.size()) + " 条待审批预算");
    return budgets;
}

Budget BudgetService::approve(const User& actor,
                              long long budgetId,
                              const std::string& comment,
                              const std::string& requestKey) {
    requireBoss(actor);
    Transaction transaction(database_);
    auto query = database_.prepare(std::string(kBudgetSelect) + "WHERE b.id = ?");
    query.bind(1, budgetId);
    if (!query.step()) {
        throw NotFoundError("预算申请不存在。");
    }
    Budget before = rows::budget(query);
    if (before.status != BudgetStatus::Pending) {
        throw ConflictError("该预算申请已经不处于待审批状态，不能重复审批。");
    }
    consumeRequestKey(database_, requestKey, actor.id, "批准预算");

    const std::string now = nowTimestamp();
    const std::string commentValue = validation::requireText(comment, "审批意见", 200, false);
    auto update = database_.prepare(
        "UPDATE budgets SET status = 'approved', decided_at = ?, decided_by = ?, "
        "rejection_reason = NULL, updated_at = ? WHERE id = ?");
    update.bind(1, now);
    update.bind(2, actor.id);
    update.bind(3, now);
    update.bind(4, budgetId);
    update.step();

    auto approval = database_.prepare(
        "INSERT INTO approvals (budget_id, approver_id, decision, reason, decided_at) "
        "VALUES (?, ?, 'approved', ?, ?)");
    approval.bind(1, budgetId);
    approval.bind(2, actor.id);
    approval.bind(3, commentValue);
    approval.bind(4, now);
    approval.step();

    auto updatedQuery = database_.prepare(std::string(kBudgetSelect) + "WHERE b.id = ?");
    updatedQuery.bind(1, budgetId);
    updatedQuery.step();
    Budget after = rows::budget(updatedQuery);

    audit_.log(actor, "批准预算", "预算申请", std::to_string(budgetId), "成功",
               "批准预算申请 " + std::to_string(budgetId),
               auditJson({{"status", budgetStatusToDb(before.status)}}),
               auditJson({{"status", "approved"},
                          {"comment", commentValue},
                          {"decided_at", now}}));
    transaction.commit();
    return after;
}

Budget BudgetService::reject(const User& actor,
                             long long budgetId,
                             const std::string& reason,
                             const std::string& requestKey) {
    requireBoss(actor);
    const std::string reasonValue = validation::requireText(reason, "拒绝理由", 200);
    Transaction transaction(database_);
    auto query = database_.prepare(std::string(kBudgetSelect) + "WHERE b.id = ?");
    query.bind(1, budgetId);
    if (!query.step()) {
        throw NotFoundError("预算申请不存在。");
    }
    Budget before = rows::budget(query);
    if (before.status != BudgetStatus::Pending) {
        throw ConflictError("该预算申请已经不处于待审批状态，不能重复审批。");
    }
    consumeRequestKey(database_, requestKey, actor.id, "拒绝预算");

    const std::string now = nowTimestamp();
    auto update = database_.prepare(
        "UPDATE budgets SET status = 'rejected', decided_at = ?, decided_by = ?, "
        "rejection_reason = ?, updated_at = ? WHERE id = ?");
    update.bind(1, now);
    update.bind(2, actor.id);
    update.bind(3, reasonValue);
    update.bind(4, now);
    update.bind(5, budgetId);
    update.step();

    auto approval = database_.prepare(
        "INSERT INTO approvals (budget_id, approver_id, decision, reason, decided_at) "
        "VALUES (?, ?, 'rejected', ?, ?)");
    approval.bind(1, budgetId);
    approval.bind(2, actor.id);
    approval.bind(3, reasonValue);
    approval.bind(4, now);
    approval.step();

    auto updatedQuery = database_.prepare(std::string(kBudgetSelect) + "WHERE b.id = ?");
    updatedQuery.bind(1, budgetId);
    updatedQuery.step();
    Budget after = rows::budget(updatedQuery);

    audit_.log(actor, "拒绝预算", "预算申请", std::to_string(budgetId), "成功",
               "拒绝预算申请 " + std::to_string(budgetId),
               auditJson({{"status", budgetStatusToDb(before.status)}}),
               auditJson({{"status", "rejected"},
                          {"reason", reasonValue},
                          {"decided_at", now}}));
    transaction.commit();
    return after;
}

void BudgetService::recalculateExecution(long long budgetId) {
    auto query = database_.prepare(
        "SELECT id, amount_cents, status FROM budgets WHERE id = ?");
    query.bind(1, budgetId);
    if (!query.step()) {
        return;
    }
    const long long amountCents = query.getInt64(1);
    const BudgetStatus status = budgetStatusFromDb(query.getText(2));
    if (status != BudgetStatus::Approved &&
        status != BudgetStatus::Partial &&
        status != BudgetStatus::Executed) {
        return;
    }

    auto sumQuery = database_.prepare(
        "SELECT COALESCE(SUM(-amount_cents), 0) FROM records "
        "WHERE budget_id = ? AND amount_cents < 0");
    sumQuery.bind(1, budgetId);
    sumQuery.step();
    const long long executed = sumQuery.getInt64(0);

    BudgetStatus newStatus = BudgetStatus::Approved;
    if (executed > 0 && executed < amountCents) {
        newStatus = BudgetStatus::Partial;
    } else if (executed >= amountCents) {
        newStatus = BudgetStatus::Executed;
    }

    auto update = database_.prepare(
        "UPDATE budgets SET executed_cents = ?, status = ?, updated_at = ? WHERE id = ?");
    update.bind(1, executed);
    update.bind(2, budgetStatusToDb(newStatus));
    update.bind(3, nowTimestamp());
    update.bind(4, budgetId);
    update.step();
}

}  // namespace ledger
