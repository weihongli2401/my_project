#pragma once

#include <optional>
#include <string>

#include "database.h"
#include "models.h"

namespace ledger {
namespace rows {

inline User user(Statement& statement) {
    User value;
    value.id = statement.getInt64(0);
    value.username = statement.getText(1);
    value.fullName = statement.getText(2);
    value.role = roleFromDb(statement.getText(3));
    value.accountLevel = statement.getInt(4);
    value.active = statement.getInt(5) != 0;
    value.createdAt = statement.getText(6);
    return value;
}

inline Project project(Statement& statement) {
    Project value;
    value.id = statement.getInt64(0);
    value.code = statement.getText(1);
    value.name = statement.getText(2);
    value.level = statement.getInt(3);
    value.active = statement.getInt(4) != 0;
    value.createdAt = statement.getText(5);
    return value;
}

inline Record record(Statement& statement) {
    Record value;
    value.id = statement.getInt64(0);
    value.ownerId = statement.getInt64(1);
    value.ownerName = statement.getText(2);
    value.category = statement.getText(3);
    value.amountCents = statement.getInt64(4);
    value.occurredAt = statement.getText(5);
    value.description = statement.getText(6);
    if (!statement.isNull(7)) {
        value.budgetId = statement.getInt64(7);
    }
    if (!statement.isNull(8)) {
        value.budgetStatus = budgetStatusFromDb(statement.getText(8));
    }
    value.projectName = statement.getText(9);
    value.createdAt = statement.getText(10);
    value.updatedAt = statement.getText(11);
    return value;
}

inline Budget budget(Statement& statement) {
    Budget value;
    value.id = statement.getInt64(0);
    value.applicantId = statement.getInt64(1);
    value.applicantName = statement.getText(2);
    value.applicantLevel = statement.getInt(3);
    value.projectId = statement.getInt64(4);
    value.projectName = statement.getText(5);
    value.projectLevel = statement.getInt(6);
    value.amountCents = statement.getInt64(7);
    value.executedCents = statement.getInt64(8);
    value.purpose = statement.getText(9);
    value.status = budgetStatusFromDb(statement.getText(10));
    value.submittedAt = statement.getText(11);
    if (!statement.isNull(12)) {
        value.decidedAt = statement.getText(12);
    }
    value.decidedByName = statement.getText(13);
    if (!statement.isNull(14)) {
        value.rejectionReason = statement.getText(14);
    }
    value.createdAt = statement.getText(15);
    value.updatedAt = statement.getText(16);
    return value;
}

inline AnomalyReport report(Statement& statement) {
    AnomalyReport value;
    value.id = statement.getInt64(0);
    value.reporterId = statement.getInt64(1);
    value.reporterName = statement.getText(2);
    const std::string ids = statement.getText(3);
    if (!ids.empty()) {
        value.recordIds = parseIds(ids, "记录编号");
    }
    value.description = statement.getText(4);
    value.createdAt = statement.getText(5);
    return value;
}

inline OperationLog log(Statement& statement) {
    OperationLog value;
    value.id = statement.getInt64(0);
    if (!statement.isNull(1)) {
        value.actorId = statement.getInt64(1);
    }
    value.actorName = statement.getText(2);
    value.actorRole = statement.getText(3);
    value.action = statement.getText(4);
    value.objectType = statement.getText(5);
    value.objectId = statement.getText(6);
    value.result = statement.getText(7);
    value.detail = statement.getText(8);
    value.beforeJson = statement.getText(9);
    value.afterJson = statement.getText(10);
    value.createdAt = statement.getText(11);
    return value;
}

}  // namespace rows
}  // namespace ledger
