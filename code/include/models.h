#pragma once

#include <optional>
#include <string>
#include <vector>

namespace ledger {

enum class Role {
    Employee,
    Boss,
    Finance,
};

enum class BudgetStatus {
    Pending,
    Approved,
    Rejected,
    Partial,
    Executed,
};

std::string roleToDb(Role role);
Role roleFromDb(const std::string& value);
std::string roleLabel(Role role);
std::string roleDescription(Role role);

std::string budgetStatusToDb(BudgetStatus status);
BudgetStatus budgetStatusFromDb(const std::string& value);
std::string budgetStatusLabel(BudgetStatus status);
std::vector<std::string> budgetStatusLabels();

struct User {
    long long id = 0;
    std::string username;
    std::string fullName;
    Role role = Role::Employee;
    int accountLevel = 1;
    bool active = true;
    std::string createdAt;
};

struct Project {
    long long id = 0;
    std::string code;
    std::string name;
    int level = 1;
    bool active = true;
    std::string createdAt;
};

struct Record {
    long long id = 0;
    long long ownerId = 0;
    std::string ownerName;
    std::string category;
    long long amountCents = 0;
    std::string occurredAt;
    std::string description;
    std::optional<long long> budgetId;
    std::optional<BudgetStatus> budgetStatus;
    std::string projectName;
    std::string createdAt;
    std::string updatedAt;

    bool isIncome() const { return amountCents > 0; }
    bool isExpense() const { return amountCents < 0; }
};

struct Budget {
    long long id = 0;
    long long applicantId = 0;
    std::string applicantName;
    int applicantLevel = 1;
    long long projectId = 0;
    std::string projectName;
    int projectLevel = 1;
    long long amountCents = 0;
    long long executedCents = 0;
    std::string purpose;
    BudgetStatus status = BudgetStatus::Pending;
    std::string submittedAt;
    std::optional<std::string> decidedAt;
    std::string decidedByName;
    std::optional<std::string> rejectionReason;
    std::string createdAt;
    std::string updatedAt;

    int priorityScore() const { return applicantLevel + projectLevel; }
    long long remainingCents() const {
        const long long remaining = amountCents - executedCents;
        return remaining > 0 ? remaining : 0;
    }
};

struct AnomalyReport {
    long long id = 0;
    long long reporterId = 0;
    std::string reporterName;
    std::vector<long long> recordIds;
    std::string description;
    std::string createdAt;
};

struct OperationLog {
    long long id = 0;
    std::optional<long long> actorId;
    std::string actorName;
    std::string actorRole;
    std::string action;
    std::string objectType;
    std::string objectId;
    std::string result;
    std::string detail;
    std::string beforeJson;
    std::string afterJson;
    std::string createdAt;
};

struct StatsSummary {
    long long count = 0;
    long long incomeCents = 0;
    long long expenseCents = 0;
    long long netCents = 0;
};

struct StatsRow {
    std::string key;
    long long count = 0;
    long long incomeCents = 0;
    long long expenseCents = 0;
    long long netCents = 0;
};

struct StatsResult {
    StatsSummary summary;
    std::vector<StatsRow> rows;
    std::string groupBy;
};

struct RecordFilter {
    std::string start;
    std::string end;
    std::optional<long long> employeeId;
    std::string category;
    std::string direction;  // income / expense / 空字符串
    std::optional<long long> minAmountCents;
    std::optional<long long> maxAmountCents;
    std::optional<BudgetStatus> budgetStatus;
    std::optional<long long> projectId;
    int limit = 1000;
};

struct BudgetFilter {
    std::optional<BudgetStatus> status;
    std::optional<long long> applicantId;
    std::optional<long long> projectId;
    std::string start;
    std::string end;
    std::optional<long long> minAmountCents;
    std::optional<long long> maxAmountCents;
    int limit = 1000;
};

struct LogFilter {
    std::optional<long long> actorId;
    std::string action;
    std::string objectType;
    std::string result;
    std::string start;
    std::string end;
    int limit = 2000;
};

}  // namespace ledger
