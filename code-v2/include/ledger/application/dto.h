#pragma once

#include <optional>
#include <string>
#include <vector>

#include "ledger/domain/entities.h"
#include "ledger/domain/filters.h"

namespace ledger::application {

struct LoginRequest {
    std::string username;
    std::string password;
};

struct LoginResult {
    domain::User user;
};

struct RegisterUserRequest {
    std::string username;
    std::string password;
    domain::Role role = domain::Role::Employee;
};

struct CreateUserRequest {
    std::string username;
    std::string password;
    std::string fullName;
    domain::Role role = domain::Role::Employee;
    int accountLevel = 1;
};

struct UpdateUserRequest {
    domain::UserId userId = 0;
    std::string fullName;
    domain::Role role = domain::Role::Employee;
    int accountLevel = 1;
    bool active = true;
    std::string newPassword;
};

struct CreateProjectRequest {
    std::string code;
    std::string name;
    int level = 1;
};

struct UpdateProjectRequest {
    domain::ProjectId projectId = 0;
    std::string name;
    int level = 1;
};

struct CreateRecordRequest {
    std::string category;
    std::string amountText;
    std::string occurredAtText;
    std::string description;
    std::optional<domain::BudgetId> budgetId;
};

struct UpdateRecordRequest {
    domain::RecordId recordId = 0;
    std::string category;
    std::string amountText;
    std::string occurredAtText;
    std::string description;
    std::optional<domain::BudgetId> budgetId;
};

struct RecordSummary {
    domain::Record record;
    std::string ownerName;
    std::string projectName;
    std::optional<domain::BudgetStatus> budgetStatus;
};

struct SubmitBudgetRequest {
    domain::ProjectId projectId = 0;
    std::string amountText;
    std::string purpose;
};

struct ReviewBudgetRequest {
    domain::BudgetId budgetId = 0;
    domain::ApprovalDecision decision = domain::ApprovalDecision::Approved;
    std::string reason;
};

struct BudgetSummary {
    domain::Budget budget;
    std::string applicantName;
    int applicantLevel = 1;
    std::string projectName;
    int projectLevel = 1;
    std::string approverName;
};

struct CreateReportRequest {
    std::vector<domain::RecordId> recordIds;
    std::string description;
};

struct ReportSummary {
    domain::AnomalyReport report;
    std::string reporterName;
};

struct StatsRequest {
    std::string start;
    std::string end;
    std::optional<domain::UserId> employeeId;
    std::optional<domain::ProjectId> projectId;
    std::string category;
    std::string groupBy;  // employee / project / category
};

struct StatsRow {
    std::string key;
    long long count = 0;
    core::Money income;
    core::Money expense;
    core::Money net;
};

struct StatsSummary {
    long long count = 0;
    core::Money income;
    core::Money expense;
    core::Money net;
    std::vector<StatsRow> rows;
};

}  // namespace ledger::application
