#include "services.h"

#include <algorithm>
#include <optional>

#include "common.h"
#include "row_mappers.h"
#include "validation_helpers.h"

namespace ledger {

namespace {

const char* kReportSelect =
    "SELECT a.id, a.reporter_id, u.full_name, a.record_ids, a.description, "
    "a.created_at FROM anomaly_reports a "
    "JOIN users u ON u.id = a.reporter_id ";

}  // namespace

ReportService::ReportService(Database& database, AuditLogger& audit)
    : database_(database), audit_(audit) {}

AnomalyReport ReportService::create(const User& actor,
                                    const std::vector<long long>& recordIds,
                                    const std::string& description,
                                    const std::string& requestKey) {
    requireFinance(actor);
    if (recordIds.empty()) {
        throw ValidationError("请至少关联一条记录。");
    }
    const std::string descriptionValue =
        validation::requireText(description, "异常描述", 500);
    std::vector<long long> sortedIds = recordIds;
    std::sort(sortedIds.begin(), sortedIds.end());
    sortedIds.erase(std::unique(sortedIds.begin(), sortedIds.end()), sortedIds.end());
    const std::string idsText = joinIds(sortedIds);

    for (long long recordId : sortedIds) {
        auto recordQuery = database_.prepare("SELECT id FROM records WHERE id = ?");
        recordQuery.bind(1, recordId);
        if (!recordQuery.step()) {
            throw NotFoundError("关联的记录不存在：" + std::to_string(recordId));
        }
    }

    auto duplicate = database_.prepare(
        "SELECT id FROM anomaly_reports WHERE reporter_id = ? AND record_ids = ? "
        "AND description = ?");
    duplicate.bind(1, actor.id);
    duplicate.bind(2, idsText);
    duplicate.bind(3, descriptionValue);
    if (duplicate.step()) {
        throw DuplicateRequest("相同的异常报告已经提交过。");
    }

    Transaction transaction(database_);
    consumeRequestKey(database_, requestKey, actor.id, "提交异常报告");
    auto insert = database_.prepare(
        "INSERT INTO anomaly_reports (reporter_id, record_ids, description, created_at) "
        "VALUES (?, ?, ?, ?)");
    insert.bind(1, actor.id);
    insert.bind(2, idsText);
    insert.bind(3, descriptionValue);
    insert.bind(4, nowTimestamp());
    insert.step();
    const long long reportId = database_.lastInsertId();

    auto query = database_.prepare(std::string(kReportSelect) + "WHERE a.id = ?");
    query.bind(1, reportId);
    query.step();
    AnomalyReport report = rows::report(query);

    audit_.log(actor, "提交异常报告", "异常报告", std::to_string(reportId), "成功",
               "关联记录 " + idsText + "：" + descriptionValue, "",
               auditJson({{"record_ids", idsText},
                          {"description", descriptionValue}}));
    transaction.commit();
    return report;
}

std::vector<AnomalyReport> ReportService::list(const User& actor) {
    std::string sql = kReportSelect;
    if (actor.role == Role::Finance) {
        sql += "WHERE a.reporter_id = ? ";
    } else if (actor.role == Role::Employee) {
        throw PermissionDenied("员工不能查看异常报告。");
    }
    sql += "ORDER BY a.created_at DESC, a.id DESC";

    auto statement = database_.prepare(sql);
    if (actor.role == Role::Finance) {
        statement.bind(1, actor.id);
    }
    std::vector<AnomalyReport> reports;
    while (statement.step()) {
        reports.push_back(rows::report(statement));
    }
    audit_.log(actor, "查询异常报告", "异常报告", "", "成功",
               "查询到 " + std::to_string(reports.size()) + " 条异常报告");
    return reports;
}

AnomalyReport ReportService::get(const User& actor, long long reportId) {
    if (actor.role == Role::Employee) {
        throw PermissionDenied("员工不能查看异常报告。");
    }
    auto statement = database_.prepare(std::string(kReportSelect) + "WHERE a.id = ?");
    statement.bind(1, reportId);
    if (!statement.step()) {
        throw NotFoundError("异常报告不存在。");
    }
    AnomalyReport report = rows::report(statement);
    if (actor.role == Role::Finance && report.reporterId != actor.id) {
        throw PermissionDenied("财务只能查看自己提交的异常报告。");
    }
    return report;
}

}  // namespace ledger
