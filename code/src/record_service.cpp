#include "services.h"

#include <algorithm>
#include <optional>
#include <sstream>

#include "common.h"
#include "row_mappers.h"
#include "validation_helpers.h"

namespace ledger {

namespace {

const char* kRecordSelect =
    "SELECT r.id, r.owner_id, u.full_name, r.category, r.amount_cents, "
    "r.occurred_at, r.description, r.budget_id, b.status, p.name, "
    "r.created_at, r.updated_at "
    "FROM records r "
    "JOIN users u ON u.id = r.owner_id "
    "LEFT JOIN budgets b ON b.id = r.budget_id "
    "LEFT JOIN projects p ON p.id = b.project_id ";

std::string recordAuditJson(const Record& record) {
    return auditJson({
        {"owner_id", std::to_string(record.ownerId)},
        {"category", record.category},
        {"amount_cents", std::to_string(record.amountCents)},
        {"occurred_at", record.occurredAt},
        {"description", record.description},
        {"budget_id", record.budgetId ? std::to_string(*record.budgetId) : ""},
    });
}

}  // namespace

RecordService::RecordService(Database& database,
                             AuditLogger& audit,
                             BudgetService& budgets)
    : database_(database), audit_(audit), budgets_(budgets) {}

Record RecordService::create(const User& actor,
                             const std::string& category,
                             const std::string& amount,
                             const std::string& occurredAt,
                             const std::string& description,
                             std::optional<long long> budgetId,
                             const std::string& requestKey) {
    requireEmployee(actor);
    const std::string categoryValue = validation::category(category);
    const long long amountCents = parseMoneyCents(amount, "金额");
    const std::string occurredValue = normalizeTimestamp(occurredAt, "发生时间");
    const std::string descriptionValue =
        validation::requireText(description, "说明", 200, false);

    if (budgetId.has_value()) {
        if (amountCents >= 0) {
            throw ValidationError("只有负数金额的支出记录可以关联预算申请。");
        }
        const Budget budget = budgets_.get(actor, *budgetId);
        if (budget.status != BudgetStatus::Approved &&
            budget.status != BudgetStatus::Partial &&
            budget.status != BudgetStatus::Executed) {
            throw ValidationError("只能关联已批准、部分执行或已执行的预算申请。");
        }
    }

    Transaction transaction(database_);
    consumeRequestKey(database_, requestKey, actor.id, "新增收支记录");
    const std::string now = nowTimestamp();
    auto insert = database_.prepare(
        "INSERT INTO records (owner_id, category, amount_cents, occurred_at, "
        "description, budget_id, created_at, updated_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
    insert.bind(1, actor.id);
    insert.bind(2, categoryValue);
    insert.bind(3, amountCents);
    insert.bind(4, occurredValue);
    insert.bind(5, descriptionValue);
    if (budgetId.has_value()) {
        insert.bind(6, *budgetId);
    } else {
        insert.bindNull(6);
    }
    insert.bind(7, now);
    insert.bind(8, now);
    insert.step();
    const long long recordId = database_.lastInsertId();

    if (budgetId.has_value()) {
        budgets_.recalculateExecution(*budgetId);
    }

    auto query = database_.prepare(std::string(kRecordSelect) + "WHERE r.id = ?");
    query.bind(1, recordId);
    query.step();
    Record record = rows::record(query);

    audit_.log(actor, "新增收支记录", "收支记录", std::to_string(recordId), "成功",
               "新增" + std::string(amountCents >= 0 ? "收入" : "支出") +
                   "记录 " + formatMoneyYuan(amountCents),
               "", recordAuditJson(record));
    transaction.commit();
    return record;
}

Record RecordService::update(const User& actor,
                             long long recordId,
                             const std::string& category,
                             const std::string& amount,
                             const std::string& occurredAt,
                             const std::string& description,
                             std::optional<long long> budgetId,
                             const std::string& requestKey) {
    requireEmployee(actor);
    const std::string categoryValue = validation::category(category);
    const long long amountCents = parseMoneyCents(amount, "金额");
    const std::string occurredValue = normalizeTimestamp(occurredAt, "发生时间");
    const std::string descriptionValue =
        validation::requireText(description, "说明", 200, false);

    Transaction transaction(database_);
    auto query = database_.prepare(std::string(kRecordSelect) + "WHERE r.id = ?");
    query.bind(1, recordId);
    if (!query.step()) {
        throw NotFoundError("收支记录不存在。");
    }
    Record before = rows::record(query);
    if (before.ownerId != actor.id) {
        throw PermissionDenied("员工只能修改自己的收支记录。");
    }

    if (budgetId.has_value()) {
        if (amountCents >= 0) {
            throw ValidationError("只有负数金额的支出记录可以关联预算申请。");
        }
        const Budget budget = budgets_.get(actor, *budgetId);
        if (budget.status != BudgetStatus::Approved &&
            budget.status != BudgetStatus::Partial &&
            budget.status != BudgetStatus::Executed) {
            throw ValidationError("只能关联已批准、部分执行或已执行的预算申请。");
        }
    }

    consumeRequestKey(database_, requestKey, actor.id, "修改收支记录");
    auto updateStatement = database_.prepare(
        "UPDATE records SET category = ?, amount_cents = ?, occurred_at = ?, "
        "description = ?, budget_id = ?, updated_at = ? WHERE id = ?");
    updateStatement.bind(1, categoryValue);
    updateStatement.bind(2, amountCents);
    updateStatement.bind(3, occurredValue);
    updateStatement.bind(4, descriptionValue);
    if (budgetId.has_value()) {
        updateStatement.bind(5, *budgetId);
    } else {
        updateStatement.bindNull(5);
    }
    updateStatement.bind(6, nowTimestamp());
    updateStatement.bind(7, recordId);
    updateStatement.step();

    const std::optional<long long> oldBudget = before.budgetId;
    if (oldBudget.has_value()) {
        budgets_.recalculateExecution(*oldBudget);
    }
    if (budgetId.has_value() && (!oldBudget.has_value() || *oldBudget != *budgetId)) {
        budgets_.recalculateExecution(*budgetId);
    }

    auto updatedQuery = database_.prepare(std::string(kRecordSelect) + "WHERE r.id = ?");
    updatedQuery.bind(1, recordId);
    updatedQuery.step();
    Record after = rows::record(updatedQuery);

    audit_.log(actor, "修改收支记录", "收支记录", std::to_string(recordId), "成功",
               "修改收支记录 " + std::to_string(recordId),
               recordAuditJson(before), recordAuditJson(after));
    transaction.commit();
    return after;
}

std::vector<Record> RecordService::list(const User& actor, const RecordFilter& filter) {
    if (!actor.active) {
        throw PermissionDenied("请先登录。");
    }

    std::string sql = kRecordSelect;
    std::vector<std::string> conditions;
    if (actor.role == Role::Employee) {
        conditions.push_back("r.owner_id = ?");
    } else if (filter.employeeId.has_value()) {
        conditions.push_back("r.owner_id = ?");
    }
    if (!filter.category.empty()) {
        conditions.push_back("r.category = ?");
    }
    if (filter.direction == "income") {
        conditions.push_back("r.amount_cents > 0");
    } else if (filter.direction == "expense") {
        conditions.push_back("r.amount_cents < 0");
    }
    if (filter.minAmountCents.has_value()) {
        conditions.push_back("ABS(r.amount_cents) >= ?");
    }
    if (filter.maxAmountCents.has_value()) {
        conditions.push_back("ABS(r.amount_cents) <= ?");
    }
    if (filter.budgetStatus.has_value()) {
        conditions.push_back("b.status = ?");
    }
    if (filter.projectId.has_value()) {
        conditions.push_back("b.project_id = ?");
    }
    if (!filter.start.empty()) {
        conditions.push_back("r.occurred_at >= ?");
    }
    if (!filter.end.empty()) {
        conditions.push_back("r.occurred_at <= ?");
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
    sql += " ORDER BY r.occurred_at DESC, r.id DESC LIMIT ?";

    auto statement = database_.prepare(sql);
    int index = 1;
    if (actor.role == Role::Employee) {
        statement.bind(index++, actor.id);
    } else if (filter.employeeId.has_value()) {
        statement.bind(index++, *filter.employeeId);
    }
    if (!filter.category.empty()) {
        statement.bind(index++, filter.category);
    }
    if (filter.minAmountCents.has_value()) {
        statement.bind(index++, *filter.minAmountCents);
    }
    if (filter.maxAmountCents.has_value()) {
        statement.bind(index++, *filter.maxAmountCents);
    }
    if (filter.budgetStatus.has_value()) {
        statement.bind(index++, budgetStatusToDb(*filter.budgetStatus));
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
    statement.bind(index, std::max(1, std::min(filter.limit, 5000)));

    std::vector<Record> records;
    while (statement.step()) {
        records.push_back(rows::record(statement));
    }
    audit_.log(actor, "查询收支记录", "收支记录", "", "成功",
               "查询到 " + std::to_string(records.size()) + " 条记录");
    return records;
}

Record RecordService::get(const User& actor, long long recordId) {
    if (!actor.active) {
        throw PermissionDenied("请先登录。");
    }
    auto statement = database_.prepare(std::string(kRecordSelect) + "WHERE r.id = ?");
    statement.bind(1, recordId);
    if (!statement.step()) {
        throw NotFoundError("收支记录不存在。");
    }
    Record record = rows::record(statement);
    if (actor.role == Role::Employee && record.ownerId != actor.id) {
        throw PermissionDenied("员工只能查看自己的收支记录。");
    }
    return record;
}

long long RecordService::employeeBalance(const User& actor, long long employeeId) {
    if (!actor.active) {
        throw PermissionDenied("请先登录。");
    }
    if (actor.role == Role::Employee && actor.id != employeeId) {
        throw PermissionDenied("员工只能查看自己的余额。");
    }
    auto statement = database_.prepare(
        "SELECT COALESCE(SUM(amount_cents), 0) FROM records WHERE owner_id = ?");
    statement.bind(1, employeeId);
    statement.step();
    return statement.getInt64(0);
}

}  // namespace ledger
