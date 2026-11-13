#pragma once

#include <optional>
#include <string>

#include "ledger/core/money.h"
#include "ledger/domain/entities.h"

namespace ledger::domain {

struct RecordFilter {
    std::string start;
    std::string end;
    std::optional<UserId> employeeId;
    std::string category;
    std::optional<RecordDirection> direction;
    std::optional<core::Money> minAmount;
    std::optional<core::Money> maxAmount;
    std::optional<BudgetStatus> budgetStatus;
    std::optional<ProjectId> projectId;
    int limit = 1000;
};

struct BudgetFilter {
    std::optional<BudgetStatus> status;
    std::optional<UserId> applicantId;
    std::optional<ProjectId> projectId;
    std::string start;
    std::string end;
    std::optional<core::Money> minAmount;
    std::optional<core::Money> maxAmount;
    int limit = 1000;
};

struct LogFilter {
    std::optional<UserId> actorId;
    std::string action;
    std::string objectType;
    std::string result;
    std::string start;
    std::string end;
    int limit = 2000;
};

}  // namespace ledger::domain
