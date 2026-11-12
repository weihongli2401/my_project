#include "services.h"

#include <optional>
#include <sstream>

#include "common.h"

namespace ledger {

AnalyticsService::AnalyticsService(Database& database,
                                   AuditLogger& audit,
                                   RecordService& records,
                                   BudgetService& budgets)
    : database_(database), audit_(audit), records_(records), budgets_(budgets) {}

std::vector<Record> AnalyticsService::queryRecords(const User& actor,
                                                   const RecordFilter& filter) {
    return records_.list(actor, filter);
}

std::vector<Budget> AnalyticsService::queryBudgets(const User& actor,
                                                   const BudgetFilter& filter) {
    return budgets_.list(actor, filter);
}

StatsResult AnalyticsService::stats(const User& actor,
                                    const std::string& start,
                                    const std::string& end,
                                    std::optional<long long> employeeId,
                                    std::optional<long long> projectId,
                                    const std::string& category,
                                    const std::string& groupBy) {
    if (!actor.active) {
        throw PermissionDenied("请先登录。");
    }
    if (actor.role == Role::Employee) {
        if (employeeId.has_value() && *employeeId != actor.id) {
            throw PermissionDenied("员工只能查看自己的统计数据。");
        }
        employeeId = actor.id;
    }

    std::string groupExpression;
    std::string groupLabel;
    if (groupBy == "employee") {
        groupExpression = "u.full_name || ' (' || u.username || ')'";
        groupLabel = "员工";
    } else if (groupBy == "project") {
        groupExpression = "COALESCE(p.name, '未关联项目')";
        groupLabel = "项目";
    } else if (groupBy == "category") {
        groupExpression = "r.category";
        groupLabel = "类别";
    } else {
        throw ValidationError("统计维度只能是员工、项目或类别。");
    }

    const auto range = normalizeDateRange(start, end);
    std::vector<std::string> conditions;
    if (employeeId.has_value()) {
        conditions.push_back("r.owner_id = ?");
    }
    if (projectId.has_value()) {
        conditions.push_back("b.project_id = ?");
    }
    if (!trim(category).empty()) {
        conditions.push_back("r.category = ?");
    }
    if (!range.first.empty()) {
        conditions.push_back("r.occurred_at >= ?");
    }
    if (!range.second.empty()) {
        conditions.push_back("r.occurred_at <= ?");
    }

    std::string where;
    if (!conditions.empty()) {
        where = " WHERE ";
        for (std::size_t i = 0; i < conditions.size(); ++i) {
            if (i > 0) {
                where += " AND ";
            }
            where += conditions[i];
        }
    }

    const std::string sql =
        "SELECT " + groupExpression + " AS group_key, COUNT(*), "
        "COALESCE(SUM(CASE WHEN r.amount_cents > 0 THEN r.amount_cents ELSE 0 END), 0), "
        "COALESCE(SUM(CASE WHEN r.amount_cents < 0 THEN -r.amount_cents ELSE 0 END), 0), "
        "COALESCE(SUM(r.amount_cents), 0) "
        "FROM records r "
        "JOIN users u ON u.id = r.owner_id "
        "LEFT JOIN budgets b ON b.id = r.budget_id "
        "LEFT JOIN projects p ON p.id = b.project_id" +
        where + " GROUP BY group_key ORDER BY group_key";

    auto statement = database_.prepare(sql);
    int index = 1;
    if (employeeId.has_value()) {
        statement.bind(index++, *employeeId);
    }
    if (projectId.has_value()) {
        statement.bind(index++, *projectId);
    }
    if (!trim(category).empty()) {
        statement.bind(index++, trim(category));
    }
    if (!range.first.empty()) {
        statement.bind(index++, range.first);
    }
    if (!range.second.empty()) {
        statement.bind(index++, range.second);
    }

    StatsResult result;
    result.groupBy = groupLabel;
    while (statement.step()) {
        StatsRow row;
        row.key = statement.getText(0);
        row.count = statement.getInt64(1);
        row.incomeCents = statement.getInt64(2);
        row.expenseCents = statement.getInt64(3);
        row.netCents = statement.getInt64(4);
        result.summary.count += row.count;
        result.summary.incomeCents += row.incomeCents;
        result.summary.expenseCents += row.expenseCents;
        result.summary.netCents += row.netCents;
        result.rows.push_back(row);
    }

    audit_.log(actor, "查看统计", "统计", "", "成功",
               "按" + groupLabel + "统计，共 " + std::to_string(result.summary.count) +
                   " 条记录");
    return result;
}

long long AnalyticsService::companyBalance(const User& actor) {
    requireStaff(actor);
    auto statement = database_.prepare("SELECT COALESCE(SUM(amount_cents), 0) FROM records");
    statement.step();
    return statement.getInt64(0);
}

long long AnalyticsService::employeeBalance(const User& actor, long long employeeId) {
    return records_.employeeBalance(actor, employeeId);
}

}  // namespace ledger
