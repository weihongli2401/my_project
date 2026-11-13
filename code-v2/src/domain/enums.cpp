#include "ledger/domain/enums.h"

#include <stdexcept>

namespace ledger::domain {

std::string roleToCode(Role role) {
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

Role roleFromCode(std::string_view code) {
    if (code == "boss") {
        return Role::Boss;
    }
    if (code == "finance") {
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

int defaultAccountLevel(Role role) {
    switch (role) {
        case Role::Employee:
            return 1;
        case Role::Finance:
            return 2;
        case Role::Boss:
            return 3;
    }
    return 1;
}

bool isStaff(Role role) {
    return role == Role::Boss || role == Role::Finance;
}

std::string budgetStatusToCode(BudgetStatus status) {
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

BudgetStatus budgetStatusFromCode(std::string_view code) {
    if (code == "approved") {
        return BudgetStatus::Approved;
    }
    if (code == "rejected") {
        return BudgetStatus::Rejected;
    }
    if (code == "partial") {
        return BudgetStatus::Partial;
    }
    if (code == "executed") {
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

std::string approvalDecisionToCode(ApprovalDecision decision) {
    return decision == ApprovalDecision::Approved ? "approved" : "rejected";
}

ApprovalDecision approvalDecisionFromCode(std::string_view code) {
    return code == "approved" ? ApprovalDecision::Approved
                              : ApprovalDecision::Rejected;
}

std::string approvalDecisionLabel(ApprovalDecision decision) {
    return decision == ApprovalDecision::Approved ? "批准" : "拒绝";
}

std::string recordDirectionToCode(RecordDirection direction) {
    return direction == RecordDirection::Income ? "income" : "expense";
}

RecordDirection recordDirectionFromCode(std::string_view code) {
    return code == "income" ? RecordDirection::Income
                            : RecordDirection::Expense;
}

std::string recordDirectionLabel(RecordDirection direction) {
    return direction == RecordDirection::Income ? "收入" : "支出";
}

std::string permissionName(Permission permission) {
    switch (permission) {
        case Permission::ViewOwnRecords:
            return "ViewOwnRecords";
        case Permission::ViewAllRecords:
            return "ViewAllRecords";
        case Permission::CreateRecord:
            return "CreateRecord";
        case Permission::UpdateOwnRecord:
            return "UpdateOwnRecord";
        case Permission::SubmitBudget:
            return "SubmitBudget";
        case Permission::ViewOwnBudgets:
            return "ViewOwnBudgets";
        case Permission::ViewAllBudgets:
            return "ViewAllBudgets";
        case Permission::ReviewBudget:
            return "ReviewBudget";
        case Permission::ViewOwnLogs:
            return "ViewOwnLogs";
        case Permission::ViewAllLogs:
            return "ViewAllLogs";
        case Permission::ManageAccounts:
            return "ManageAccounts";
        case Permission::ManageProjects:
            return "ManageProjects";
        case Permission::CreateAnomalyReport:
            return "CreateAnomalyReport";
        case Permission::ViewOwnAnomalyReports:
            return "ViewOwnAnomalyReports";
        case Permission::ViewAllAnomalyReports:
            return "ViewAllAnomalyReports";
        case Permission::ViewOwnStats:
            return "ViewOwnStats";
        case Permission::ViewAllStats:
            return "ViewAllStats";
        case Permission::ViewCompanyBalance:
            return "ViewCompanyBalance";
    }
    return "Unknown";
}

std::string budgetActionName(BudgetAction action) {
    switch (action) {
        case BudgetAction::Approve:
            return "approve";
        case BudgetAction::Reject:
            return "reject";
        case BudgetAction::RegisterExecution:
            return "register_execution";
        case BudgetAction::RecalculateExecution:
            return "recalculate_execution";
    }
    return "unknown";
}

}  // namespace ledger::domain
