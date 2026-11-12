#include "services.h"

#include <algorithm>
#include <optional>

#include "common.h"
#include "row_mappers.h"

namespace ledger {

LogService::LogService(Database& database, AuditLogger& audit)
    : database_(database), audit_(audit) {}

std::vector<OperationLog> LogService::list(const User& actor, const LogFilter& filter) {
    if (!actor.active) {
        throw PermissionDenied("请先登录。");
    }

    std::string sql =
        "SELECT id, actor_id, actor_name, actor_role, action, object_type, "
        "object_id, result, detail, before_json, after_json, created_at "
        "FROM operation_logs";
    std::vector<std::string> conditions;
    if (actor.role == Role::Employee) {
        conditions.push_back("actor_id = ?");
    } else if (filter.actorId.has_value()) {
        conditions.push_back("actor_id = ?");
    }
    if (!filter.action.empty()) {
        conditions.push_back("action = ?");
    }
    if (!filter.objectType.empty()) {
        conditions.push_back("object_type = ?");
    }
    if (!filter.result.empty()) {
        conditions.push_back("result = ?");
    }
    if (!filter.start.empty()) {
        conditions.push_back("created_at >= ?");
    }
    if (!filter.end.empty()) {
        conditions.push_back("created_at <= ?");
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
    sql += " ORDER BY created_at DESC, id DESC LIMIT ?";

    auto statement = database_.prepare(sql);
    int index = 1;
    if (actor.role == Role::Employee) {
        statement.bind(index++, actor.id);
    } else if (filter.actorId.has_value()) {
        statement.bind(index++, *filter.actorId);
    }
    if (!filter.action.empty()) {
        statement.bind(index++, filter.action);
    }
    if (!filter.objectType.empty()) {
        statement.bind(index++, filter.objectType);
    }
    if (!filter.result.empty()) {
        statement.bind(index++, filter.result);
    }
    if (!filter.start.empty()) {
        statement.bind(index++, filter.start);
    }
    if (!filter.end.empty()) {
        statement.bind(index++, filter.end);
    }
    statement.bind(index, std::max(1, std::min(filter.limit, 5000)));

    std::vector<OperationLog> logs;
    while (statement.step()) {
        logs.push_back(rows::log(statement));
    }
    audit_.log(actor, "查询操作日志", "操作日志", "", "成功",
               "查询到 " + std::to_string(logs.size()) + " 条日志");
    return logs;
}

std::vector<std::string> LogService::actions(const User& actor) {
    if (!actor.active) {
        throw PermissionDenied("请先登录。");
    }
    auto statement = database_.prepare(
        "SELECT DISTINCT action FROM operation_logs ORDER BY action");
    std::vector<std::string> values;
    while (statement.step()) {
        values.push_back(statement.getText(0));
    }
    return values;
}

}  // namespace ledger
