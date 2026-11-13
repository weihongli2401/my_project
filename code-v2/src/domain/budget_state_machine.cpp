#include "ledger/domain/budget_state_machine.h"

namespace ledger::domain {

core::Result<BudgetStatus> BudgetStateMachine::approve(BudgetStatus current) {
    if (current != BudgetStatus::Pending) {
        return core::fail<BudgetStatus>(core::ErrorCode::Conflict,
                                        "只有待审批预算可以批准。");
    }
    return core::Result<BudgetStatus>::success(BudgetStatus::Approved);
}

core::Result<BudgetStatus> BudgetStateMachine::reject(BudgetStatus current) {
    if (current != BudgetStatus::Pending) {
        return core::fail<BudgetStatus>(core::ErrorCode::Conflict,
                                        "只有待审批预算可以拒绝。");
    }
    return core::Result<BudgetStatus>::success(BudgetStatus::Rejected);
}

core::Result<BudgetStatus> BudgetStateMachine::fromExecution(const Budget& budget) {
    if (budget.status != BudgetStatus::Approved &&
        budget.status != BudgetStatus::Partial &&
        budget.status != BudgetStatus::Executed) {
        return core::fail<BudgetStatus>(core::ErrorCode::Conflict,
                                        "只有已批准预算可以计算执行状态。");
    }
    if (budget.amount <= core::Money::fromCents(0)) {
        return core::fail<BudgetStatus>(core::ErrorCode::Validation,
                                        "批准额度必须大于 0。");
    }
    if (budget.executed <= core::Money::fromCents(0)) {
        return core::Result<BudgetStatus>::success(BudgetStatus::Approved);
    }
    if (budget.executed < budget.amount) {
        return core::Result<BudgetStatus>::success(BudgetStatus::Partial);
    }
    return core::Result<BudgetStatus>::success(BudgetStatus::Executed);
}

bool BudgetStateMachine::isReviewFinal(BudgetStatus status) {
    return status != BudgetStatus::Pending;
}

}  // namespace ledger::domain
