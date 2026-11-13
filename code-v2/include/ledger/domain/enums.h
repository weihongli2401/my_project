#pragma once

#include <string>
#include <string_view>

namespace ledger::domain {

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

enum class ApprovalDecision {
    Approved,
    Rejected,
};

enum class RecordDirection {
    Income,
    Expense,
};

// 权限点是授权策略的唯一输入。界面不直接判断角色，
// 服务层通过 AuthorizationPolicy::require 统一校验。
enum class Permission {
    ViewOwnRecords,
    ViewAllRecords,
    CreateRecord,
    UpdateOwnRecord,
    SubmitBudget,
    ViewOwnBudgets,
    ViewAllBudgets,
    ReviewBudget,
    ViewOwnLogs,
    ViewAllLogs,
    ManageAccounts,
    ManageProjects,
    CreateAnomalyReport,
    ViewOwnAnomalyReports,
    ViewAllAnomalyReports,
    ViewOwnStats,
    ViewAllStats,
    ViewCompanyBalance,
};

enum class BudgetAction {
    Approve,
    Reject,
    RegisterExecution,
    RecalculateExecution,
};

std::string roleToCode(Role role);
Role roleFromCode(std::string_view code);
std::string roleLabel(Role role);
int defaultAccountLevel(Role role);
bool isStaff(Role role);

std::string budgetStatusToCode(BudgetStatus status);
BudgetStatus budgetStatusFromCode(std::string_view code);
std::string budgetStatusLabel(BudgetStatus status);

std::string approvalDecisionToCode(ApprovalDecision decision);
ApprovalDecision approvalDecisionFromCode(std::string_view code);
std::string approvalDecisionLabel(ApprovalDecision decision);

std::string recordDirectionToCode(RecordDirection direction);
RecordDirection recordDirectionFromCode(std::string_view code);
std::string recordDirectionLabel(RecordDirection direction);

std::string permissionName(Permission permission);
std::string budgetActionName(BudgetAction action);

}  // namespace ledger::domain
