#pragma once

#include <optional>
#include <string>
#include <vector>

#include "ledger/core/money.h"
#include "ledger/core/timestamp.h"
#include "ledger/domain/enums.h"

namespace ledger::domain {

using UserId = long long;
using ProjectId = long long;
using RecordId = long long;
using BudgetId = long long;
using ApprovalId = long long;
using ReportId = long long;
using LogId = long long;

struct PasswordHash {
    std::string hash;
    std::string salt;
};

struct User {
    UserId id = 0;
    std::string username;
    std::string fullName;
    Role role = Role::Employee;
    int accountLevel = 1;
    bool active = true;
    core::Timestamp createdAt;
};

struct UserCredential {
    User user;
    PasswordHash password;
};

struct Project {
    ProjectId id = 0;
    std::string code;
    std::string name;
    int level = 1;
    bool active = true;
    core::Timestamp createdAt;
};

struct Record {
    RecordId id = 0;
    UserId ownerId = 0;
    std::string category;
    core::Money amount;
    core::Timestamp occurredAt;
    std::string description;
    std::optional<BudgetId> budgetId;
    core::Timestamp createdAt;
    core::Timestamp updatedAt;
};

struct Budget {
    BudgetId id = 0;
    UserId applicantId = 0;
    ProjectId projectId = 0;
    core::Money amount;
    core::Money executed;
    std::string purpose;
    BudgetStatus status = BudgetStatus::Pending;
    core::Timestamp submittedAt;
    core::Timestamp createdAt;
    core::Timestamp updatedAt;
};

struct Approval {
    ApprovalId id = 0;
    BudgetId budgetId = 0;
    UserId approverId = 0;
    ApprovalDecision decision = ApprovalDecision::Approved;
    std::string reason;
    core::Timestamp decidedAt;
};

struct AnomalyReport {
    ReportId id = 0;
    UserId reporterId = 0;
    std::vector<RecordId> recordIds;
    std::string description;
    core::Timestamp createdAt;
};

struct OperationLog {
    LogId id = 0;
    std::optional<UserId> actorId;
    std::string actorName;
    std::string actorRole;
    std::string action;
    std::string objectType;
    std::string objectId;
    std::string result;
    std::string detail;
    std::string beforeJson;
    std::string afterJson;
    core::Timestamp createdAt;
};

}  // namespace ledger::domain
