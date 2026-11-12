#include "models.h"

#include "common.h"

namespace ledger {

std::string roleToDb(Role role) {
    switch (role) {
        case Role::Employee:
            return "employee";
        case Role::Boss:
            return "boss";
        case Role::Finance:
            return "finance";
    }
    return "employee";
}

Role roleFromDb(const std::string& value) {
    if (value == "boss") {
        return Role::Boss;
    }
    if (value == "finance") {
        return Role::Finance;
    }
    return Role::Employee;
}

std::string roleLabel(Role role) {
    switch (role) {
        case Role::Employee:
            return "员工";
        case Role::Boss:
            return "老板";
        case Role::Finance:
            return "财务";
    }
    return "员工";
}

std::string roleDescription(Role role) {
    switch (role) {
        case Role::Employee:
            return "本人收支、预算申请、本人统计与日志";
        case Role::Boss:
            return "全公司查看、预算审批、账户/项目维护";
        case Role::Finance:
            return "全公司查看、统计分析、异常报告";
    }
    return "";
}

std::string budgetStatusToDb(BudgetStatus status) {
    switch (status) {
        case BudgetStatus::Pending:
            return "pending";
        case BudgetStatus::Approved:
            return "approved";
        case BudgetStatus::Rejected:
            return "rejected";
        case BudgetStatus::Partial:
            return "partial";
        case BudgetStatus::Executed:
            return "executed";
    }
    return "pending";
}

BudgetStatus budgetStatusFromDb(const std::string& value) {
    if (value == "approved") {
        return BudgetStatus::Approved;
    }
    if (value == "rejected") {
        return BudgetStatus::Rejected;
    }
    if (value == "partial") {
        return BudgetStatus::Partial;
    }
    if (value == "executed") {
        return BudgetStatus::Executed;
    }
    return BudgetStatus::Pending;
}

std::string budgetStatusLabel(BudgetStatus status) {
    switch (status) {
        case BudgetStatus::Pending:
            return "待审批";
        case BudgetStatus::Approved:
            return "已批准";
        case BudgetStatus::Rejected:
            return "已拒绝";
        case BudgetStatus::Partial:
            return "部分执行";
        case BudgetStatus::Executed:
            return "已执行";
    }
    return "待审批";
}

std::vector<std::string> budgetStatusLabels() {
    return {"待审批", "已批准", "已拒绝", "部分执行", "已执行"};
}

}  // namespace ledger
